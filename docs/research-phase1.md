# Phase 1 feasibility: police only for crimes against legit establishments

This note uses NativeDB (`nativedb/natives-1794606036.json`, 6,829 natives), ViceHook's added names (`nativedb/native-names.json`), the SDK headers, the SDK docs, and `notebook/`. Nothing here was run in the real game. Passing the fake-game tests does not prove any of these natives.

Confidence tags used below:

- **named & documented**: the name and id appear in NativeDB and/or the ViceHook SDK (`natives.h` / `native-names.json`). NativeDB confidence is given in parentheses.
- **seen in notebook**: the kit notebook recorded a game or fake-game observation. The entry is cited.
- **guessed**: a proposed use that the tables and notebook do not confirm.

NativeDB `verified-*` means ViceHook checked behaviour. `corroborated` / `inferred-*` / `guide` names are not behaviour-checked unless the notebook says so.

## Phase 1 goal

Robbing or attacking a **legit establishment** should leave police response and wanted stars as the game normally does them. Taking on a **criminal-owned location** (gang hideout, drug front, other criminal establishment) should produce **no police dispatch and no wanted stars**. After that incident, normal wanted behaviour must come back.

The open question in `docs/project-plan.md` is how the game marks a place as legit vs criminal-owned.

## (a) Detecting a crime or robbery, and where it is

### What the tables actually give us

GTA VI in this build has a first-class **robbery location** list (shops and similar hold-up sites). ViceHook named those natives from code and scripts; none of them are `verified-*` except the robber-component pair.

| Native | Id | Tag | Why it matters |
|---|---|---|---|
| `VI_GET_ROBBERY_LOCATION_NEAR_COORDS` | `0x9CC1940246AC4957` | named & documented (`inferred-descriptive`) | Hash of a robbery location within a radius of a point, or 0. Skips locations in state 7; one flag also keeps only state 1. |
| `VI_GET_ROBBERY_LOCATION_OF_PED` | `0x916768C5DC5526AD` | named & documented (`inferred-descriptive`) | Location the ped is in now, or the nearest location that lists the ped as a robber. |
| `VI_GET_ROBBERY_LOCATION_DATA` | `0x31A680B23ADA811A` | named & documented (`inferred-descriptive`) | Position, id and state of a named robbery location. Scripts compare state with 2 and 7. |
| `VI_GET_ROBBERY_LOCATION_DATA_BY_INDEX` | `0x28615A54F6695440` | named & documented (`inferred-descriptive`) | Walk the loaded robbery-location list. |
| `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE` | `0xBB37C9E0E033A2A5` | named & documented (`inferred-descriptive`) | True when that location's alarm is on. |
| `VI_HAS_ROBBER_FLAG_SET` | `0x3666A6F0D1E16AE4` | named & documented (`inferred-descriptive`) | Ped is on the location's robber list with a flag bit. Bit meanings unknown. |
| `VI_DOES_PED_HAVE_ROBBER_COMPONENT` | `0x6048892F1BEB51B4` | named & documented (`verified-descriptive`) | Ped has the robber component. |
| `VI_SET_PED_ROBBER_ENABLED` | `0x0309AB028BDB9FDC` | named & documented (`verified-descriptive`) | Turns that component on or off. Phase 1 should not need to write this. |
| `VI_HAS_PED_ROBBERY_MEMORY` | `0x9F5C423BCDBE8347` | named & documented (`inferred-descriptive`) | Ped remembers a hold-up memory type. |
| `PLAYER::PLAYER_PED_ID` | `0x6471F11FF69D8A77` | named & documented (`verified-medium`); seen in notebook (`notebook/functions.md`, "Player and entities") | The player character. |
| `ENTITY::GET_ENTITY_COORDS` | `0x6C660BB25792A0F9` | named & documented (`verified-medium`); seen in notebook (`notebook/functions.md`) | Position of the player or a victim. |
| `PLAYER::GET_PLAYER_WANTED_LEVEL` | `0xF6740262543ACD06` | named & documented (`verified-medium`); seen in notebook (`notebook/functions.md`, "Police") | Wanted stars. Takes the character, not a player number. |
| `LAW::GET_WANTED_SCORE` | `0xB7E09B7422A029FE` | named & documented (`corroborated`) | Wanted score for a ped. |
| `LAW::ARE_WITNESSES_ACTIVE` | `0xD7790B74961E7E88` | named & documented (`corroborated`) | Witnesses are active for a ped. |
| `LAW::IS_LAW_INCIDENT_ACTIVE` | `0xEA75345552BFE39C` | named & documented (`guide-order-conflict`) | Name may be wrong. Prefer the `VI_GET_WANTED_INCIDENT_*` family. |
| `VI_GET_WANTED_INCIDENT_BY_PLAYER` | `0xC6083B9EAAA46238` | named & documented (`inferred-descriptive`) | Law-incident id for a player, or -1. |
| `VI_GET_WANTED_INCIDENT_COORDS` | `0x0AD17D3FEACC4526` | named & documented (`inferred-descriptive`) | Place of that incident. |
| `VI_GET_WANTED_INCIDENT_INFO` | `0x0D1C6CB33404B6AE` | named & documented (`inferred-descriptive`) | Struct of incident state, including search centre. Needs an `alignas(16)` buffer. |
| `VI_GET_PED_WITNESSED_CRIME` | `0xC10B2518DEDEC47C` | named & documented (`inferred-descriptive`) | First active crime a witness knows. 160-byte block; crime type at byte 132. |
| `VI_IS_PED_RESPONDING_TO_WITNESSED_CRIME` | `0xAF04EFE13F20E9E6` | named & documented (`inferred-descriptive`) | Ped is acting on a witnessed crime and has not started the report. Old name `IS_INTERIOR_SCENE` was wrong. |
| `LAW::_GET_CRIME_DISPATCH_TYPE_FOR_PLAYER` | `0xEBE3619BEB718537` | named & documented (`guide`) | Dispatch type. Unchecked third-party name. |
| `PED::IS_PED_SHOOTING` | `0x32F80E5ECB9E97D7` | named & documented (`corroborated`) | Fallback crime signal. |
| `PED::IS_PED_IN_MELEE_COMBAT` | `0xE152AEA6B1DF64D3` | named & documented (`corroborated`); seen in notebook (`notebook/functions.md`, "Orders to characters") | Melee fight in progress. |
| `ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY` | `0xEEBC537984918413` | named & documented (`corroborated`); seen in notebook (`notebook/functions.md`, marked probable) | Who damaged whom. Better than watching health, which can drop by itself (`notebook/faults.md`). |
| ViceHook event `wanted_changed` | SDK `eventSubscribe` | named & documented (SDK `docs/wiki/cpp-events-and-storage.md`) | Fires when wanted stars change: `{"level":N,"was":M}`. |
| Kerosene `KEROSENE_EVENT_WANTED_CHANGED` | addon API 1.3 | named & documented (`docs/KEROSENE-ADDONS.md`) | Same idea from Kerosene. |

There is **no** NativeDB native named `GET_NAME_OF_ZONE` or `GET_ZONE_AT_COORDS` in this build. Street names exist: `PATHFIND::GET_STREET_NAME_AT_COORD` `0x4B3E1B3FD14BEF8D` (named & documented, `corroborated`). Law jurisdiction exists: `VI_GET_LAW_AREA_AT_COORDS` `0x59419E5A4F5129FB` and `VI_GET_LAW_AREA_OF_PED` `0xDF23DD34C99FFEF8` (named & documented, `verified-descriptive`). Those law areas say **which faction answers**, not whether a shop is legit.

### Recommended detection

1. Each script tick, read the player with `PLAYER_PED_ID` and `GET_ENTITY_COORDS`.
2. Ask `VI_GET_ROBBERY_LOCATION_OF_PED(player, TRUE)` and, if that is 0, `VI_GET_ROBBERY_LOCATION_NEAR_COORDS(coords, radius, ...)`.
3. If a location hash comes back, read `VI_GET_ROBBERY_LOCATION_DATA` for position and state, and `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE`.
4. Treat "robbery in progress" as: location state indicates an active hold-up (scripts compare with 2) **or** the alarm is on **or** the player is on that location's robber list. Exact state numbers are **guessed** until an in-game console session.
5. For crimes that are not a scripted robbery location (shooting a clerk in the street, blowing a door), watch `GET_PLAYER_WANTED_LEVEL` / `wanted_changed`, then take the incident coords from `VI_GET_WANTED_INCIDENT_BY_PLAYER` + `VI_GET_WANTED_INCIDENT_COORDS`. If those fail, use the player's position. That fallback is **guessed**.
6. Ignore incidents while a story mission is running (`mission_started` / `getFlowState` ticking FALSE, noted in the kit commit message and fake-game `mission on`). Touching wanted level during a mission is **guessed** to be unsafe.

The notebook does **not** yet record a robbery or a wanted incident from a shop. `notebook/missions.md` only says knowing if the player is wanted, and clearing the wanted level, was tested in the game.

## (b) Classifying legit vs criminal-owned

Bryan approved a fallback: if the engine cannot reliably say who owns a location, a **hard-coded / curated list of activity types that count as criminal** is acceptable. Examples: gang hideout raids, drug or stash locations, and criminal-business encounters.

Bragi's design (`docs/design-phase1.md`, drafted in parallel on `bragi/design-phase1`, not on this branch) already puts classification in a **per-location data file** of id, class and reason. Unknown means vanilla. The recommendation below is shaped so that file is the source of truth, and a curated activity-type list is one field on each entry.

### Side-by-side evaluation

| Approach | Reliability | Maintenance cost | False positives | False negatives | Mod compatibility |
|---|---|---|---|---|---|
| **Zones** (`GET_NAME_OF_ZONE` and similar) | Not usable as a classifier. Those natives are **absent** from this build's NativeDB. Law areas name the responding faction, not the owner. | Low if they existed; they do not. | A whole district would be too coarse (Bragi: classify per location, never per block). | Hideouts inside a "normal" district would be missed. | Other mods that change population or law areas would not help us classify. |
| **Interiors** | Good **identity** key, not ownership. An interior id or name hash can say *which* shop. Nothing in NativeDB says the interior is a gang hideout. | Medium: hashes can change across game builds. | Two businesses can share a building; matching only the interior can tag the wrong till. | Outdoor hideouts and street deals have no interior. | Interior ids are game data; another mod that swaps interiors would desync a hash list. |
| **Ped relationship groups** | Weak. Groups exist, but `notebook/missions.md` lists relationships between groups as **untested**. A clerk and a gang member may or may not share a group. | High: group hashes are undocumented for this purpose and may differ by encounter. | A hostile ped near a legit shop (robbery in progress, random fight) could look "criminal". | A hideout whose guards use a generic combat group would be missed. | Another combat or gang mod can change groups under us. |
| **Script / mission state** | Strong as a **gate** (stand down in a story mission). Weak as a free-roam classifier: mission state does not say a shop is criminal-owned. Script-name hashes can mark a *running activity* if we know the names. | High for script names: they are build-specific and not listed in NativeDB. | A mission script that reuses a hideout interior could look like a free-roam raid. | Many free-roam crimes never start a named script we can see. | Mission mods and story updates change script names. |
| **Robbery-location hash** | Best engine **identity** for shops. About-text: "such as a shop". Whether hideouts are in that list is unknown. | Medium: hashes from a survey. | A robbery location that is a legit store must stay legit. | Hideouts that are not robbery locations are missed. | Other mods that add robbery locations would be unknown → vanilla. |
| **Curated activity-type list** (approved fallback) | High **once the list is right**: we decide that `gang_hideout_raid`, `drug_or_stash`, `criminal_business` count as criminal. The engine only has to tell us *which* activity is happening. | Medium and ongoing: each new hideout or DLC site needs a row. Reviewable in PRs. | Low if unknown → vanilla, and if legit fronts stay tagged legit (Bragi edge case 4). A wrong row is a visible, fixable bug. | Any criminal site not yet in the file. Acceptable: missed immunity is vanilla GTA. | Best compatibility: other mods do not have to expose ownership. Unknown stays vanilla, so we do not fight another mod's wanted-level changes. |

Engine-driven ownership is not available as a single reliable native. The curated activity list is the workable classifier. Engine signals remain the way we *detect* that an activity is happening and *where*.

### Runtime detection for the curated option

The data file says which activity types are criminal. At runtime the mod still has to notice that the player is in one of those activities. Use a combination; no single signal is enough.

**1. Mission / story gate (always first)**

| Signal | Id | Tag | Use |
|---|---|---|---|
| ViceHook `mission_started` / `mission_ended` | SDK event | named & documented (`docs/wiki/cpp-events-and-storage.md`) | Stand down for the mission. |
| `getFlowState` (`ticking` FALSE during a mission) | SDK `main.h` | named & documented (`docs/wiki/cpp-scripts-and-natives.md`) | Same gate. Ask a few times a second, not every frame. |
| Kerosene `KEROSENE_EVENT_MISSION_STARTED` / `_ENDED` | addon API | named & documented (`docs/KEROSENE-ADDONS.md`) | Same gate when Kerosene is loaded. |
| Treating `ticking` FALSE as "do not classify" | | guessed | Safe default; confirm in game. |

**2. Script names / script state (activity trigger, not ownership)**

| Native | Id | Tag | Use |
|---|---|---|---|
| `SCRIPT::DOES_SCRIPT_WITH_NAME_HASH_EXIST` | `0x609D7D7B5CB1768B` | named & documented (`corroborated`) | True if a script with that name hash is loaded. Candidate trigger for a known hideout-raid or stash script, **after** a survey records the hashes. |
| `SCRIPT::DOES_SCRIPT_EXIST` | `0xA30F4C78C1697E9D` | named & documented (`inferred-high`) | Same idea with a different argument shape. |
| `SCRIPT::SCRIPT_THREAD_ITERATOR_RESET` / `_GET_NEXT_THREAD_ID` | `0x232797B2C6C7D147` / `0x817C8283C31C04E9` | named & documented (`corroborated`) | Walk running threads. |
| `SCRIPT::IS_THREAD_ACTIVE` | `0x27059BE8B91651C9` | named & documented (`corroborated`) | Thread still running. |
| `SCRIPT::GET_HASH_OF_THIS_SCRIPT_NAME` | `0xA3D9B69F43D36D80` | named & documented (`corroborated`) | Hash of *our* plugin script, not the game's activity. |
| `VI_GET_SCRIPT_THREAD_HANDLE` | `0x6FBAC3921B05138F` | named & documented (`inferred-descriptive`) | Handle from a thread id. |
| `MISC::GET_HASH_KEY` | `0x36D40BF6D8EA1B16` | named & documented (`inferred-medium`) | Turn a surveyed script name into a hash. |
| Mapping a script hash to `gang_hideout_raid` | | guessed | No NativeDB list of activity script names. Survey only. |

Script names are a useful extra trigger when a raid is script-driven. They are a poor sole detector: free-roam fights may never start a named script we recognise.

**3. Interior IDs**

| Native | Id | Tag | Use |
|---|---|---|---|
| `INTERIOR::GET_INTERIOR_FROM_ENTITY` | `0xA89B909E4BE89767` | named & documented (`corroborated`) | Interior the player is in. |
| `INTERIOR::GET_INTERIOR_AT_COORDS` | `0xA3B96F8F322C9361` | named & documented (`corroborated`) | Interior at a crime point. |
| `INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH` | `0xC3D4FD797BAE1782` | named & documented (`corroborated`) | Name hash to look up in the data file. Output pointers need `alignas(16)`. |
| `INTERIOR::IS_VALID_INTERIOR` | `0xA6086093FE83E4CE` | named & documented (`corroborated`) | Guard before using an id. |
| `INTERIOR::GET_ROOM_KEY_FROM_ENTITY` | `0x14AD5039F891B91F` | named & documented (`corroborated`) | Finer room key if one interior holds two businesses. |
| Interior hash ⇒ activity type | | guessed | The hash identifies the place; the data file assigns the activity type. |

**4. Zone / area names**

| Native | Id | Tag | Use |
|---|---|---|---|
| `GET_NAME_OF_ZONE` / `GET_ZONE_AT_COORDS` | — | guessed (absent) | Not in this build's table. Do not plan on them. |
| `VI_GET_LAW_AREA_AT_COORDS` | `0x59419E5A4F5129FB` | named & documented (`verified-descriptive`) | Which law faction answers here. Not ownership. |
| `VI_GET_LAW_AREA_OF_PED` | `0xDF23DD34C99FFEF8` | named & documented (`verified-descriptive`) | Same, for a ped. |
| `VI_GET_AREA_NAME` | `0x17FA81CF6B917402` | named & documented (`inferred-descriptive`) | Name hash of a law/area handle. Optional coarse filter only. |
| `PATHFIND::GET_STREET_NAME_AT_COORD` | `0x4B3E1B3FD14BEF8D` | named & documented (`corroborated`) | Debug overlay / survey notes. Not a classifier. |
| Law-area name ⇒ criminal activity | | guessed | Do not use. A law area can cover both a store and a hideout. |

**5. Ped relationship groups of nearby hostile peds**

| Native / SDK | Id | Tag | Use |
|---|---|---|---|
| `PED::GET_PED_RELATIONSHIP_GROUP_HASH` | `0x9D26A0FB82422FB7` | named & documented (`corroborated`) | Group of a nearby ped. |
| `PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH` | `0xE84E1C71BD022F0F` | named & documented (`corroborated`) | Default group. |
| `PED::GET_RELATIONSHIP_BETWEEN_PEDS` | `0xF1508EDE145A52C5` | named & documented (`corroborated`) | Hate / like between two peds. |
| `PED::IS_PED_IN_COMBAT` | `0x9959D871B7A60E03` | named & documented (`corroborated`); seen in notebook (`notebook/functions.md`, tested in the game) | Ped is fighting the player. |
| `worldGetNear(VH_WORLD_PEDS, ...)` | SDK | named & documented (`docs/wiki/cpp-world.md`); seen in notebook (`notebook/functions.md`, probable) | Nearby peds to inspect. |
| Group hash ⇒ gang / stash crew | | guessed | Survey must record which hashes appear at known hideouts. Until then, groups only *suggest* a data-file row; they do not classify at runtime. |

Relationship groups help answer Bragi's "who you hit": if the target's group is listed on the matched location entry as a criminal holder, the crime can be immune. A hostile group alone, with no location match, stays vanilla.

**6. Robbery / encounter identity (best engine key when present)**

| Native | Id | Tag | Use |
|---|---|---|---|
| `VI_GET_ROBBERY_LOCATION_OF_PED` | `0x916768C5DC5526AD` | named & documented (`inferred-descriptive`) | Location the player is in, or nearest robber location. |
| `VI_GET_ROBBERY_LOCATION_NEAR_COORDS` | `0x9CC1940246AC4957` | named & documented (`inferred-descriptive`) | Location near a point. |
| `VI_GET_ROBBERY_LOCATION_DATA` | `0x31A680B23ADA811A` | named & documented (`inferred-descriptive`) | Position, id, state. |
| `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE` | `0xBB37C9E0E033A2A5` | named & documented (`inferred-descriptive`) | Alarm on. |
| Robbery hash ⇒ activity type | | guessed | Data file assigns `legit_shop` vs `criminal_business`. |

**Combination at runtime**

1. If a story mission is running, stand down.
2. Resolve a location key: robbery-location hash, else interior name hash, else coord volume from the data file.
3. Look up that key. The entry's `activity_type` and `classification` decide the class. Category toggles (gang hideouts vs criminal businesses) come from the menu and filter by `activity_type`.
4. Optional confirmations, never sole classifiers: a listed script hash is running; nearby combat peds match the entry's `holder_relationship_groups`.
5. No matching entry → unknown → vanilla.

### Recommended approach and fallback order

**Hybrid.** The per-location data file is the source of truth. Each entry names an `activity_type`. A short curated list of activity types that count as criminal (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`) is the policy. Engine signals only *find* the location and *trigger* "an activity is happening".

Fallback order when classifying a crime:

1. **Mission gate.** Story mission or unreadable flow → vanilla.
2. **Data-file match by robbery-location hash.** If the hash is listed, use that entry's classification and activity type.
3. **Data-file match by interior name hash** (and room key if needed).
4. **Data-file match by coord volume** (centre + radius) for outdoor hideouts and street stash encounters.
5. **Activity trigger confirmation** (optional, never overrides a legit or unknown class): listed script hash running, and/or nearby hostile peds whose relationship group is on that entry.
6. **Unknown.** No row, or activity type not in the criminal list → vanilla.

Do not classify from relationship group, law area, or script name alone. Do not treat a whole zone as criminal.

Default remains: false "criminal" is worse than a missed hideout.

`VI_DOES_SHOP_OFFER_ITEM` `0xD790C2F4B1F419C5` (named & documented, `verified-descriptive`) can confirm a shop counter during a survey. It does not assign an activity type.

### Example data-file schema

Sketch only. No data file is added in this PR. Field names follow Bragi's per-location file (id, class, reason) and add the keys the runtime matcher needs. Phase 2 can layer a payoff override on `classification` without changing the matcher.

```json
{
  "schema": 1,
  "criminal_activity_types": [
    "gang_hideout_raid",
    "drug_or_stash",
    "criminal_business"
  ],
  "locations": [
    {
      "id": "example_hideout",
      "classification": "criminal",
      "activity_type": "gang_hideout_raid",
      "reason": "Game presents this as a gang hideout raid",
      "match": {
        "robbery_location_hash": null,
        "interior_name_hash": "0x00000000",
        "room_key": null,
        "volume": { "x": 0.0, "y": 0.0, "z": 0.0, "radius": 35.0 },
        "zone_or_law_area_hash": null
      },
      "triggers": {
        "script_name_hashes": [],
        "holder_relationship_groups": []
      }
    },
    {
      "id": "example_corner_store",
      "classification": "legit",
      "activity_type": "legit_shop",
      "reason": "Lawful business with a till",
      "match": {
        "robbery_location_hash": "0x00000000",
        "interior_name_hash": "0x00000000",
        "room_key": null,
        "volume": null,
        "zone_or_law_area_hash": null
      },
      "triggers": {
        "script_name_hashes": [],
        "holder_relationship_groups": []
      }
    }
  ]
}
```

Rules for that file:

- `classification` is `legit`, `criminal`, `public`, or omitted (unknown → vanilla).
- `activity_type` is looked up in `criminal_activity_types`. A criminal class with an unlisted type stays vanilla until the type is approved.
- Match keys are optional per entry; the first non-null key that hits wins, in the fallback order above.
- `zone_or_law_area_hash` is recorded for survey notes only, not used as a classifier.
- Empty `triggers` means location match alone is enough.
- Unknown hashes are ignored.

Bragi should own the first filled list after a survey session Bryan allows. Until that list exists, Phase 1 cannot classify.

## (c) Suppressing dispatch and wanted stars only in the criminal case

### Candidate natives

| Native | Id | Tag | Role |
|---|---|---|---|
| `PLAYER::SET_MAX_WANTED_LEVEL` | `0x11DC91E6D75B42D3` | named & documented (`verified-high`) | Cap stars. Setting 0 is the blunt instrument. Must be restored to the previous max (`GET_MAX_WANTED_LEVEL` `0x1D4867B52FB3052E`, `corroborated`). |
| `PLAYER::GET_PLAYER_WANTED_LEVEL` | `0xF6740262543ACD06` | named & documented (`verified-medium`); seen in notebook | Read stars before and after. |
| `PLAYER::CLEAR_PLAYER_WANTED_LEVEL` | `0x6D738559B1B46693` | named & documented (`verified-medium`); seen in notebook (`notebook/functions.md` and `notebook/missions.md`) | Clears stars. Use only for stars this incident created, never as a permanent cheat. |
| `PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL` | `0x88C97E5E37D82C5F` | named & documented (`inferred-medium`); seen in notebook (`notebook/functions.md`, "Police") | Raises wanted level at once. Useful in a later research session, not for Phase 1 suppression. |
| `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` | `0xB6D3463D3684A7C8` | named & documented (`inferred-descriptive`) | This script stops the player getting a wanted level; other scripts' blocks stay. Best candidate for "no stars during this incident". |
| `VI_IS_WANTED_LEVEL_BLOCKED` | `0x607BEC74A4846816` | named & documented (`verified-descriptive`) | True while a ped can't get a wanted level. Confirmed in 3 of 3 checks after `_SET_DISABLE_PLAYER_WANTED_LEVEL` (ViceHook names evidence, `docs/compat/larp-20261225-names.txt`; not in the kit notebook). |
| `PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL` | `0xC6E004E4798B2EC7` | named & documented (`guide`) | Guide name for a wanted-level disable switch. Prefer the `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` pair until this is tested. |
| `PLAYER::SET_POLICE_IGNORE_PLAYER` | `0x3CDC5451252F7504` | named & documented (`inferred-high`) | Police ignore the player. Broader than one incident; restore on exit. |
| `PLAYER::SUPPRESS_CRIME_THIS_FRAME` | `0x2A828C7687AE881B` | named & documented (`corroborated`) | Must be called every frame while suppression is on. Crime-type arguments are not documented in the notebook. |
| `LAW::NUM_CRIMES_SUPPRESSED` | `0x6E0B837F3F717FB3` | named & documented (`corroborated`) | Read-back for the suppress call. |
| `VI_SET_WANTED_INCIDENT_DISPATCH_ENABLED` | `0x37C62CA51CFFFBFF` | named & documented (`inferred-descriptive`) | False: this incident may not send more police. |
| `MISC::ADD_DISPATCH_SPAWN_SPHERE_BLOCKING_AREA` | `0x55DF89ED587EA8DF` | named & documented (`inferred-medium`) | Stops police appearing inside a ball. Must `REMOVE_DISPATCH_SPAWN_BLOCKING_AREA` `0x797223A4B608AE09`. |
| `VI_CLEAR_DISPATCH_SPAWN_BLOCKING_AREAS` | `0x3A33291F0FB70F9A` | named & documented (`inferred-descriptive`) | Clears script blocking areas. Too wide if other scripts use them. |
| `VI_CLEAR_REPORTED_CRIMES` | `0xA69A47FF7FACE4E7` | named & documented (`inferred-descriptive`) | Clears reported crimes for a law faction. Scripts call it after `CLEAR_PLAYER_WANTED_LEVEL`. |
| `VI_CLEAR_ENTITY_HEAT` / `VI_CLEAR_HEAT_FOR_FACTION` | `0x86C2F731EA528E4D` / `0xD2E370F78B14A944` | named & documented (`inferred-descriptive`) | Clears remembered heat. SDK docs: `police.heat_tier` only takes 0, and the game can bring heat and stars back within seconds (`docs/wiki/cpp-engine.md`). |
| `AUDIO::CANCEL_ALL_POLICE_REPORTS` | `0x898F4E904B06F050` | named & documented (`corroborated`) | Stops police radio reports. Cosmetic compared with dispatch. |
| `LAW::_ENABLE_DISPATCH_LAW_2` | `0xB59B3DEC8EFBB72B` | named & documented (`guide`) | Do not use until researched. |
| `LAW::_SET_CUSTOM_LAW_DISPATCH_RESPONSE` | `0x668D3D67FF63065D` | named & documented (`guide`) | Do not use until researched. |
| `PLAYER::SET_EVERYONE_IGNORE_PLAYER` | `0x76DA47ADCB9CF589` | named & documented (`corroborated`) | Too broad: civilians too. |

### Recommended suppression

While a **criminal-classified** incident is active, and only then:

1. Remember the current max wanted level and whether `VI_IS_WANTED_LEVEL_BLOCKED` was already true.
2. Call `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(player, TRUE)` every time we enter the suppressed state (idempotent from the mod's point of view).
3. If stars already rose for this incident, `CLEAR_PLAYER_WANTED_LEVEL` and `VI_CLEAR_REPORTED_CRIMES` for the law faction from `VI_GET_LAW_FACTION_IN_FORCE` `0x9AB9EA8A6F0865EC` (`inferred-descriptive`). Whether clearing after the fact is enough, or whether dispatch already spawned, is an in-game unknown.
4. If an incident id exists, `VI_SET_WANTED_INCIDENT_DISPATCH_ENABLED(id, FALSE)`.
5. Optionally add a dispatch spawn sphere around the location and keep its handle.
6. Call `SUPPRESS_CRIME_THIS_FRAME` each tick only if research shows the block-by-script native is not enough. Argument meaning is **guessed**.

Do **not** use `SET_MAX_WANTED_LEVEL(0)` as the first choice: it is verified, but it is global and would also hide a second, legit crime. Keep it as a last-resort fallback if the script block does nothing in this build.

`SET_POLICE_IGNORE_PLAYER(player, TRUE)` is a fallback if stars stay 0 but cops still arrive. It must be turned off on every exit.

### Restoring normal behaviour

Restore on all of: incident ended (location state back to idle, alarm off, player left the volume), player died (`player_died` / notebook: death relocates the player), player arrested, story mission started, mod toggle off, Kerosene `KEROSENE_EVENT_EFFECTS_OFF`, `unloadHandlerRegister` on Insert reload, and plugin detach.

Restore means: `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(player, FALSE)` if **we** set it; re-enable incident dispatch if we disabled it; remove **our** spawn-block handle; `SET_POLICE_IGNORE_PLAYER(player, FALSE)` if we set it; put `SET_MAX_WANTED_LEVEL` back if we changed it. Do not clear stars that belong to a later legit crime.

### Edge cases

**The player is the robber.** Phase 1 as written is about crimes at a place, including the player robbing it. If the player is on the location's robber list (`VI_GET_ROBBERY_LOCATION_OF_PED` / `VI_HAS_ROBBER_FLAG_SET`) or `VI_DOES_PED_HAVE_ROBBER_COMPONENT` is true, classify the location the same way. If the player then commits a **second** crime outside that location (shooting a cop, hitting a civilian on the street), suppression must end even if the hideout fight continues. Detect that with a new wanted incident whose coords are outside the criminal volume, or with damage to a law ped (`VI_IS_LAW_VEHICLE` is for cars; law peds need a relationship or model check, **guessed**). This split is the hardest edge case.

**Overlapping crimes.** If a legit robbery and a criminal hideout fight overlap, **legit wins**: lift suppression so police respond. Track incidents as a set keyed by location hash / incident id. Suppression stays on only while every active tracked incident is criminal-classified.

**Saves and reloads.** Wanted level and heat are game state. A plugin reload (Insert) does not call `kerosene_addon_shutdown`; cleanup must run from `unloadHandlerRegister`. After a save load, do not assume our previous block is still on: read `VI_IS_WANTED_LEVEL_BLOCKED` and `GET_MAX_WANTED_LEVEL` and re-apply only if a criminal incident is still active. ViceHook `save_started` / `save_done` cover free-roam autosave, not pause-menu saves (`docs/wiki/cpp-events-and-storage.md`). Autosave is about once a minute (`notebook/game.md`). Do not persist "suppression on" into the save.

**Death and arrest.** Notebook: if the player dies they reappear a few seconds later somewhere else (`notebook/game.md`). Clear suppression on death. Arrest natives (`IS_PLAYER_BEING_ARRESTED` `0x9C3A7C8B37E7C516`, `guide-order-conflict`) are not trustworthy; `VI_IS_PLAYER_IN_ANY_ARREST_STATE` `0x379D9C2ABBEBA368` is `inferred-descriptive`.

**Mission start.** Pause and restore vanilla wanted behaviour for the mission.

## What only a real in-game test can confirm

Bryan's explicit OK is required before any of this.

1. Whether `VI_GET_ROBBERY_LOCATION_*` returns hashes for ordinary shops, banks, and any gang hideout or drug front.
2. The meaning of robbery-location state numbers (especially 1, 2 and 7) and of robber-flag bits.
3. Whether a hideout fight creates a wanted incident at all, and whether that incident's coords match the hideout.
4. Whether `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` actually prevents stars and dispatch for a shop robbery in build 1.0.2.1 on Bryan's layer.
5. Whether `SET_MAX_WANTED_LEVEL(0)` and `SET_POLICE_IGNORE_PLAYER` still work on ViceHook 0.37+ / current Kerosene (notebook tests were 0.27–0.29).
6. Whether clearing stars after they appear also despawns cops already sent, or only stops new stars.
7. Whether `SUPPRESS_CRIME_THIS_FRAME` argument values match GTA V habits (they must not be assumed).
8. Interior name hashes, robbery-location hashes, and coord volumes for candidate shops and hideouts, plus the first filled data file.
9. Relationship groups of clerks vs gang members, and any script name hashes that run during a hideout raid, stash job, or criminal-business encounter.
13. Whether `DOES_SCRIPT_WITH_NAME_HASH_EXIST` can see those activity scripts from a plugin.
10. Behaviour when the player is the robber, when two crimes overlap, after death, after arrest, after autosave, after pause-menu save, and after Insert reload.
11. Whether story missions already manipulate wanted level in a way Phase 1 would fight.
12. Heat (`police.heat_tier`) returning after we clear stars (`docs/wiki/cpp-engine.md` already saw stars come back within seconds on ViceHook 0.32.0).

## Feasibility verdict

**Conditionally feasible, not yet proven.**

Detection of shop robberies looks plausible because this build has robbery-location natives, witness/crime records, and wanted-incident natives. Classification of legit vs criminal-owned is **not** provided by zones (those natives are missing), interiors, law areas, or untested relationship groups. **Recommendation:** a hybrid. The per-location data file is the source of truth; a curated list of criminal activity types (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`) is the policy; engine signals only find the location and trigger that an activity is happening. Fallback order: mission gate → robbery-location hash → interior hash → coord volume → optional script/relationship confirmation → unknown = vanilla. Suppression has verified read/clear/max-wanted natives and a script wanted-block that ViceHook has at least partly checked; dispatch-specific natives are named but mostly unverified.

Biggest unknowns: whether criminal hideouts appear in the robbery-location list at all; whether blocking wanted level also stops dispatch; how to keep a concurrent legit crime from being silenced; and which script names or relationship groups, if any, mark a hideout raid at runtime.

Phase 1 should not start gameplay code until a permitted in-game survey fills the data file and confirms the suppression native that actually works on Bryan's install.
