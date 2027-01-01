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
# Pin every seed row so a class swap or an examples swap fails CI.
EXPECTED_CLASS = {
    "convenience_stores": "legit",
    "liquor_stores": "legit",
    "fast_food": "legit",
    "pawn_shops": "legit",
    "jewelry_stores": "legit",
    "yasmani_jewelry_jobs": "public",
    "payday_lenders": "legit",
    "public_shops_and_clubs": "legit",
    "jack_of_hearts": "legit",
    "strip_clubs": "legit",
    "pay_n_spray": "legit",
    "brians_lockup": "criminal",
    "donnies_trailer": "criminal",
    "dunk_fence": "criminal",
    "tyrones_apartment": "criminal",
    "moses_watkins_auto_parts": "criminal",
    "tropik_haze": "legit",
    "leonida_auto_world": "legit",
    "status_auto_imports": "legit",
    "civilian_vehicles_and_muggings": "legit",
    "small_banks": "legit",
    "large_bank_vaults": "legit",
    "atm_theft": "legit",
    "armored_trucks": "legit",
    "story_heists": "public",
    "m7_compound": "criminal",
    "biker_hideout": "criminal",
    "watson_bay_safehouse": "criminal",
    "casa_guardia": "criminal",
    "parlor_apartments": "criminal",
    "mill_station_radar_base": "criminal",
    "vespucci_mansion": "criminal",
    "walker_farm": "criminal",
    "palmer_fishing_warehouse": "criminal",
    "hog_stars_garage": "criminal",
    "irons_building_supply": "criminal",
    "janjaks_garage": "criminal",
    "saber_shipping_yard": "criminal",
    "saber_shipping_facility": "criminal",
    "chatfield_storage_logistics": "criminal",
    "carter_mining_boathouse": "criminal",
    "manatee_motel": "criminal",
    "illegal_sneaker_trade": "criminal",
    "slator_towing": "criminal",
    "leonida_carrier_warehouse": "criminal",
    "illegal_goods_store": "criminal",
    "exotic_animals_front": "criminal",
    "cigar_import_front": "criminal",
    "gas_station_meth_front": "criminal",
    "backroom_weed_front": "criminal",
    "kamar_devon_community_center": "criminal",
    "san4san_studio": "criminal",
    "june_warehouse": "criminal",
    "fishing_shacks": "criminal",
    "sunrise_rv_park": "criminal",
    "kingpin_bowling": "criminal",
    "la_cascara_motel": "criminal",
    "brooks_boatworks": "criminal",
    "stash_house": "criminal",
    "weed_grow": "criminal",
    "farm_fix_meth_lab": "criminal",
    "la_perle_trap_house": "criminal",
    "southside_trap_house": "criminal",
    "industrial_weed_grow": "criminal",
    "ocean_beach_lab": "criminal",
    "apollo_aggregates_stash": "public",
    "other_fixed_drug_stashes": "public",
    "loose_drug_caches": "public",
    "find_the_lost_drugs": "public",
    "cocaine_flamingos": "public",
    "gang_members_away_from_sites": "public",
    "strangers_and_freaks": "public",
    "street_racing": "public",
    "leisure_activities": "public",
    "classic_car_collection": "public",
    "progress_challenges": "public",
    "random_event_drug_deals": "public",
    "random_event_gang_encounters": "public",
    "random_event_robberies_in_progress": "public",
    "random_event_police_civilian": "public",
    "player_garages": "public",
    "player_safehouses": "public",
}
EXPECTED_EXAMPLES = {
    "convenience_stores": ['72 reported across Leonida'],
    "liquor_stores": ['14 reported'],
    "fast_food": ['23 tracked in the Progress menu'],
    "pawn_shops": ['Hamlet Pawn', 'Pawn City', "Ernesto's Pawn", '15 pawn shops'],
    "jewelry_stores": ['Victoria Lee Jeweler', 'Peacock', '20 jewelry stores'],
    "yasmani_jewelry_jobs": ['Three jewelry stores'],
    "payday_lenders": ['MoneyShift', 'Little Cuba', '7 total'],
    "public_shops_and_clubs": ['Jack of Hearts', 'Delights Cabaret', 'Ammu-Nation', "Pay 'n' Spray", 'Stock 305'],
    "jack_of_hearts": ['Jack of Hearts'],
    "strip_clubs": ['Jack of Hearts', 'Delights Cabaret'],
    "pay_n_spray": ["Pay 'n' Spray"],
    "brians_lockup": ["Brian's Lockup"],
    "donnies_trailer": ["Donnie's trailer"],
    "dunk_fence": ['Dunk'],
    "tyrones_apartment": ["Tyrone's apartment"],
    "moses_watkins_auto_parts": ['Moses at Watkins Auto Parts'],
    "tropik_haze": ['Yasmani at Tropik Haze vape & smoke shop, Little Cuba'],
    "leonida_auto_world": ['Randy at Leonida Auto World'],
    "status_auto_imports": ['Status Auto Imports'],
    "civilian_vehicles_and_muggings": ['Status Auto Imports cars', 'civilian cars sold to Moses or Randy'],
    "small_banks": ['Fleeca', 'Shorefront', 'Lombank', 'independents', '14 small branches'],
    "large_bank_vaults": ['Fleeca Ocean Beach', 'Lombank Downtown', '8 vaults'],
    "atm_theft": ['ATMs pulled out with a winch'],
    "armored_trucks": ['Security vans carrying marked bills or making vault deliveries'],
    "story_heists": ['The Cartel Heist (Sinfrontera National Bank)', 'VCIA Takedown'],
    "m7_compound": ['M7 Compound'],
    "biker_hideout": ['Biker Hideout'],
    "watson_bay_safehouse": ['Watson Bay Safehouse'],
    "casa_guardia": ['Casa Guardia'],
    "parlor_apartments": ['Parlor Apartments'],
    "mill_station_radar_base": ['Mill Station Radar Base'],
    "vespucci_mansion": ['Vespucci Mansion'],
    "walker_farm": ['Walker Farm'],
    "palmer_fishing_warehouse": ['Palmer Fishing Warehouse'],
    "hog_stars_garage": ['Hog Stars Garage'],
    "irons_building_supply": ['Irons Building Supply'],
    "janjaks_garage": ["JanJak's Garage"],
    "saber_shipping_yard": ['Saber Shipping Yard'],
    "saber_shipping_facility": ['Saber Shipping Facility'],
    "chatfield_storage_logistics": ['Chatfield Storage & Logistics'],
    "carter_mining_boathouse": ['Carter Mining Boathouse'],
    "manatee_motel": ['Manatee Motel (exotic animals)'],
    "illegal_sneaker_trade": ['Illegal Sneaker Trade'],
    "slator_towing": ['Slator Towing Inc (chop shop)'],
    "leonida_carrier_warehouse": ['Leonida Carrier Warehouse (illegal firearms)'],
    "illegal_goods_store": ['Illegal Goods Store (Ultimate Edition)'],
    "exotic_animals_front": ['Exotic Animals Front (liquor store)'],
    "cigar_import_front": ['Cigar Import Front (liquor store)'],
    "gas_station_meth_front": ['Gas Station Meth Front (convenience store)'],
    "backroom_weed_front": ['Backroom Weed Front (salon)'],
    "kamar_devon_community_center": ['Kamar Devon Community Center'],
    "san4san_studio": ['Sound4Sound Studio', 'San4San'],
    "june_warehouse": ['June Warehouse', 'Kolt & Associates pill vans at June Warehouse'],
    "fishing_shacks": ['Fishing Shacks'],
    "sunrise_rv_park": ['Sunrise RV Park'],
    "kingpin_bowling": ['Kingpin Bowling (abandoned)'],
    "la_cascara_motel": ['La Cascara Motel (abandoned)'],
    "brooks_boatworks": ['Brooks Boatworks'],
    "stash_house": ['Stash House'],
    "weed_grow": ['Weed Grow'],
    "farm_fix_meth_lab": ['Farm Fix Meth Lab'],
    "la_perle_trap_house": ['La Perle Trap House'],
    "southside_trap_house": ['Southside Trap House'],
    "industrial_weed_grow": ['Industrial Weed Grow'],
    "ocean_beach_lab": ['Ocean Beach Lab'],
    "apollo_aggregates_stash": ['Apollo Aggregates site northeast of Hamlet'],
    "other_fixed_drug_stashes": ['Stilt house off Corsair Key', 'Small Weed Farm', 'Sunlite Motel room 3C'],
    "loose_drug_caches": ["Chest behind Donnie's trailer", "Donnie's sunken boat"],
    "find_the_lost_drugs": ['Grassrivers', 'Burned Houses', 'Pelican Valley', 'fourth search area'],
    "cocaine_flamingos": ['125 collectible flamingos across Leonida'],
    "gang_members_away_from_sites": ['Final Chapter MC around Ambrosia', 'PTT Youngin$ in Southside and Vice-Dale County'],
    "strangers_and_freaks": ["Kirk's Skunk Ape hunt", 'Moses Watkins', 'Tyrone Russo', 'Randy Kozlov', 'Hit Kingpin Bowling'],
    "street_racing": ["Yago's races from Chapter 3 in Salton", '40 unique races'],
    "leisure_activities": ['Fishing', 'hunting with Bret Vogel', 'mud bogging', 'mini golf', 'pool', 'shooting ranges', 'Top Fun drones', 'diving'],
    "classic_car_collection": ['Abandoned classic cars for the collector Wyman (Ultimate Edition)'],
    "progress_challenges": ['Stick Ups', 'Carjacking Pro'],
    "random_event_drug_deals": ['Deal Gone Wrong', 'Swamp Deal', 'Smuggling Plane Deal at Wild Hog Point', 'Plane Crash at Key Lento'],
    "random_event_gang_encounters": ['Gang Ambush Outside a Store', 'San4San Drive-By', 'Following the Pill Dealers', 'Car Theft at Status Auto Imports'],
    "random_event_robberies_in_progress": ['PTT Store Robbery', 'Banana Robbery', 'Armored Truck Robbery', 'ATM Theft'],
    "random_event_police_civilian": ['Corrupt Cops Shake Down a Driver (Capri)', 'Police Raid a Gang Hangout', 'Help the Sahara Delivery Driver'],
    "player_garages": ['Mitchel Auto Center', '7th Avenue Garage'],
    "player_safehouses": ["Jason's house in Key Lento", 'Starlet Motel', 'Bayside Safehouse'],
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
    example_ids: dict[str, set[str]] = {}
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
        if "examples" in row and not isinstance(examples, list):
            fail(f"{loc_id}: examples must be an array when present")
        if not isinstance(examples, list):
            fail(f"{loc_id}: examples must be an array when present")
        for example in examples:
            if not isinstance(example, str) or not example.strip():
                fail(f"{loc_id}: each example must be a non-empty string")
            key = " ".join(example.split()).casefold()
            example_classes.setdefault(key, set()).add(row["class"])
            example_ids.setdefault(key, set()).add(loc_id)
        if not isinstance(row["reason"], str) or not row["reason"].strip():
            fail(f"{loc_id}: reason must be a non-empty string")
        if row["illegal_operation"] and not str(row["reason"]).strip():
            fail(f"{loc_id}: illegal_operation true needs a non-empty reason")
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
            fail(f"missing pinned row {loc_id}")
        if actual != expected:
            fail(f"{loc_id}: class must stay {expected}, got {actual}")
    extra = set(classes_by_id) - set(EXPECTED_CLASS)
    if extra:
        fail(f"unpinned rows: {sorted(extra)}")

    conflicts = {
        name: sorted(classes)
        for name, classes in example_classes.items()
        if len(classes) > 1
    }
    if conflicts:
        fail(f"same place listed under different classes: {conflicts}")

    allowed_shared = {"jack of hearts", "delights cabaret", "pay 'n' spray"}
    for name, ids in example_ids.items():
        if len(ids) > 1 and name not in allowed_shared:
            fail(f"same place listed under a new id: {name} in {sorted(ids)}")

    for loc_id, expected in EXPECTED_EXAMPLES.items():
        actual = None
        for row in locations:
            if row.get("id") == loc_id:
                actual = row.get("examples", [])
                break
        if actual != expected:
            fail(f"{loc_id}: examples must stay {expected}, got {actual}")

    print(f"validate_locations: {len(locations)} rows ok ({path})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
