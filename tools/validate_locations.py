#!/usr/bin/env python3
"""Validate the Phase 1 locations seed. Stdlib only. Does not touch the game."""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_PATH = ROOT / "data" / "locations.json"

APPROVED_CRIMINAL = {"gang_hideout_raid", "drug_or_stash", "criminal_business"}
CATEGORY_FOR_ACTIVITY = {
    "gang_hideout_raid": "hideout",
    "drug_or_stash": "criminal_business",
    "criminal_business": "criminal_business",
}
REQUIRED = (
    "id",
    "class",
    "category",
    "activity_type",
    "reason",
    "illegal_operation",
    "faction",
    "bounds",
    "vehicles",
    "match",
    "verification",
    "sources",
)
MATCH_KEYS = ("robbery_location_hash", "interior_name_hash", "room_key")
FRONT_IDS = {
    "exotic_animals_front",
    "cigar_import_front",
    "gas_station_meth_front",
    "backroom_weed_front",
}
# Bryan's decisions that the seed must keep. Other rows may be added later.
EXPECTED_CLASS = {
    "exotic_animals_front": "criminal",
    "cigar_import_front": "criminal",
    "gas_station_meth_front": "criminal",
    "backroom_weed_front": "criminal",
    "palmer_fishing_warehouse": "criminal",
    "hog_stars_garage": "criminal",
    "irons_building_supply": "criminal",
    "janjaks_garage": "criminal",
    "saber_shipping_yard": "criminal",
    "saber_shipping_facility": "criminal",
    "chatfield_storage_logistics": "criminal",
    "carter_mining_boathouse": "criminal",
    "kamar_devon_community_center": "criminal",
    "san4san_studio": "criminal",
    "brians_lockup": "criminal",
    "donnies_trailer": "criminal",
    "dunk_fence": "criminal",
    "tyrones_apartment": "criminal",
    "moses_watkins_auto_parts": "criminal",
    "pawn_shops": "legit",
    "payday_lenders": "legit",
    "jack_of_hearts": "legit",
    "strip_clubs": "legit",
    "pay_n_spray": "legit",
    "leonida_auto_world": "legit",
    "status_auto_imports": "legit",
    "tropik_haze": "legit",
    "player_garages": "public",
    "player_safehouses": "public",
    "loose_drug_caches": "public",
}


def fail(message: str) -> None:
    print(f"validate_locations: {message}", file=sys.stderr)
    raise SystemExit(1)


def main(argv: list[str]) -> int:
    path = Path(argv[1]) if len(argv) > 1 else DEFAULT_PATH
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        fail(f"missing {path}")
    except json.JSONDecodeError as exc:
        fail(f"{path} is not valid JSON: {exc}")

    if not isinstance(data, dict):
        fail("top level must be an object")
    if data.get("schema_version") != 1:
        fail("schema_version must be 1")
    locations = data.get("locations")
    if not isinstance(locations, list) or not locations:
        fail("locations must be a non-empty array")

    seen: set[str] = set()
    fronts_seen: set[str] = set()
    classes_by_id: dict[str, str] = {}
    example_classes: dict[str, set[str]] = {}
    for index, row in enumerate(locations):
        if not isinstance(row, dict):
            fail(f"row {index} is not an object")
        missing = [key for key in REQUIRED if key not in row]
        if missing:
            fail(f"row {index} missing {missing}")
        loc_id = row["id"]
        if not isinstance(loc_id, str) or not loc_id:
            fail(f"row {index} has an empty id")
        if loc_id in seen:
            fail(f"duplicate id {loc_id}")
        seen.add(loc_id)
        if row["verification"] != "unverified":
            fail(f"{loc_id}: verification must be unverified")
        if row["class"] not in {"legit", "criminal", "public"}:
            fail(f"{loc_id}: class must be legit, criminal or public")
        classes_by_id[loc_id] = row["class"]
        examples = row.get("examples", [])
        if examples and not isinstance(examples, list):
            fail(f"{loc_id}: examples must be an array when present")
        for example in examples:
            if not isinstance(example, str) or not example.strip():
                fail(f"{loc_id}: each example must be a non-empty string")
            example_classes.setdefault(example, set()).add(row["class"])
        if not isinstance(row["reason"], str) or not row["reason"].strip():
            fail(f"{loc_id}: reason must be a non-empty string")
        if not isinstance(row["illegal_operation"], bool):
            fail(f"{loc_id}: illegal_operation must be a boolean")
        if row["faction"] != []:
            fail(f"{loc_id}: seed faction must be empty until a survey")
        if row["bounds"] is not None:
            fail(f"{loc_id}: seed bounds must be null until a survey")
        if row["vehicles"] != []:
            fail(f"{loc_id}: seed vehicles must be empty until a survey")
        match = row["match"]
        if not isinstance(match, dict):
            fail(f"{loc_id}: match must be an object")
        for key in MATCH_KEYS:
            if key not in match:
                fail(f"{loc_id}: match missing {key}")
            if match[key] is not None:
                fail(f"{loc_id}: match.{key} must be null until a survey")
        sources = row["sources"]
        if not isinstance(sources, list) or not sources:
            fail(f"{loc_id}: sources must be a non-empty array")
        if not all(isinstance(item, str) and item.startswith("http") for item in sources):
            fail(f"{loc_id}: each source must be an http(s) link")

        if row["class"] == "criminal":
            activity = row["activity_type"]
            if activity not in APPROVED_CRIMINAL:
                fail(f"{loc_id}: criminal activity_type {activity!r} is not approved")
            expected = CATEGORY_FOR_ACTIVITY[activity]
            if row["category"] != expected:
                fail(f"{loc_id}: category {row['category']!r} does not match {activity}")
            if row["illegal_operation"]:
                if "Illegal Operation" not in row["reason"]:
                    fail(f"{loc_id}: front override reason must mention Illegal Operation")
                fronts_seen.add(loc_id)
        elif row["illegal_operation"]:
            fail(f"{loc_id}: illegal_operation is only for criminal front overrides")

    missing_fronts = FRONT_IDS - fronts_seen
    if missing_fronts:
        fail(f"missing front override rows: {sorted(missing_fronts)}")
    extra_fronts = fronts_seen - FRONT_IDS
    if extra_fronts:
        fail(f"unexpected front override rows: {sorted(extra_fronts)}")

    for loc_id, expected in EXPECTED_CLASS.items():
        actual = classes_by_id.get(loc_id)
        if actual is None:
            fail(f"missing decided row {loc_id}")
        if actual != expected:
            fail(f"{loc_id}: class must stay {expected}, got {actual}")

    conflicts = {
        name: sorted(classes)
        for name, classes in example_classes.items()
        if len(classes) > 1
    }
    if conflicts:
        fail(f"same place listed under different classes: {conflicts}")

    print(f"validate_locations: {len(locations)} rows ok ({path})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
