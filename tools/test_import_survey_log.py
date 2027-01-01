#!/usr/bin/env python3
"""Tests for tools/import_survey_log.py. Does not open the game."""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "tools" / "import_survey_log.py"
LOCATIONS = ROOT / "data" / "locations.json"


def run(args: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run([sys.executable, str(SCRIPT), *args], capture_output=True, text=True)


def main() -> int:
    seed = json.loads(LOCATIONS.read_text(encoding="utf-8"))
    brian = next(row for row in seed["locations"] if row["id"] == "brians_lockup")
    x = brian["bounds"]["core"]["x"]
    y = brian["bounds"]["core"]["y"]
    z = brian["bounds"]["core"]["z"]
    interior = brian["candidate_keys"]["interior_name_hash"][0]
    log = (
        f"[CorruptCops] debug robbery=0x0 interior={interior} room=0x0 "
        f"coords={x},{y},{z} faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n"
        "[CorruptCops] debug robbery=0xa6bc8c2f interior=0x9f3ca075 room=0x11 "
        "coords=-2460.4,-5981.4,4.4 faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n"
    )

    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        log_path = tmp_path / "ViceHook.log"
        loc_path = tmp_path / "locations.json"
        log_path.write_text(log, encoding="utf-8")
        loc_path.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        before = loc_path.read_text(encoding="utf-8")

        dry = run([str(log_path), "--locations", str(loc_path)])
        if dry.returncode != 0:
            print(dry.stdout)
            print(dry.stderr, file=sys.stderr)
            return 1
        if loc_path.read_text(encoding="utf-8") != before:
            print("dry-run wrote locations.json", file=sys.stderr)
            return 1
        report = json.loads(dry.stdout)
        if not report.get("dry_run"):
            print("expected dry_run true", file=sys.stderr)
            return 1
        ids = {item.get("id") for item in report["proposals"]}
        if "brians_lockup" not in ids or "exotic_animals_front" not in ids:
            print(f"missing proposed rows: {ids}", file=sys.stderr)
            return 1
        exotic = next(item for item in report["proposals"] if item.get("id") == "exotic_animals_front")
        if exotic["set_match"].get("robbery_location_hash") != "0xa6bc8c2f":
            print("front robbery candidate was not proposed", file=sys.stderr)
            return 1

        applied = run([str(log_path), "--locations", str(loc_path), "--apply"])
        if applied.returncode != 0:
            print(applied.stdout)
            print(applied.stderr, file=sys.stderr)
            return 1
        after = json.loads(loc_path.read_text(encoding="utf-8"))
        brian_after = next(row for row in after["locations"] if row["id"] == "brians_lockup")
        exotic_after = next(row for row in after["locations"] if row["id"] == "exotic_animals_front")
        if brian_after["match"]["interior_name_hash"] != interior:
            print("apply did not store the logged interior hash", file=sys.stderr)
            return 1
        if exotic_after["match"]["robbery_location_hash"] != "0xa6bc8c2f":
            print("apply did not store the logged robbery hash", file=sys.stderr)
            return 1
        if brian_after["verification"] != "unverified" or exotic_after["verification"] != "unverified":
            print("apply must leave verification unverified", file=sys.stderr)
            return 1
        if not (tmp_path / "locations.json.before-import-survey-log").is_file():
            print("apply did not copy the file first", file=sys.stderr)
            return 1

    print("test_import_survey_log: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
