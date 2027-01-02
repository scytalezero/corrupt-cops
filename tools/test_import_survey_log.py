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


def fail(message: str) -> int:
    print(message, file=sys.stderr)
    return 1


def main() -> int:
    seed = json.loads(LOCATIONS.read_text(encoding="utf-8"))
    brian = next(row for row in seed["locations"] if row["id"] == "brians_lockup")
    x = brian["bounds"]["core"]["x"]
    y = brian["bounds"]["core"]["y"]
    z = brian["bounds"]["core"]["z"]
    interior = brian["candidate_keys"]["interior_name_hash"][0]
    good_log = (
        f"[CorruptCops] debug robbery=0x0 interior={interior} room=0x0 "
        f"coords={x},{y},{z} faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n"
        "[CorruptCops] debug robbery=0xa6bc8c2f interior=0x9f3ca075 room=0x11 "
        "coords=-2460.4,-5981.4,4.4 faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n"
    )

    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        log_path = tmp_path / "ViceHook.log"
        loc_path = tmp_path / "locations.json"
        log_path.write_text(good_log, encoding="utf-8")
        loc_path.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        before = loc_path.read_text(encoding="utf-8")

        dry = run([str(log_path), "--locations", str(loc_path)])
        if dry.returncode != 0:
            print(dry.stdout)
            print(dry.stderr, file=sys.stderr)
            return 1
        if loc_path.read_text(encoding="utf-8") != before:
            return fail("dry-run wrote locations.json")
        report = json.loads(dry.stdout)
        if not report.get("dry_run"):
            return fail("expected dry_run true")
        ids = {item.get("id") for item in report["proposals"]}
        if "brians_lockup" not in ids or "exotic_animals_front" not in ids:
            return fail(f"missing proposed rows: {ids}")
        exotic = next(item for item in report["proposals"] if item.get("id") == "exotic_animals_front")
        if exotic.get("candidate_robbery") != "0xa6bc8c2f":
            return fail("front robbery hash was not kept as an unconfirmed candidate")
        if exotic["set_match"].get("robbery_location_hash"):
            return fail("logged robbery hash must not become a live match key")

        applied = run([str(log_path), "--locations", str(loc_path), "--apply"])
        if applied.returncode != 0:
            print(applied.stdout)
            print(applied.stderr, file=sys.stderr)
            return 1
        after = json.loads(loc_path.read_text(encoding="utf-8"))
        brian_after = next(row for row in after["locations"] if row["id"] == "brians_lockup")
        exotic_after = next(row for row in after["locations"] if row["id"] == "exotic_animals_front")
        if brian_after["match"]["interior_name_hash"] != interior:
            return fail("apply did not store the logged interior hash")
        if exotic_after["match"]["robbery_location_hash"] is not None:
            return fail("apply must not store a logged robbery hash as a live key")
        if exotic_after["candidate_keys"].get("robbery_location_hash") != "0xa6bc8c2f":
            return fail("apply did not keep the logged robbery hash as an unconfirmed candidate")
        if brian_after["verification"] != "verified" or exotic_after["verification"] != "verified":
            return fail("apply must mark only confirmed rows verified")
        unchecked = next(row for row in after["locations"] if row["id"] == "watson_bay_safehouse")
        watson_before = next(row for row in seed["locations"] if row["id"] == "watson_bay_safehouse")
        if unchecked.get("verified_for") != watson_before.get("verified_for"):
            return fail("apply without --bulk-verify-bounds changed a row that was not in the log")
        if unchecked["match"]["interior_name_hash"] is not None:
            return fail("apply without a watson sample wrote a live interior key")
        backups = list(tmp_path.glob("locations.json.before-import-survey-log-*"))
        if len(backups) != 1:
            return fail("apply did not write a timestamped backup")

        first_backup = backups[0].read_text(encoding="utf-8")
        applied_again = run([str(log_path), "--locations", str(loc_path), "--apply"])
        if applied_again.returncode != 0:
            print(applied_again.stdout)
            print(applied_again.stderr, file=sys.stderr)
            return 1
        backups_after = list(tmp_path.glob("locations.json.before-import-survey-log-*"))
        if backups[0].read_text(encoding="utf-8") != first_backup:
            return fail("second apply overwrote the first backup")
        if "nothing to change" not in applied_again.stderr:
            return fail("no-op apply should skip backup and rewrite")
        if len(backups_after) != 1:
            return fail("no-op apply wrote another backup")

        room_log = tmp_path / "room.log"
        room_loc = tmp_path / "room-locations.json"
        room_log.write_text(
            f"[CorruptCops] debug robbery=0x0 interior=0x0 room=0x9999 "
            f"coords={x},{y},{z} faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey dist=-1.0\n",
            encoding="utf-8",
        )
        room_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        room_before = room_loc.read_text(encoding="utf-8")
        room_apply = run([str(room_log), "--locations", str(room_loc), "--apply"])
        if room_apply.returncode != 0:
            print(room_apply.stdout)
            print(room_apply.stderr, file=sys.stderr)
            return 1
        if room_loc.read_text(encoding="utf-8") != room_before:
            return fail("room-key-only log promoted a row")
        room_after = json.loads(room_loc.read_text(encoding="utf-8"))
        brian_room = next(row for row in room_after["locations"] if row["id"] == "brians_lockup")
        brian_seed = next(row for row in seed["locations"] if row["id"] == "brians_lockup")
        if brian_room["candidate_keys"]["confirmed"] != brian_seed["candidate_keys"]["confirmed"]:
            return fail("room key alone changed confirmed")
        if brian_room["verification"] != brian_seed["verification"]:
            return fail("room key alone changed verification")
        if brian_room["match"] != brian_seed["match"]:
            return fail("room key alone changed live match keys")

        bad_log = tmp_path / "bad.log"
        bad_log.write_text(
            "[CorruptCops] debug robbery=0x0 interior=0x0 room=0x0 "
            "coords=1.2.3,-6552.6,3.2 faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n",
            encoding="utf-8",
        )
        bad = run([str(bad_log), "--locations", str(loc_path)])
        if bad.returncode != 0:
            print(bad.stdout)
            print(bad.stderr, file=sys.stderr)
            return fail("malformed coords crashed the importer")
        if "skipped malformed coords" not in bad.stderr:
            return fail("malformed coords were not skipped with a warning")
        bad_report = json.loads(bad.stdout)
        if bad_report["samples"] != 0:
            return fail("malformed coords were treated as a sample")

        def line(row_id: str, interior: str) -> str:
            row = next(item for item in seed["locations"] if item["id"] == row_id)
            core = row["bounds"]["core"]
            return (
                f"[CorruptCops] debug robbery=0x0 interior={interior} room=0x0 "
                f"coords={core['x']},{core['y']},{core['z']} faction=0x0 mission=0 event=0 "
                "match=none decision=vanilla reason=survey\n"
            )

        pass_log = tmp_path / "spot-pass.log"
        pass_log.write_text(
            line("brians_lockup", "0xc3555bdb")
            + line("kingpin_bowling", "0x6361c9ca")
            + line("watson_bay_safehouse", "0xad56dd7")
            + line("vespucci_mansion", "0xfda5e91c")
            + line("m7_compound", "0x64e1e720")
            + line("weed_grow", "0x5283de9d"),
            encoding="utf-8",
        )
        bulk_loc = tmp_path / "bulk-locations.json"
        bulk_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        bulk_before = bulk_loc.read_text(encoding="utf-8")
        bulk_dry = run([str(pass_log), "--locations", str(bulk_loc), "--bulk-verify-bounds"])
        if bulk_dry.returncode != 0:
            print(bulk_dry.stdout)
            print(bulk_dry.stderr, file=sys.stderr)
            return fail("bulk dry-run refused a passing spot-check log")
        if bulk_loc.read_text(encoding="utf-8") != bulk_before:
            return fail("bulk dry-run wrote locations.json")
        bulk_report = json.loads(bulk_dry.stdout)
        if not bulk_report.get("bulk_verify_bounds", {}).get("allowed"):
            return fail("passing spot-checks did not allow bulk bounds verify")

        two_log = tmp_path / "spot-two.log"
        two_log.write_text(
            line("brians_lockup", "0xc3555bdb") + line("kingpin_bowling", "0x6361c9ca"),
            encoding="utf-8",
        )
        two_loc = tmp_path / "two-locations.json"
        two_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        two_dry = run([str(two_log), "--locations", str(two_loc), "--bulk-verify-bounds"])
        if two_dry.returncode != 0:
            print(two_dry.stdout)
            print(two_dry.stderr, file=sys.stderr)
            return fail("bulk dry-run refused two passing spot-check places")
        two_report = json.loads(two_dry.stdout)
        if not two_report.get("bulk_verify_bounds", {}).get("allowed"):
            return fail("two passing spot-checks did not allow bulk bounds verify")
        two_apply = run([str(two_log), "--locations", str(two_loc), "--bulk-verify-bounds", "--apply"])
        if two_apply.returncode != 0:
            print(two_apply.stdout)
            print(two_apply.stderr, file=sys.stderr)
            return fail("bulk apply failed on two passing spot-check places")
        two_after = json.loads(two_loc.read_text(encoding="utf-8"))
        watson = next(row for row in two_after["locations"] if row["id"] == "watson_bay_safehouse")
        if watson["verification"] != "verified" or watson.get("verified_for") != "bounds":
            return fail("two-place bulk apply did not mark an unchecked remaining row verified for bounds")
        if watson["match"]["interior_name_hash"] is not None or watson["candidate_keys"]["confirmed"] is not False:
            return fail("two-place bulk apply promoted a candidate hash")

        dup_log = tmp_path / "spot-dup.log"
        dup_log.write_text(
            line("brians_lockup", "0xc3555bdb") + line("brians_lockup", "0xc3555bdb"),
            encoding="utf-8",
        )
        dup_loc = tmp_path / "dup-locations.json"
        dup_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        dup = run([str(dup_log), "--locations", str(dup_loc), "--bulk-verify-bounds"])
        if dup.returncode == 0:
            return fail("bulk accepted two lines from one spot-check place")
        dup_report = json.loads(dup.stdout)
        if dup_report.get("bulk_verify_bounds", {}).get("allowed"):
            return fail("duplicate lines from one place counted as two spot-check places")

        one_log = tmp_path / "spot-one.log"
        one_log.write_text(line("brians_lockup", "0xc3555bdb"), encoding="utf-8")
        one_loc = tmp_path / "one-locations.json"
        one_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        one_before = one_loc.read_text(encoding="utf-8")
        one = run([str(one_log), "--locations", str(one_loc), "--bulk-verify-bounds", "--apply"])
        if one.returncode == 0:
            return fail("bulk apply accepted a single spot-check place")
        if one_loc.read_text(encoding="utf-8") != one_before:
            return fail("refused one-place bulk apply still wrote locations.json")

        bulk_apply = run([str(pass_log), "--locations", str(bulk_loc), "--bulk-verify-bounds", "--apply"])
        if bulk_apply.returncode != 0:
            print(bulk_apply.stdout)
            print(bulk_apply.stderr, file=sys.stderr)
            return fail("bulk apply failed on a passing spot-check log")
        bulk_after = json.loads(bulk_loc.read_text(encoding="utf-8"))
        remaining = next(row for row in bulk_after["locations"] if row["id"] == "biker_hideout")
        if remaining["verification"] != "verified" or remaining.get("verified_for") != "bounds":
            return fail("bulk apply did not mark a remaining row verified for bounds")
        if remaining["match"]["interior_name_hash"] is not None or remaining["match"]["robbery_location_hash"] is not None:
            return fail("bulk apply promoted a candidate hash")
        if remaining["candidate_keys"]["confirmed"] is not False:
            return fail("bulk apply confirmed candidate keys")

        fail_log = tmp_path / "spot-fail.log"
        fail_log.write_text(
            line("brians_lockup", "0xc3555bdb")
            + "[CorruptCops] debug robbery=0x0 interior=0x6361c9ca room=0x0 "
            "coords=0,0,0 faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n",
            encoding="utf-8",
        )
        refuse_loc = tmp_path / "refuse-locations.json"
        refuse_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        refuse_before = refuse_loc.read_text(encoding="utf-8")
        refused = run([str(fail_log), "--locations", str(refuse_loc), "--bulk-verify-bounds", "--apply"])
        if refused.returncode == 0:
            return fail("bulk apply accepted a failed spot-check")
        if refuse_loc.read_text(encoding="utf-8") != refuse_before:
            return fail("refused bulk apply still wrote locations.json")
        if "bulk verify refused" not in refused.stderr:
            return fail("bulk refuse did not say why")

        overwrite_log = tmp_path / "spot-overwrite.log"
        overwrite_log.write_text(
            pass_log.read_text(encoding="utf-8")
            + "[CorruptCops] debug robbery=0x0 interior=0xdeadbeef room=0x0 "
            f"coords={x},{y - 20},{z} faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey\n"
            + line("brians_lockup", "0xc3555bdb"),
            encoding="utf-8",
        )
        overwrite = run([str(overwrite_log), "--locations", str(refuse_loc), "--bulk-verify-bounds"])
        if overwrite.returncode == 0:
            return fail("a later passing line hid an earlier failed spot-check")
        overwrite_report = json.loads(overwrite.stdout)
        if overwrite_report.get("bulk_verify_bounds", {}).get("allowed"):
            return fail("bulk stayed allowed after a failed spot-check line")

        wrong_candidate = tmp_path / "wrong-candidate.log"
        wrong_candidate.write_text(
            line("brians_lockup", "0xa404c49") + line("kingpin_bowling", "0xfc40d6ce"),
            encoding="utf-8",
        )
        wrong_loc = tmp_path / "wrong-locations.json"
        wrong_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        wrong = run([str(wrong_candidate), "--locations", str(wrong_loc), "--bulk-verify-bounds"])
        if wrong.returncode != 0:
            print(wrong.stdout)
            print(wrong.stderr, file=sys.stderr)
            return fail("a wrong interior candidate failed the coordinate spot-check")
        wrong_report = json.loads(wrong.stdout)
        if not wrong_report.get("bulk_verify_bounds", {}).get("allowed"):
            return fail("candidate disproven blocked bulk bounds verify")
        brian_wrong = next(item for item in wrong_report["proposals"] if item.get("id") == "brians_lockup")
        if not brian_wrong.get("spot_check_passed") or not brian_wrong.get("candidate_disproven"):
            return fail("wrong interior candidate was not marked disproven while coords passed")

        mixed_log = tmp_path / "mixed.log"
        mixed_loc = tmp_path / "mixed-locations.json"
        exotic = next(row for row in seed["locations"] if row["id"] == "exotic_animals_front")
        core = exotic["bounds"]["core"]
        mixed_log.write_text(
            f"[CorruptCops] debug robbery=0xa6bc8c2f interior=0xdeadbeef room=0x0 "
            f"coords={core['x']},{core['y']},{core['z']} faction=0x0 mission=0 event=0 "
            "match=none decision=vanilla reason=survey\n",
            encoding="utf-8",
        )
        mixed_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        mixed_before = mixed_loc.read_text(encoding="utf-8")
        mixed = run([str(mixed_log), "--locations", str(mixed_loc), "--apply"])
        if mixed.returncode != 0:
            print(mixed.stdout)
            print(mixed.stderr, file=sys.stderr)
            return fail("mixed-hash apply crashed")
        mixed_after = json.loads(mixed_loc.read_text(encoding="utf-8"))
        exotic_mixed = next(row for row in mixed_after["locations"] if row["id"] == "exotic_animals_front")
        if exotic_mixed["match"]["robbery_location_hash"] is not None:
            return fail("a logged robbery hash was stored as a live key")
        if mixed_before == mixed_loc.read_text(encoding="utf-8"):
            return fail("a passing coord sample with a logged interior wrote nothing")

        ped_log = tmp_path / "survey-ped.log"
        ped_log.write_text(
            good_log
            + "[CorruptCops] survey-ped i=0 pedtype=none copnative=0 rel=0x2836dad model=0x6000000000000001 faction=0x2836dad\n"
            + "[CorruptCops] survey-ped i=1 pedtype=none copnative=1 rel=0xc0ffee02 model=0x1 faction=0x0\n",
            encoding="utf-8",
        )
        ped = run([str(ped_log), "--locations", str(loc_path)])
        if ped.returncode != 0:
            print(ped.stdout)
            print(ped.stderr, file=sys.stderr)
            return fail("survey-ped lines crashed the importer")
        ped_report = json.loads(ped.stdout)
        if ped_report["samples"] != 2:
            return fail("survey-ped lines were treated as survey samples")

        learned_line = (
            "[17:41:43.691] [CorruptCops] learned robbery=0x9df37065 interior=0xa895cc2 "
            "room=0xd565a9e0 row=stash_house\n"
        )
        echo_line = (
            "[17:41:43.691] [Kerosene] addon corruptcops.main: [CorruptCops] learned "
            "robbery=0x9df37065 interior=0xa895cc2 room=0xd565a9e0 row=stash_house\n"
        )
        one_learned = tmp_path / "learned-one.log"
        one_learned.write_text(learned_line + echo_line + learned_line, encoding="utf-8")
        learned_loc = tmp_path / "learned-locations.json"
        learned_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        learned_before = learned_loc.read_text(encoding="utf-8")
        one_learned_run = run([str(one_learned), "--locations", str(learned_loc), "--promote-learned"])
        if one_learned_run.returncode != 0:
            print(one_learned_run.stdout)
            print(one_learned_run.stderr, file=sys.stderr)
            return fail("learned dry-run crashed")
        if learned_loc.read_text(encoding="utf-8") != learned_before:
            return fail("learned dry-run wrote locations.json")
        one_learned_report = json.loads(one_learned_run.stdout)
        stash_learned = next(item for item in one_learned_report["learned"] if item.get("id") == "stash_house")
        if stash_learned.get("sightings") != 1 or stash_learned.get("promote"):
            return fail("one encounter promoted learned keys")
        if stash_learned.get("lines") != 2:
            return fail("Kerosene echo was counted as a learned sighting")

        two_sessions = tmp_path / "learned-two.log"
        two_sessions.write_text(learned_line, encoding="utf-8")
        two_learned = run(
            [str(one_learned), str(two_sessions), "--locations", str(learned_loc), "--promote-learned"]
        )
        if two_learned.returncode != 0:
            print(two_learned.stdout)
            print(two_learned.stderr, file=sys.stderr)
            return fail("two-session learned dry-run crashed")
        two_report = json.loads(two_learned.stdout)
        stash_two = next(item for item in two_report["learned"] if item.get("id") == "stash_house")
        if stash_two.get("sightings") != 2 or not stash_two.get("promote"):
            return fail("two sessions did not propose learned promotion")

        two_encounters = tmp_path / "learned-gap.log"
        two_encounters.write_text(
            learned_line
            + "[17:43:00.000] [CorruptCops] learned robbery=0x9df37065 interior=0xa895cc2 "
            "room=0xd565a9e0 row=stash_house\n",
            encoding="utf-8",
        )
        gap_run = run([str(two_encounters), "--locations", str(learned_loc), "--promote-learned"])
        gap_report = json.loads(gap_run.stdout)
        stash_gap = next(item for item in gap_report["learned"] if item.get("id") == "stash_house")
        if stash_gap.get("sightings") != 2 or not stash_gap.get("promote"):
            return fail("two encounters 60 s apart did not propose learned promotion")

        apply_learned_run = run(
            [str(one_learned), str(two_sessions), "--locations", str(learned_loc), "--promote-learned", "--apply"]
        )
        if apply_learned_run.returncode != 0:
            print(apply_learned_run.stdout)
            print(apply_learned_run.stderr, file=sys.stderr)
            return fail("learned apply crashed")
        learned_after = json.loads(learned_loc.read_text(encoding="utf-8"))
        stash_after = next(row for row in learned_after["locations"] if row["id"] == "stash_house")
        if stash_after["match"]["robbery_location_hash"] != "0x9df37065":
            return fail("learned apply did not store the robbery hash as a live key")
        if stash_after["match"]["interior_name_hash"] != "0xa895cc2":
            return fail("learned apply did not store the interior hash as a live key")
        if stash_after["match"]["room_key"] != "0xd565a9e0":
            return fail("learned apply did not store the room key")

        owned = json.loads(LOCATIONS.read_text(encoding="utf-8"))
        owned["locations"].append(
            {
                "id": "test_legit_shop",
                "class": "legit",
                "match": {
                    "robbery_location_hash": "0x11223344",
                    "interior_name_hash": "0x55667788",
                    "room_key": None,
                },
                "candidate_keys": {"robbery_location_hash": "0xaabbccdd", "interior_name_hash": ["0xeeff0011"]},
            }
        )
        owned_loc = tmp_path / "owned-locations.json"
        owned_loc.write_text(json.dumps(owned), encoding="utf-8")

        def learned_pair(robbery: str, interior: str, row: str) -> tuple[Path, Path]:
            line = (
                f"[17:41:43.691] [CorruptCops] learned robbery={robbery} interior={interior} "
                f"room=0x1 row={row}\n"
            )
            first = tmp_path / f"{row}-{robbery}-a.log"
            second = tmp_path / f"{row}-{robbery}-b.log"
            first.write_text(line, encoding="utf-8")
            second.write_text(line, encoding="utf-8")
            return first, second

        legit_robbery_logs = learned_pair("0x11223344", "0xabc0001", "brooks_boatworks")
        legit_robbery = run(
            [str(legit_robbery_logs[0]), str(legit_robbery_logs[1]), "--locations", str(owned_loc), "--promote-learned"]
        )
        legit_robbery_item = next(
            item for item in json.loads(legit_robbery.stdout)["learned"] if item.get("id") == "brooks_boatworks"
        )
        if legit_robbery_item.get("promote"):
            return fail("a legit-owned robbery hash was promoted")
        if not any("reject robbery 0x11223344" in note and "test_legit_shop" in note for note in legit_robbery_item.get("notes", [])):
            return fail("legit-owned robbery rejection did not name the hash and owning row")

        legit_interior_logs = learned_pair("0xabc0002", "0x55667788", "brooks_boatworks")
        legit_interior = run(
            [str(legit_interior_logs[0]), str(legit_interior_logs[1]), "--locations", str(owned_loc), "--promote-learned"]
        )
        legit_interior_item = next(
            item for item in json.loads(legit_interior.stdout)["learned"] if item.get("id") == "brooks_boatworks"
        )
        if legit_interior_item.get("promote"):
            return fail("a legit-owned interior hash was promoted")
        if not any("reject interior 0x55667788" in note and "test_legit_shop" in note for note in legit_interior_item.get("notes", [])):
            return fail("legit-owned interior rejection did not name the hash and owning row")

        candidate_logs = learned_pair("0xaabbccdd", "0xabc0003", "brooks_boatworks")
        candidate_run = run(
            [str(candidate_logs[0]), str(candidate_logs[1]), "--locations", str(owned_loc), "--promote-learned"]
        )
        candidate_item = next(
            item for item in json.loads(candidate_run.stdout)["learned"] if item.get("id") == "brooks_boatworks"
        )
        if candidate_item.get("promote"):
            return fail("a candidate hash on another row was promoted")
        if not any("reject robbery 0xaabbccdd" in note and "test_legit_shop" in note for note in candidate_item.get("notes", [])):
            return fail("candidate-hash rejection did not name the hash and owning row")

        clean_logs = learned_pair("0xabc1001", "0xabc1002", "brooks_boatworks")
        clean_before = owned_loc.read_text(encoding="utf-8")
        clean_run = run(
            [str(clean_logs[0]), str(clean_logs[1]), "--locations", str(owned_loc), "--promote-learned"]
        )
        clean_item = next(item for item in json.loads(clean_run.stdout)["learned"] if item.get("id") == "brooks_boatworks")
        if not clean_item.get("promote"):
            return fail("a clean learned hash was not promoted")
        if owned_loc.read_text(encoding="utf-8") != clean_before:
            return fail("clean learned dry-run wrote locations.json")
        reject_apply = run(
            [
                str(legit_robbery_logs[0]),
                str(legit_robbery_logs[1]),
                "--locations",
                str(owned_loc),
                "--promote-learned",
                "--apply",
            ]
        )
        if reject_apply.returncode != 0:
            return fail("rejected learned apply crashed")
        owned_after = json.loads(owned_loc.read_text(encoding="utf-8"))
        brooks_after = next(row for row in owned_after["locations"] if row["id"] == "brooks_boatworks")
        if (brooks_after.get("match") or {}).get("robbery_location_hash") == "0x11223344":
            return fail("rejected learned apply wrote a legit-owned robbery hash")

        zero_learned = tmp_path / "learned-zero.log"
        zero_learned.write_text(
            "[19:16:13.000] [CorruptCops] learned robbery=0x0 interior=0x0 room=0x0 row=june_warehouse\n"
            "[19:16:14.000] [CorruptCops] learned robbery=0x0 interior=0x0 room=0x99 row=june_warehouse\n",
            encoding="utf-8",
        )
        zero_loc = tmp_path / "zero-locations.json"
        zero_loc.write_text(LOCATIONS.read_text(encoding="utf-8"), encoding="utf-8")
        zero_before = zero_loc.read_text(encoding="utf-8")
        zero_run = run([str(zero_learned), "--locations", str(zero_loc), "--promote-learned"])
        if zero_run.returncode != 0:
            print(zero_run.stdout)
            print(zero_run.stderr, file=sys.stderr)
            return fail("all-zero learned dry-run crashed")
        if zero_loc.read_text(encoding="utf-8") != zero_before:
            return fail("all-zero learned dry-run wrote locations.json")
        if "reject learned" not in zero_run.stderr or "0x0" not in zero_run.stderr:
            return fail("all-zero learned keys were not rejected with a logged reason")
        zero_report = json.loads(zero_run.stdout)
        if zero_report.get("learned"):
            for item in zero_report["learned"]:
                if item.get("promote") or item.get("sightings"):
                    return fail("all-zero or room-only learned keys were counted as a sighting")

        missing = run([str(pass_log), "--locations", str(tmp_path / "no-such-locations.json")])
        if missing.returncode == 0:
            return fail("missing locations path succeeded")
        if "missing locations" not in missing.stderr:
            return fail("missing locations path did not print a clear error")
        if "Traceback" in missing.stderr:
            return fail("missing locations path raised a traceback")

    print("test_import_survey_log: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
