#!/usr/bin/env python3
"""Propose locations.json updates from a Corrupt Cops debug classification log.

Dry-run by default. Does not open the game. Does not mark any row verified.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_LOCATIONS = ROOT / "data" / "locations.json"

LINE_RE = re.compile(
    r"debug robbery=(?P<robbery>0x[0-9a-fA-F]+) "
    r"interior=(?P<interior>0x[0-9a-fA-F]+) "
    r"room=(?P<room>0x[0-9a-fA-F]+) "
    r"coords=(?P<x>-?[0-9.]+),(?P<y>-?[0-9.]+),(?P<z>-?[0-9.]+)"
)


def parse_hash(text: str) -> int:
    return int(text, 16)


def hash_text(value: int) -> str:
    return f"0x{value:x}"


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


def nearest_row(rows: list[dict], point: tuple[float, float, float]) -> tuple[dict, float] | None:
    best = None
    for row in rows:
        centre = centre_of(row)
        if centre is None:
            continue
        metres = dist(centre, point)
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
        return {str(item).lower() for item in value}
    return {str(value).lower()}


def parse_log(text: str) -> list[dict]:
    samples = []
    for line in text.splitlines():
        match = LINE_RE.search(line)
        if not match:
            continue
        samples.append(
            {
                "robbery": parse_hash(match.group("robbery")),
                "interior": parse_hash(match.group("interior")),
                "room": parse_hash(match.group("room")),
                "coords": (float(match.group("x")), float(match.group("y")), float(match.group("z"))),
                "line": line.strip(),
            }
        )
    return samples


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
            "notes": [],
        }
        if metres > agree_m:
            item["notes"].append(
                f"logged coords are {metres:.1f} m from the stored centre; check the centre before accepting"
            )
        robbery = item["logged"]["robbery_location_hash"]
        if robbery:
            if robbery.lower() in candidate_hashes(row, "robbery_location_hash"):
                item["set_match"]["robbery_location_hash"] = robbery
                item["notes"].append("logged robbery hash matches the candidate")
            else:
                item["notes"].append("logged robbery hash is not the stored candidate")
        interior = item["logged"]["interior_name_hash"]
        if interior:
            if interior.lower() in candidate_hashes(row, "interior_name_hash"):
                item["set_match"]["interior_name_hash"] = interior
                item["notes"].append("logged interior hash matches a candidate")
            else:
                item["notes"].append("logged interior hash is not among the stored candidates")
        room = item["logged"]["room_key"]
        if room:
            item["set_match"]["room_key"] = room
            item["notes"].append("logged room key can be stored after a human check")
        proposals.append(item)
    return proposals


def apply_proposals(data: dict, proposals: list[dict]) -> int:
    by_id = {row["id"]: row for row in data["locations"]}
    changed = 0
    for item in proposals:
        loc_id = item.get("id")
        if not loc_id or loc_id not in by_id:
            continue
        if not item.get("coords_agree"):
            continue
        row = by_id[loc_id]
        match = row.setdefault("match", {})
        wrote = False
        for key, value in item.get("set_match", {}).items():
            if match.get(key) in (None, value):
                match[key] = value
                wrote = True
        if wrote:
            candidates = row.setdefault("candidate_keys", {})
            candidates["confirmed"] = True
            # verification stays unverified until a human marks the survey done.
            row["verification"] = "unverified"
            changed += 1
    return changed


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="ViceHook.log or a saved debug transcript")
    parser.add_argument("--locations", type=Path, default=DEFAULT_LOCATIONS)
    parser.add_argument("--agree-m", type=float, default=5.0, help="coords agree within this many metres")
    parser.add_argument("--apply", action="store_true", help="write proposed match keys; default is dry-run")
    parser.add_argument("--out", type=Path, help="write the proposal JSON here")
    args = parser.parse_args(argv)

    if not args.log.is_file():
        print(f"import_survey_log: missing log {args.log}", file=sys.stderr)
        return 1
    data = load_json(args.locations)
    samples = parse_log(args.log.read_text(encoding="utf-8", errors="replace"))
    proposals = propose(data, samples, args.agree_m)
    report = {
        "dry_run": not args.apply,
        "samples": len(samples),
        "proposals": proposals,
    }
    text = json.dumps(report, indent=2)
    print(text)
    if args.out:
        args.out.write_text(text + "\n", encoding="utf-8")
    if not args.apply:
        print("import_survey_log: dry-run; no file written", file=sys.stderr)
        return 0

    backup = args.locations.with_name(args.locations.name + ".before-import-survey-log")
    shutil.copy2(args.locations, backup)
    changed = apply_proposals(data, proposals)
    args.locations.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"import_survey_log: updated {changed} rows; backup {backup}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
