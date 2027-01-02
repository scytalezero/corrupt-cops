#!/usr/bin/env python3
"""Validate the Phase 1 locations seed. Stdlib only. Does not touch the game."""
from __future__ import annotations

import json
import re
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


HASH_RE = re.compile(r"^0x[0-9a-fA-F]+$")


def norm_hash_text(value: object) -> str:
    return f"0x{int(str(value), 16):x}"
CRIMINAL_IDS = {loc_id for loc_id, klass in EXPECTED_CLASS.items() if klass == "criminal"}
COMPOUND_GROUNDS_MAX = 250.0
COMPOUND_GROUNDS_MIN = 150.0
BUSINESS_GROUNDS_MIN = 75.0
FRONT_GROUNDS_MAX = 35.0
FRONT_CORE = 25.0
BUSINESS_CORE = 40.0
COMPOUND_CORE = 50.0
FRONT_ROBBERY_CANDIDATES = {
    "exotic_animals_front": "0xa6bc8c2f",
    "cigar_import_front": "0x74b5f13b",
    "gas_station_meth_front": "0x45bb24f9",
}
GAME_FILE_MARKERS = (
    "leonidapedia.wiki",
    "jeanropke.github.io/GTAVIMap",
    "gta6-leonida-data",
)


def fail(message: str) -> None:
    print(f"validate_locations: {message}", file=sys.stderr)
    raise SystemExit(1)


def is_number(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def validate_sphere(loc_id: str, name: str, sphere: object) -> tuple[float, float, float, float]:
    if not isinstance(sphere, dict):
        fail(f"{loc_id}: bounds.{name} must be an object")
    for key in ("x", "y", "z", "radius"):
        if key not in sphere or not is_number(sphere[key]):
            fail(f"{loc_id}: bounds.{name}.{key} must be a number")
    radius = float(sphere["radius"])
    if radius <= 0 or radius > COMPOUND_GROUNDS_MAX:
        fail(f"{loc_id}: bounds.{name}.radius must be between 0 and {COMPOUND_GROUNDS_MAX:.0f} m")
    return float(sphere["x"]), float(sphere["y"]), float(sphere["z"]), radius


def validate_hash_or_null(loc_id: str, label: str, value: object) -> None:
    if value is None:
        return
    if not isinstance(value, str) or not HASH_RE.match(value):
        fail(f"{loc_id}: {label} must be null or a 0x hex string")


def validate_bounds_and_candidates(row: dict) -> None:
    loc_id = row["id"]
    bounds = row["bounds"]
    if row["class"] != "criminal":
        if bounds is not None:
            fail(f"{loc_id}: non-criminal seed bounds must stay null")
        if "candidate_keys" in row:
            fail(f"{loc_id}: candidate_keys belong only on criminal rows")
        if "coord_source" in row:
            fail(f"{loc_id}: coord_source belongs only on criminal rows")
        return

    if not isinstance(bounds, dict):
        fail(f"{loc_id}: criminal bounds must be filled from the online game-file centres")
    core = validate_sphere(loc_id, "core", bounds.get("core"))
    grounds = validate_sphere(loc_id, "grounds", bounds.get("grounds"))
    if grounds[3] < core[3]:
        fail(f"{loc_id}: grounds radius must be at least the core radius")
    if core[:3] != grounds[:3]:
        fail(f"{loc_id}: core and grounds must share the same centre")
    radius_source = row.get("radius_source")
    if not isinstance(radius_source, dict) or not isinstance(radius_source.get("grounds"), str) or not radius_source["grounds"].strip():
        fail(f"{loc_id}: criminal rows need radius_source.grounds")
    if radius_source.get("grounds_m") != grounds[3]:
        fail(f"{loc_id}: radius_source.grounds_m must match bounds.grounds.radius")
    compound = row["activity_type"] in {"gang_hideout_raid", "drug_or_stash"}
    front = loc_id in FRONT_IDS or row.get("illegal_operation") is True
    if front:
        if core[3] != FRONT_CORE:
            fail(f"{loc_id}: front core radius must stay {FRONT_CORE:.0f} m")
        if grounds[3] != 35.0:
            fail(f"{loc_id}: front grounds must stay 35 m")
        if radius_source["grounds"] != "front_tight":
            fail(f"{loc_id}: front rows need radius_source front_tight")
    elif compound:
        if core[3] != COMPOUND_CORE:
            fail(f"{loc_id}: compound core radius must be {COMPOUND_CORE:.0f} m")
        if grounds[3] < COMPOUND_GROUNDS_MIN or grounds[3] > COMPOUND_GROUNDS_MAX:
            fail(f"{loc_id}: compound grounds radius must be between {COMPOUND_GROUNDS_MIN:.0f} and {COMPOUND_GROUNDS_MAX:.0f} m")
        kind = radius_source["grounds"]
        if kind == "bryan_compound_150m":
            if grounds[3] != COMPOUND_GROUNDS_MIN:
                fail(f"{loc_id}: bryan_compound_150m grounds must be 150 m")
        elif kind.startswith("lp_trigger_volume:"):
            if grounds[3] < COMPOUND_GROUNDS_MIN:
                fail(f"{loc_id}: a kept trigger volume must still meet the 150 m floor")
        else:
            fail(f"{loc_id}: compound radius_source must be bryan_compound_150m or a trigger volume at least 150 m")
    else:
        if core[3] != BUSINESS_CORE:
            fail(f"{loc_id}: non-front criminal business core radius must be {BUSINESS_CORE:.0f} m")
        if grounds[3] < BUSINESS_GROUNDS_MIN:
            fail(f"{loc_id}: non-front criminal grounds must be at least {BUSINESS_GROUNDS_MIN:.0f} m")
        if radius_source["grounds"] != "bryan_floor_75m":
            fail(f"{loc_id}: non-front criminal businesses need radius_source bryan_floor_75m")

    source = row.get("coord_source")
    if not isinstance(source, dict):
        fail(f"{loc_id}: criminal rows need coord_source")
    urls = source.get("urls")
    if not isinstance(urls, list) or not urls:
        fail(f"{loc_id}: coord_source.urls must be a non-empty array")
    if not all(isinstance(item, str) and item.startswith("http") for item in urls):
        fail(f"{loc_id}: each coord_source url must be an http(s) link")
    if not any(marker in url for url in urls for marker in GAME_FILE_MARKERS):
        fail(f"{loc_id}: coord_source.urls must include a game-file source")
    if not isinstance(source.get("centre_from"), str) or not source["centre_from"].strip():
        fail(f"{loc_id}: coord_source.centre_from must name the source of the centre")
    disagree = source.get("disagreement_m")
    if disagree is not None and not is_number(disagree):
        fail(f"{loc_id}: coord_source.disagreement_m must be a number or null")
    if loc_id in {"m7_compound", "weed_grow"}:
        alts = source.get("alt_centres")
        if not isinstance(alts, list) or not alts:
            fail(f"{loc_id}: disagreement rows need coord_source.alt_centres for the other source")
        for alt in alts:
            if not isinstance(alt, dict) or not all(is_number(alt.get(k)) for k in ("x", "y", "z")):
                fail(f"{loc_id}: each alt centre needs numeric x, y, z")
            dx = float(alt["x"]) - grounds[0]
            dy = float(alt["y"]) - grounds[1]
            dz = float(alt["z"]) - grounds[2]
            if (dx * dx + dy * dy + dz * dz) ** 0.5 > grounds[3] + 0.01:
                fail(f"{loc_id}: grounds radius must cover the other source point")
    for url in urls:
        if url not in row["sources"]:
            fail(f"{loc_id}: sources must include coord_source url {url}")

    candidates = row.get("candidate_keys")
    if not isinstance(candidates, dict):
        fail(f"{loc_id}: criminal rows need candidate_keys")
    confirmed = candidates.get("confirmed")
    if confirmed not in (True, False):
        fail(f"{loc_id}: candidate_keys.confirmed must be a boolean")
    status = candidates.get("interior_joaat_status")
    if status is not None and status not in {"disproven", "suspect"}:
        fail(f"{loc_id}: candidate_keys.interior_joaat_status must be disproven or suspect")
    validate_hash_or_null(loc_id, "candidate_keys.robbery_location_hash", candidates.get("robbery_location_hash"))
    interiors = candidates.get("interior_name_hash")
    if not isinstance(interiors, list):
        fail(f"{loc_id}: candidate_keys.interior_name_hash must be an array")
    for item in interiors:
        validate_hash_or_null(loc_id, "candidate_keys.interior_name_hash[]", item)
        if item is None:
            fail(f"{loc_id}: candidate interior hashes must not be null")
    if candidates.get("room_key") is not None:
        fail(f"{loc_id}: candidate_keys.room_key must stay null until a survey")
    expected_robbery = FRONT_ROBBERY_CANDIDATES.get(loc_id)
    if expected_robbery:
        if candidates.get("robbery_location_hash") != expected_robbery:
            fail(f"{loc_id}: candidate robbery hash must stay {expected_robbery}")
    elif loc_id == "backroom_weed_front":
        if candidates.get("robbery_location_hash") is not None:
            fail(f"{loc_id}: salon front has no robbery-location candidate")
    elif loc_id == "brians_lockup":
        if candidates.get("robbery_unconfirmed") is not True:
            fail(f"{loc_id}: logged robbery hash must stay an unconfirmed candidate")
        if not candidates.get("robbery_location_hash"):
            fail(f"{loc_id}: logged robbery hash must be stored as an unconfirmed candidate")
    elif loc_id == "kingpin_bowling":
        if candidates.get("robbery_unconfirmed") is not False:
            fail(f"{loc_id}: Kingpin robbery hash 0xf30fd614 is a confirmed live key")
        if not candidates.get("robbery_location_hash"):
            fail(f"{loc_id}: Kingpin must keep robbery hash 0xf30fd614")
    elif candidates.get("robbery_location_hash") is not None:
        fail(f"{loc_id}: only the three mapped fronts carry a candidate robbery hash")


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
        if row["class"] == "criminal":
            if row["verification"] not in {"unverified", "verified"}:
                fail(f"{loc_id}: criminal verification must be unverified or verified")
        elif row["verification"] != "unverified":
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
        faction = row["faction"]
        if not isinstance(faction, list):
            fail(f"{loc_id}: faction must be an array")
        source = row.get("faction_source")
        if faction:
            if row["class"] != "criminal":
                fail(f"{loc_id}: only criminal rows may list a faction")
            if not isinstance(source, dict):
                fail(f"{loc_id}: every faction value needs faction_source")
            status = source.get("status")
            if status not in {"confirmed", "source-only"}:
                fail(f"{loc_id}: faction_source.status must be confirmed or source-only")
            if not isinstance(source.get("from"), str) or not source["from"].strip():
                fail(f"{loc_id}: faction_source.from must name the source")
            for item in faction:
                if not isinstance(item, str) or not HASH_RE.match(item):
                    fail(f"{loc_id}: faction values must be 0x hex strings")
            kolt_rows = {
                "brooks_boatworks",
                "stash_house",
                "june_warehouse",
                "kingpin_bowling",
                "la_cascara_motel",
            }
            if status == "confirmed":
                if loc_id not in kolt_rows:
                    fail(f"{loc_id}: only Kolt & Associates rows may mark faction confirmed")
                if [norm_hash_text(item) for item in faction] != ["0x15ec0179"]:
                    fail(f"{loc_id}: confirmed faction must be 0x15ec0179")
            elif loc_id in kolt_rows:
                fail(f"{loc_id}: Kolt & Associates faction 0x15ec0179 must be confirmed from s3.log")
        elif source is not None:
            if not isinstance(source, dict) or source.get("status") != "none":
                fail(f"{loc_id}: empty faction may only carry faction_source.status none")
        if row["vehicles"] != []:
            fail(f"{loc_id}: seed vehicles must be empty until a survey")
        match = row["match"]
        if not isinstance(match, dict):
            fail(f"{loc_id}: match must be an object")
        for key in MATCH_KEYS:
            if key not in match:
                fail(f"{loc_id}: match missing {key}")
            if match[key] is not None:
                validate_hash_or_null(loc_id, f"match.{key}", match[key])
        if row["class"] == "criminal":
            if "room_optional" not in match or match["room_optional"] not in (True, False):
                fail(f"{loc_id}: criminal rows need match.room_optional true or false")
            front = loc_id in FRONT_IDS or row.get("illegal_operation") is True
            if front and match["room_optional"] is True:
                fail(f"{loc_id}: fronts cannot set match.room_optional")
            if not front and match["room_optional"] is not True:
                fail(f"{loc_id}: non-front criminal rows need match.room_optional true")
            if match["room_optional"] is True and match.get("interior_name_hash") and row["verification"] != "verified":
                fail(f"{loc_id}: room_optional with a live interior needs verification verified")
        elif "room_optional" in match:
            fail(f"{loc_id}: room_optional belongs only on criminal rows")
        if row["class"] == "criminal" and row["verification"] == "verified":
            verified_for = row.get("verified_for")
            candidates = row.get("candidate_keys") or {}
            if loc_id in {"brians_lockup", "kingpin_bowling"}:
                if verified_for != "interior_and_room":
                    fail(f"{loc_id}: spot-checked row must be verified_for interior_and_room")
                if not match["interior_name_hash"] or not match["room_key"]:
                    fail(f"{loc_id}: live interior and room keys must come from the session-2 log")
                if candidates.get("confirmed") is not True:
                    fail(f"{loc_id}: confirmed live interior and room keys need candidate_keys.confirmed true")
                if candidates.get("interior_joaat_status") != "disproven":
                    fail(f"{loc_id}: joaat interior candidates must be marked disproven")
                want_interior = {"brians_lockup": "0xa404c49", "kingpin_bowling": "0xfc40d6ce"}[loc_id]
                want_room = {"brians_lockup": "0xe6bf3105", "kingpin_bowling": "0xdbd872aa"}[loc_id]
                want_robbery = {"brians_lockup": "0x2e12ef97", "kingpin_bowling": "0xf30fd614"}[loc_id]
                if norm_hash_text(match["interior_name_hash"]) != want_interior:
                    fail(f"{loc_id}: live interior must be the session-2 logged hash {want_interior}")
                if norm_hash_text(match["room_key"]) != want_room:
                    fail(f"{loc_id}: live room must be the session-2 logged hash {want_room}")
                if loc_id == "brians_lockup":
                    if match["robbery_location_hash"] is not None:
                        fail(f"{loc_id}: logged robbery hash must not be a live match key")
                    if norm_hash_text(candidates.get("robbery_location_hash")) != want_robbery:
                        fail(f"{loc_id}: unconfirmed robbery candidate must be {want_robbery}")
                else:
                    if not match["robbery_location_hash"] or norm_hash_text(match["robbery_location_hash"]) != want_robbery:
                        fail(f"{loc_id}: live robbery hash must be the surveyed Kingpin hash {want_robbery}")
                    if norm_hash_text(candidates.get("robbery_location_hash")) != want_robbery:
                        fail(f"{loc_id}: candidate robbery hash must stay {want_robbery}")
            else:
                if verified_for != "bounds":
                    fail(f"{loc_id}: bulk-verified criminal rows must be verified_for bounds")
                if any(match[key] is not None for key in MATCH_KEYS):
                    fail(f"{loc_id}: bounds-only rows must keep live match keys null")
                if candidates.get("confirmed") is not False:
                    fail(f"{loc_id}: bounds-only rows must keep candidate_keys.confirmed false")
        elif any(match[key] is not None for key in MATCH_KEYS):
            fail(f"{loc_id}: match keys must be null until an in-game confirmation")
        sources = row["sources"]
        if not isinstance(sources, list) or not sources:
            fail(f"{loc_id}: sources must be a non-empty array")
        if not all(isinstance(item, str) and item.startswith("http") for item in sources):
            fail(f"{loc_id}: each source must be an http(s) link")
        validate_bounds_and_candidates(row)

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
    missing_criminal = CRIMINAL_IDS - {row["id"] for row in locations if row.get("class") == "criminal"}
    if missing_criminal:
        fail(f"missing criminal rows: {sorted(missing_criminal)}")
    if len(CRIMINAL_IDS) != 45:
        fail("expected 45 criminal rows")
    unverified_criminal = [
        row["id"] for row in locations if row.get("class") == "criminal" and row.get("verification") != "verified"
    ]
    if unverified_criminal:
        fail(f"criminal rows still unverified after the session-2 bulk bounds step: {unverified_criminal}")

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
