#!/usr/bin/env python3
"""Propose locations.json updates from a Corrupt Cops debug classification log.

Dry-run by default. Does not open the game. A spot-check passes on the 5.0 m
coordinate rule alone. A logged interior or robbery hash that misses a stored
joaat candidate is recorded as candidate disproven and does not fail the
coordinate check. `--apply` may write a logged interior and room from a passing
spot-check as live keys. Logged robbery hashes stay unconfirmed candidates.
`--bulk-verify-bounds` marks the remaining criminal rows verified for bounds only,
and only when a spot-check set of at least two places is present and every logged
spot-check place passed. It never promotes candidate hashes.
`--promote-learned` reads `learned robbery=0x… interior=0x… room=0x… row=<id>`
lines. A sighting is one distinct (session, encounter) pair for that key set and
row. Session is the log file name. Encounter is a run of learned lines for that
key set with no gap of 60 seconds or more; a 60 s gap starts a new encounter.
Kerosene echo lines are ignored. After 2 or more sightings the importer proposes
promoting those keys to the row's live match keys. A learned robbery or interior
hash that already appears in another row's match keys or candidate_keys is
rejected, and the note names the hash, the kind and the owning row. An all-zero
key set, or a room key with robbery 0 and interior 0, is rejected with a logged
reason and is never counted as a sighting. Dry-run stays the default.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import shutil
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_LOCATIONS = ROOT / "data" / "locations.json"
SPOT_CHECK_IDS = (
    "brians_lockup",
    "kingpin_bowling",
    "watson_bay_safehouse",
    "vespucci_mansion",
    "m7_compound",
    "weed_grow",
)

LINE_RE = re.compile(
    r"debug robbery=(?P<robbery>0x[0-9a-fA-F]+) "
    r"interior=(?P<interior>0x[0-9a-fA-F]+) "
    r"room=(?P<room>0x[0-9a-fA-F]+) "
    r"coords=(?P<x>[^,]+),(?P<y>[^,]+),(?P<z>\S+)"
)
LEARNED_RE = re.compile(
    r"learned robbery=(?P<robbery>0x[0-9a-fA-F]+) "
    r"interior=(?P<interior>0x[0-9a-fA-F]+) "
    r"room=(?P<room>0x[0-9a-fA-F]+) "
    r"row=(?P<row>\S+)"
)
TIME_RE = re.compile(r"^\[(?P<h>\d{2}):(?P<m>\d{2}):(?P<s>\d{2})(?:\.(?P<ms>\d+))?\]")
ENCOUNTER_GAP_S = 60.0
FLOAT_RE = re.compile(r"^-?(?:\d+(?:\.\d*)?|\.\d+)$")


def parse_hash(text: str) -> int:
    return int(text, 16)


def hash_text(value: int) -> str:
    return f"0x{value:x}"


def norm_hash(text: str) -> str:
    return hash_text(int(str(text), 16))


def parse_coord(text: str) -> float | None:
    if not FLOAT_RE.match(text):
        return None
    try:
        value = float(text)
    except ValueError:
        return None
    if not math.isfinite(value):
        return None
    return value


def dist(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def load_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def criminal_rows(data: dict) -> list[dict]:
    return [row for row in data.get("locations", []) if row.get("class") == "criminal"]


def centre_of(row: dict) -> tuple[float, float, float] | None:
    bounds = row.get("bounds") or {}
    core = bounds.get("core") if isinstance(bounds, dict) else None
    if not isinstance(core, dict):
        return None
    return float(core["x"]), float(core["y"]), float(core["z"])


def centres_of(row: dict) -> list[tuple[float, float, float]]:
    found = []
    centre = centre_of(row)
    if centre is not None:
        found.append(centre)
    source = row.get("coord_source") or {}
    for alt in source.get("alt_centres") or []:
        if isinstance(alt, dict) and all(k in alt for k in ("x", "y", "z")):
            found.append((float(alt["x"]), float(alt["y"]), float(alt["z"])))
    return found


def nearest_row(rows: list[dict], point: tuple[float, float, float]) -> tuple[dict, float] | None:
    best = None
    for row in rows:
        centres = centres_of(row)
        if not centres:
            continue
        metres = min(dist(centre, point) for centre in centres)
        grounds = ((row.get("bounds") or {}).get("grounds") or {}).get("radius", 35.0)
        if best is None or metres < best[1]:
            best = (row, metres, float(grounds))
    if best is None:
        return None
    row, metres, grounds = best
    if metres > max(grounds, 80.0):
        return None
    return row, metres


def candidate_hashes(row: dict, key: str) -> set[str]:
    block = row.get("candidate_keys") or {}
    value = block.get(key)
    if value is None:
        return set()
    if isinstance(value, list):
        return {norm_hash(item) for item in value}
    return {norm_hash(value)}


def line_seconds(line: str) -> float | None:
    match = TIME_RE.search(line)
    if not match:
        return None
    ms = match.group("ms") or "0"
    frac = int(ms) / (10 ** len(ms))
    return int(match.group("h")) * 3600 + int(match.group("m")) * 60 + int(match.group("s")) + frac


def learned_key_unusable(robbery: int, interior: int) -> bool:
    # A room key alone is not learnable. Existing design: room key alone does not promote.
    return robbery == 0 and interior == 0


def parse_learned(text: str, session: str) -> tuple[list[dict], list[str]]:
    found = []
    rejected = []
    for line_no, line in enumerate(text.splitlines(), 1):
        if "[Kerosene]" in line:
            continue
        match = LEARNED_RE.search(line)
        if not match:
            continue
        robbery = parse_hash(match.group("robbery"))
        interior = parse_hash(match.group("interior"))
        room = parse_hash(match.group("room"))
        if learned_key_unusable(robbery, interior):
            rejected.append(
                f"reject learned robbery={hash_text(robbery)} interior={hash_text(interior)} "
                f"room={hash_text(room)} row={match.group('row')}: all-zero or room-only keys are not learnable"
            )
            continue
        found.append(
            {
                "session": session,
                "robbery": robbery,
                "interior": interior,
                "room": room,
                "row": match.group("row"),
                "seconds": line_seconds(line),
                "line": line.strip(),
                "line_no": line_no,
            }
        )
    return found, rejected


def learned_sightings(samples: list[dict]) -> dict[tuple, dict]:
    groups: dict[tuple, dict] = {}
    last_time: dict[tuple, float | None] = {}
    encounter: dict[tuple, int] = {}
    for sample in samples:
        key = (sample["row"], sample["robbery"], sample["interior"], sample["room"])
        session_key = key + (sample["session"],)
        prev = last_time.get(session_key)
        now = sample["seconds"]
        if session_key not in encounter:
            encounter[session_key] = 1
        elif prev is not None and now is not None and now - prev >= ENCOUNTER_GAP_S:
            encounter[session_key] += 1
        last_time[session_key] = now if now is not None else prev
        sighting = (sample["session"], encounter[session_key])
        item = groups.setdefault(
            key,
            {
                "row": sample["row"],
                "robbery": hash_text(sample["robbery"]),
                "interior": hash_text(sample["interior"]),
                "room": hash_text(sample["room"]),
                "sightings": [],
                "lines": 0,
            },
        )
        item["lines"] += 1
        if sighting not in item["sightings"]:
            item["sightings"].append(sighting)
    return groups


def _hash_values(value) -> list[str]:
    found = []
    if isinstance(value, str) and value and value != "0x0":
        try:
            found.append(norm_hash(value))
        except ValueError:
            return found
    elif isinstance(value, list):
        for item in value:
            found.extend(_hash_values(item))
    elif isinstance(value, dict):
        for key in ("robbery_location_hash", "interior_name_hash", "joaat"):
            if key in value:
                found.extend(_hash_values(value.get(key)))
    return found


def owned_hashes(row: dict) -> list[tuple[str, str]]:
    owned = []
    match = row.get("match") or {}
    for kind, key in (("robbery", "robbery_location_hash"), ("interior", "interior_name_hash")):
        for hashed in _hash_values(match.get(key)):
            owned.append((kind, hashed))
    candidates = row.get("candidate_keys") or {}
    for kind, key in (("robbery", "robbery_location_hash"), ("interior", "interior_name_hash")):
        for hashed in _hash_values(candidates.get(key)):
            owned.append((kind, hashed))
    for hashed in _hash_values(candidates.get("interior_candidates")):
        owned.append(("interior", hashed))
    return owned


def foreign_hash_owner(data: dict, row_id: str, kind: str, hashed: str) -> str | None:
    if not hashed or hashed == "0x0":
        return None
    for row in data.get("locations", []):
        if row.get("id") == row_id:
            continue
        for owned_kind, owned_hash in owned_hashes(row):
            if owned_kind == kind and owned_hash == hashed:
                return str(row.get("id") or "")
    return None


def learned_hash_rejections(data: dict, row_id: str, learned: dict) -> list[str]:
    notes = []
    for kind, key in (("robbery", "robbery_location_hash"), ("interior", "interior_name_hash")):
        hashed = learned.get(key)
        if not hashed:
            continue
        owner = foreign_hash_owner(data, row_id, kind, hashed)
        if owner:
            notes.append(f"reject {kind} {hashed}: already owned by {owner}")
    return notes


def propose_learned(data: dict, samples: list[dict]) -> list[dict]:
    by_id = {row["id"]: row for row in data.get("locations", [])}
    proposals = []
    for item in learned_sightings(samples).values():
        row = by_id.get(item["row"])
        sightings = len(item["sightings"])
        proposal = {
            "id": item["row"],
            "learned": {
                "robbery_location_hash": item["robbery"] if item["robbery"] != "0x0" else None,
                "interior_name_hash": item["interior"] if item["interior"] != "0x0" else None,
                "room_key": item["room"] if item["room"] != "0x0" else None,
            },
            "sightings": sightings,
            "lines": item["lines"],
            "promote": False,
            "notes": [],
        }
        if learned_key_unusable(int(item["robbery"], 16), int(item["interior"], 16)):
            proposal["notes"].append("reject learned: all-zero or room-only keys are not learnable")
        elif row is None:
            proposal["notes"].append("learned row is not in locations.json")
        elif row.get("class") != "criminal":
            proposal["notes"].append("learned keys promote only onto a criminal row")
        elif row.get("illegal_operation") is True:
            proposal["notes"].append("fronts stay own-interior and own-room; learned keys are not promoted")
        elif sightings < 2:
            proposal["notes"].append("need 2 distinct sessions or encounters before promotion")
        else:
            rejected = learned_hash_rejections(data, item["row"], proposal["learned"])
            if rejected:
                proposal["notes"].extend(rejected)
            else:
                proposal["promote"] = True
                proposal["notes"].append(
                    "2 or more distinct sessions or encounters; propose live keys for this row"
                )
        proposals.append(proposal)
    return proposals


def apply_learned(data: dict, proposals: list[dict]) -> int:
    by_id = {row["id"]: row for row in data["locations"]}
    changed = 0
    for item in proposals:
        if not item.get("promote"):
            continue
        row = by_id.get(item.get("id"))
        if not row or row.get("class") != "criminal" or row.get("illegal_operation") is True:
            continue
        learned_keys = item.get("learned") or {}
        robbery = learned_keys.get("robbery_location_hash") or "0x0"
        interior = learned_keys.get("interior_name_hash") or "0x0"
        try:
            if learned_key_unusable(int(str(robbery), 16), int(str(interior), 16)):
                continue
        except ValueError:
            continue
        if learned_hash_rejections(data, str(item.get("id") or ""), learned_keys):
            continue
        match = row.setdefault("match", {})
        wrote = False
        learned = item.get("learned") or {}
        for key in ("robbery_location_hash", "interior_name_hash", "room_key"):
            value = learned.get(key)
            if not value:
                continue
            if match.get(key) != value:
                match[key] = value
                wrote = True
        if wrote:
            row["verification"] = "verified"
            if row.get("verified_for") in (None, "bounds"):
                row["verified_for"] = "learned_keys"
            candidates = row.setdefault("candidate_keys", {})
            candidates["confirmed"] = True
            changed += 1
    return changed


def parse_log(text: str) -> tuple[list[dict], list[str]]:
    samples = []
    warnings = []
    for line_no, line in enumerate(text.splitlines(), 1):
        match = LINE_RE.search(line)
        if not match:
            continue
        x = parse_coord(match.group("x"))
        y = parse_coord(match.group("y"))
        z = parse_coord(match.group("z").rstrip(","))
        if x is None or y is None or z is None:
            warnings.append(f"line {line_no}: skipped malformed coords")
            continue
        samples.append(
            {
                "robbery": parse_hash(match.group("robbery")),
                "interior": parse_hash(match.group("interior")),
                "room": parse_hash(match.group("room")),
                "coords": (x, y, z),
                "line": line.strip(),
            }
        )
    return samples, warnings


def propose(data: dict, samples: list[dict], agree_m: float) -> list[dict]:
    rows = criminal_rows(data)
    proposals = []
    for sample in samples:
        found = nearest_row(rows, sample["coords"])
        if not found:
            proposals.append(
                {
                    "id": None,
                    "coords": sample["coords"],
                    "note": "no criminal row near these coords",
                    "promote": False,
                }
            )
            continue
        row, metres = found
        item = {
            "id": row["id"],
            "distance_m": round(metres, 2),
            "coords_agree": metres <= agree_m,
            "logged": {
                "robbery_location_hash": hash_text(sample["robbery"]) if sample["robbery"] else None,
                "interior_name_hash": hash_text(sample["interior"]) if sample["interior"] else None,
                "room_key": hash_text(sample["room"]) if sample["room"] else None,
                "coords": sample["coords"],
            },
            "set_match": {},
            "promote": False,
            "notes": [],
        }
        if metres > agree_m:
            item["notes"].append(
                f"logged coords are {metres:.1f} m from the stored centre; check the centre before accepting"
            )
        robbery = item["logged"]["robbery_location_hash"]
        if robbery:
            if norm_hash(robbery) in candidate_hashes(row, "robbery_location_hash"):
                item["notes"].append("logged robbery hash matches the candidate")
            else:
                item["notes"].append("logged robbery hash is not the stored candidate")
            item["notes"].append("logged robbery hash stays an unconfirmed candidate")
            item["candidate_robbery"] = robbery
        interior = item["logged"]["interior_name_hash"]
        interior_seen = False
        if interior:
            if candidate_hashes(row, "interior_name_hash") and norm_hash(interior) not in candidate_hashes(
                row, "interior_name_hash"
            ):
                item["notes"].append("logged interior hash is not among the stored candidates; candidate disproven")
                item["candidate_disproven"] = True
            elif norm_hash(interior) in candidate_hashes(row, "interior_name_hash"):
                item["notes"].append("logged interior hash matches a candidate")
            item["set_match"]["interior_name_hash"] = interior
            interior_seen = True
        item["spot_check_passed"] = spot_check_passed(row, item)
        # Coordinate pass is the 5.0 m rule. A wrong precomputed candidate is
        # disproven and does not fail that check. Observed interior and room
        # hashes from a passing spot-check may become live keys. A robbery hash
        # is never copied into a live match key from this importer.
        if interior_seen and item["spot_check_passed"]:
            item["promote"] = True
            room = item["logged"]["room_key"]
            if room:
                item["set_match"]["room_key"] = room
                item["notes"].append("logged room key stored with the observed interior hash")
        elif item["logged"]["room_key"] and not interior_seen:
            item["notes"].append("room key alone does not promote the row")
        elif interior_seen and not item["spot_check_passed"]:
            item["notes"].append("coords outside 5.0 m block promotion")
            item["set_match"] = {}
        proposals.append(item)
    return proposals


def spot_check_passed(row: dict, item: dict) -> bool:
    # Bryan's rule: the coordinate check is 5.0 m. A wrong joaat interior
    # candidate is disproven separately and does not fail the place.
    return bool(item.get("coords_agree"))


def bulk_bounds_decision(data: dict, proposals: list[dict]) -> dict:
    by_id: dict[str, list[dict]] = {}
    for item in proposals:
        loc_id = item.get("id")
        if loc_id:
            by_id.setdefault(loc_id, []).append(item)
    checked = [loc_id for loc_id in SPOT_CHECK_IDS if loc_id in by_id]
    failed = [
        loc_id
        for loc_id in checked
        if any(not item.get("spot_check_passed") for item in by_id[loc_id])
    ]
    remaining = [
        row["id"]
        for row in criminal_rows(data)
        if row["id"] not in checked and row.get("verification") != "verified"
    ]
    allowed = len(checked) >= 2 and not failed
    missing = [] if len(checked) >= 2 else [loc_id for loc_id in SPOT_CHECK_IDS if loc_id not in by_id]
    return {
        "allowed": allowed,
        "checked": checked,
        "missing": missing,
        "failed": failed,
        "remaining": remaining if allowed else [],
        "reason": (
            "at least two spot-check places passed; remaining criminal rows may be verified for bounds only"
            if allowed
            else "bulk verify refused: at least two spot-check places must be present and every logged spot-check must pass"
        ),
    }


def apply_bulk_bounds(data: dict, remaining: list[str]) -> int:
    by_id = {row["id"]: row for row in data["locations"]}
    changed = 0
    for loc_id in remaining:
        row = by_id.get(loc_id)
        if not row or row.get("class") != "criminal":
            continue
        if row.get("verification") == "verified":
            continue
        # Bounds only. Do not copy candidate hashes into match, and do not confirm them.
        row["verification"] = "verified"
        row["verified_for"] = "bounds"
        candidates = row.get("candidate_keys")
        if isinstance(candidates, dict) and candidates.get("interior_name_hash"):
            candidates["interior_joaat_status"] = "suspect"
        changed += 1
    return changed


def apply_proposals(data: dict, proposals: list[dict]) -> int:
    by_id = {row["id"]: row for row in data["locations"]}
    changed = 0
    for item in proposals:
        loc_id = item.get("id")
        if not loc_id or loc_id not in by_id:
            continue
        if not item.get("promote"):
            continue
        row = by_id[loc_id]
        match = row.setdefault("match", {})
        wrote = False
        for key, value in item.get("set_match", {}).items():
            if key == "robbery_location_hash":
                continue
            if match.get(key) != value:
                match[key] = value
                wrote = True
        candidates = row.setdefault("candidate_keys", {})
        if item.get("candidate_robbery"):
            if candidates.get("robbery_location_hash") != item["candidate_robbery"]:
                candidates["robbery_location_hash"] = item["candidate_robbery"]
                wrote = True
            candidates["robbery_unconfirmed"] = True
        if item.get("candidate_disproven"):
            if candidates.get("interior_joaat_status") != "disproven":
                candidates["interior_joaat_status"] = "disproven"
                wrote = True
        if wrote or row.get("verification") != "verified":
            candidates["confirmed"] = True
            row["verification"] = "verified"
            row["verified_for"] = "interior_and_room"
            changed += 1
    return changed


def backup_path(locations: Path) -> Path:
    stamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
    candidate = locations.with_name(f"{locations.name}.before-import-survey-log-{stamp}")
    n = 1
    while candidate.exists():
        candidate = locations.with_name(f"{locations.name}.before-import-survey-log-{stamp}-{n}")
        n += 1
    return candidate


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, nargs="+", help="ViceHook.log or a saved debug transcript")
    parser.add_argument("--locations", type=Path, default=DEFAULT_LOCATIONS)
    parser.add_argument("--agree-m", type=float, default=5.0, help="coords agree within this many metres")
    parser.add_argument("--apply", action="store_true", help="write proposed match keys; default is dry-run")
    parser.add_argument(
        "--bulk-verify-bounds",
        action="store_true",
        help="also mark remaining criminal rows verified for bounds only; refuses unless at least two spot-check places passed and none failed",
    )
    parser.add_argument("--out", type=Path, help="write the proposal JSON here")
    parser.add_argument(
        "--promote-learned",
        action="store_true",
        help="propose promoting learned Place keys after 2 distinct sessions or encounters",
    )
    args = parser.parse_args(argv)

    for log_path in args.log:
        if not log_path.is_file():
            print(f"import_survey_log: missing log {log_path}", file=sys.stderr)
            return 1
    if not args.locations.is_file():
        print(f"import_survey_log: missing locations {args.locations}", file=sys.stderr)
        return 1
    data = load_json(args.locations)
    samples = []
    warnings = []
    learned_samples = []
    for log_path in args.log:
        text = log_path.read_text(encoding="utf-8", errors="replace")
        got, warn = parse_log(text)
        samples.extend(got)
        warnings.extend(f"{log_path.name}: {item}" for item in warn)
        got_learned, learned_rejected = parse_learned(text, log_path.name)
        learned_samples.extend(got_learned)
        for reason in learned_rejected:
            warnings.append(f"{log_path.name}: {reason}")
    for warning in warnings:
        print(f"import_survey_log: {warning}", file=sys.stderr)
    proposals = propose(data, samples, args.agree_m)
    bulk = bulk_bounds_decision(data, proposals) if args.bulk_verify_bounds else None
    learned = propose_learned(data, learned_samples) if args.promote_learned else None
    report = {
        "dry_run": not args.apply,
        "samples": len(samples),
        "warnings": warnings,
        "proposals": proposals,
        "bulk_verify_bounds": bulk,
        "learned": learned,
    }
    text = json.dumps(report, indent=2)
    print(text)
    if args.out:
        args.out.write_text(text + "\n", encoding="utf-8")
    if args.bulk_verify_bounds and bulk and not bulk["allowed"]:
        print(f"import_survey_log: {bulk['reason']}", file=sys.stderr)
        return 1
    if not args.apply:
        print("import_survey_log: dry-run; no file written", file=sys.stderr)
        return 0

    preview = json.loads(json.dumps(data))
    changed = apply_proposals(preview, proposals)
    if args.bulk_verify_bounds and bulk:
        changed += apply_bulk_bounds(preview, bulk["remaining"])
    if args.promote_learned and learned:
        changed += apply_learned(preview, learned)
    if changed == 0:
        print("import_survey_log: nothing to change; no backup and no rewrite", file=sys.stderr)
        return 0

    backup = backup_path(args.locations)
    shutil.copy2(args.locations, backup)
    apply_proposals(data, proposals)
    if args.bulk_verify_bounds and bulk:
        apply_bulk_bounds(data, bulk["remaining"])
    if args.promote_learned and learned:
        apply_learned(data, learned)
    args.locations.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"import_survey_log: updated {changed} rows; backup {backup}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
