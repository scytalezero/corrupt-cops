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
    parser.add_argument("log", type=Path, help="ViceHook.log or a saved debug transcript")
    parser.add_argument("--locations", type=Path, default=DEFAULT_LOCATIONS)
    parser.add_argument("--agree-m", type=float, default=5.0, help="coords agree within this many metres")
    parser.add_argument("--apply", action="store_true", help="write proposed match keys; default is dry-run")
    parser.add_argument(
        "--bulk-verify-bounds",
        action="store_true",
        help="also mark remaining criminal rows verified for bounds only; refuses unless at least two spot-check places passed and none failed",
    )
    parser.add_argument("--out", type=Path, help="write the proposal JSON here")
    args = parser.parse_args(argv)

    if not args.log.is_file():
        print(f"import_survey_log: missing log {args.log}", file=sys.stderr)
        return 1
    if not args.locations.is_file():
        print(f"import_survey_log: missing locations {args.locations}", file=sys.stderr)
        return 1
    data = load_json(args.locations)
    samples, warnings = parse_log(args.log.read_text(encoding="utf-8", errors="replace"))
    for warning in warnings:
        print(f"import_survey_log: {warning}", file=sys.stderr)
    proposals = propose(data, samples, args.agree_m)
    bulk = bulk_bounds_decision(data, proposals) if args.bulk_verify_bounds else None
    report = {
        "dry_run": not args.apply,
        "samples": len(samples),
        "warnings": warnings,
        "proposals": proposals,
        "bulk_verify_bounds": bulk,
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
    if changed == 0:
        print("import_survey_log: nothing to change; no backup and no rewrite", file=sys.stderr)
        return 0

    backup = backup_path(args.locations)
    shutil.copy2(args.locations, backup)
    apply_proposals(data, proposals)
    if args.bulk_verify_bounds and bulk:
        apply_bulk_bounds(data, bulk["remaining"])
    args.locations.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"import_survey_log: updated {changed} rows; backup {backup}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
