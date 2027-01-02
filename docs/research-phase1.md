# Phase 1 feasibility: police only for crimes against legit establishments

This note uses NativeDB (`nativedb/natives-1794606036.json`, 6,829 natives), ViceHook's added names (`nativedb/native-names.json`), the SDK headers, the SDK docs, and `notebook/`. Nothing here was run in the real game. Passing the fake-game tests does not prove any of these natives.

This revision follows `docs/design-phase1.md` on `main` (PR #4) and Forseti's round-2 notes on PR #2. It adds Q3 (civilian death vs non-lethal harm), the global brawl rule, the front override, `VI_GET_PROPERTY_OWNERS`, and the unverified seed file `data/locations.json`. Gameplay C++ is still out of scope.

Confidence tags used below:

- **named & documented**: the name and id appear in NativeDB and/or the ViceHook SDK (`natives.h` / `native-names.json`). NativeDB confidence is given in parentheses.
- **corroborated**: NativeDB marks the name `corroborated`. The name sits where the game's order says it should. Behaviour is not checked unless the notebook says so.
- **seen in notebook**: the kit notebook recorded a game or fake-game observation. The entry is cited.
- **guessed**: a proposed use that the tables and notebook do not confirm.

NativeDB `verified-*` means ViceHook checked behaviour. `corroborated` / `inferred-*` / `guide` names are not behaviour-checked unless the notebook says so.

## Phase 1 goal

Robbing or attacking a **legit establishment** should leave police response and wanted stars as the game normally does them. Taking on a **criminal-owned location** (gang hideout, drug site, criminal business, or a game-marked front) should produce **no police dispatch and no wanted stars** for crimes against that place or its listed holders. After that incident, normal wanted behaviour must come back.

Separately, **non-lethal unarmed fist fights** with NPCs other than cops give no stars anywhere (design section 1a). Killing a civilian is vanilla, including at a criminal location. Attacking a cop is always vanilla.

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
| Kerosene `KEROSENE_EVENT_WANTED_CHANGED` | addon API 1.3 | named & documented (`docs/KEROSENE-ADDONS.md`) | Same idea from Kerosene: `level` and `was` only. |

There is **no** NativeDB native named `GET_NAME_OF_ZONE` or `GET_ZONE_AT_COORDS` in this build. Street names exist: `PATHFIND::GET_STREET_NAME_AT_COORD` `0x4B3E1B3FD14BEF8D` (named & documented, `corroborated`). Law jurisdiction exists: `VI_GET_LAW_AREA_AT_COORDS` `0x59419E5A4F5129FB` and `VI_GET_LAW_AREA_OF_PED` `0xDF23DD34C99FFEF8` (named & documented, `verified-descriptive`). Those law areas say **which faction answers**, not whether a shop is legit.

### Recommended detection

1. Each script tick, read the player with `PLAYER_PED_ID` and `GET_ENTITY_COORDS`.
2. Ask `VI_GET_ROBBERY_LOCATION_OF_PED(player, TRUE)` and, if that is 0, `VI_GET_ROBBERY_LOCATION_NEAR_COORDS(coords, radius, ...)`.
3. If a location hash comes back, read `VI_GET_ROBBERY_LOCATION_DATA` for position and state, and `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE`.
4. Treat "robbery in progress" as: location state indicates an active hold-up (scripts compare with 2) **or** the alarm is on **or** the player is on that location's robber list. Exact state numbers are **guessed** until an in-game console session. Finding a nearby robbery location is detection only. It is not immunity.
5. For crimes that are not a scripted robbery location (shooting a clerk in the street, blowing a door), watch `GET_PLAYER_WANTED_LEVEL` / `wanted_changed`, then take the incident coords from `VI_GET_WANTED_INCIDENT_BY_PLAYER` + `VI_GET_WANTED_INCIDENT_COORDS`. If the crime **target** cannot be identified, or those incident coords fail, the fallback is **vanilla**. Never grant immunity from the player's position alone. That target-identification path is **guessed** until an in-game session.
6. Stand down while a story mission **or** a scripted random event is running (`mission_started` / `getFlowState` ticking FALSE, noted in the kit commit message and fake-game `mission on`). If that state cannot be read, stand down. Touching wanted level during authored content is **guessed** to be unsafe. Position may help find a nearby incident; it never grants immunity.

The notebook does **not** yet record a robbery or a wanted incident from a shop. `notebook/missions.md` only says knowing if the player is wanted, and clearing the wanted level, was tested in the game.

## (b) Classifying legit vs criminal-owned

Bryan approved a fallback: if the engine cannot reliably say who owns a location, a **hard-coded / curated list of activity types that count as criminal** is acceptable. Examples: gang hideout raids, drug or stash locations, and criminal-business encounters.

Bragi's design (`docs/design-phase1.md` on `main`) puts classification in a **per-location data file** of id, class and reason. Unknown means vanilla. The recommendation below is shaped so that file is the source of truth. The approved activity-type list is compiled into the mod; the data file only classifies locations.

### Side-by-side evaluation

| Approach | Reliability | Maintenance cost | False positives | False negatives | Mod compatibility |
|---|---|---|---|---|---|
| **Zones** (`GET_NAME_OF_ZONE` and similar) | Not usable as a classifier. Those natives are **absent** from this build's NativeDB. Law areas name the responding faction, not the owner. | Low if they existed; they do not. | A whole district would be too coarse (Bragi: classify per location, never per block). | Hideouts inside a "normal" district would be missed. | Other mods that change population or law areas would not help us classify. |
| **Interiors** | Good **identity** key, not ownership. An interior id or name hash can say *which* shop. Nothing in NativeDB says the interior is a gang hideout. | Medium: hashes can change across game builds. | Two businesses can share a building; matching only the interior can tag the wrong till. | Outdoor hideouts and street deals have no interior. | Interior ids are game data; another mod that swaps interiors would desync a hash list. |
| **Ped relationship groups** | Weak. Groups exist, but `notebook/missions.md` lists relationships between groups as **untested**. A clerk and a gang member may or may not share a group. | High: group hashes are undocumented for this purpose and may differ by encounter. | A hostile ped near a legit shop (robbery in progress, random fight) could look "criminal". | A hideout whose guards use a generic combat group would be missed. | Another combat or gang mod can change groups under us. |
| **Script / mission state** | Strong as a **gate** (stand down in a story mission). Weak as a free-roam classifier: mission state does not say a shop is criminal-owned. Script-name hashes can mark a *running activity* if we know the names. | High for script names: they are build-specific and not listed in NativeDB. | A mission script that reuses a hideout interior could look like a free-roam raid. | Many free-roam crimes never start a named script we can see. | Mission mods and story updates change script names. |
| **Robbery-location hash** | Best engine **identity** for shops. About-text: "such as a shop". Whether hideouts are in that list is unknown. | Medium: hashes from a survey. | A robbery location that is a legit store must stay legit. | Hideouts that are not robbery locations are missed. | Other mods that add robbery locations would be unknown → vanilla. |
| **Property owners** (`VI_GET_PROPERTY_OWNERS`) | Weak as a criminal/legit classifier. It returns **character name hashes** of owners of a property id, or 0 if the property is not in the owned-property table. Scripts compare those hashes with `VI_GET_PLAYER_CHARACTER_HASH`. That can mark **player-owned** property. It does not say a shop is a gang hideout. | Medium: property ids and character hashes need a survey. Walking the returned list from a plugin is untested; this build has no named list-walk native. | Treating every owned property as criminal would be wrong. Player garages and safehouses are vanilla (design, Bryan decision 7). | Gang hideouts that are not in the owned-property table are missed. | Other mods that change property ownership would desync a hash list. Unknown stays vanilla. |
| **Curated activity-type list** (approved fallback) | High **once the list is right**: the compiled policy treats `gang_hideout_raid`, `drug_or_stash` and `criminal_business` as criminal. The data file assigns those types to locations. The engine only has to tell us *which* location is involved. | Medium and ongoing: each new hideout or DLC site needs a row. Reviewable in PRs. | Low if unknown → vanilla, and if unflagged legit-looking fronts stay tagged legit. A game-marked front is criminal only under the edge-4 override. A wrong row is a visible, fixable bug. | Any criminal site not yet in the file. Acceptable: missed immunity is vanilla GTA. | Best compatibility: other mods do not have to expose ownership. Unknown stays vanilla, so we do not fight another mod's wanted-level changes. |

Engine-driven ownership is not available as a single reliable native. The curated data file, filtered by the compiled activity-type list, is the workable classifier. Engine signals remain the way we *detect* that an activity is happening and *where*. `VI_GET_PROPERTY_OWNERS` can help mark player-owned property as vanilla; it does not classify gang turf.

### Runtime detection for the curated option

The approved activity-type list (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`) is compiled into the mod. The data file only classifies locations: each row's `class`, `activity_type`, `category` and matcher keys. At runtime the mod still has to notice that the player is acting against one of those locations. Use a combination; no single signal is enough.

**1. Mission / scripted-random-event gate (always first)**

Stand down during a story mission **and** during a scripted random event. If either state cannot be read, stand down.

| Signal | Id | Tag | Use |
|---|---|---|---|
| ViceHook `mission_started` / `mission_ended` | SDK event | named & documented (`docs/wiki/cpp-events-and-storage.md`) | Stand down for the story mission. |
| `getFlowState` (`ticking` FALSE during a mission) | SDK `main.h` | named & documented (`docs/wiki/cpp-scripts-and-natives.md`) | Same gate. Ask a few times a second, not every frame. |
| Kerosene `KEROSENE_EVENT_MISSION_STARTED` / `_ENDED` | addon API | named & documented (`docs/KEROSENE-ADDONS.md`) | Same gate when Kerosene is loaded. |
| `VI_IS_CUTSCENE_ACTIVE` | `0x5729033625EDA6F2` | named & documented (`inferred-descriptive`) | Extra authored-content gate if a cutscene is running. |
| Scripted random event running | — | guessed | No NativeDB native in this build is named as "a random event is active". Survey script-name hashes; if unknown, stand down. |
| Treating unread mission/event state as "do not classify" | | guessed | Safe default; confirm in game. |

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
| Robbery hash ⇒ activity type | | guessed | Data file assigns `legit` vs `criminal`. |

**7. Property identity and owners**

See the dedicated `VI_GET_PROPERTY_OWNERS` section below. Property ids can identify a place. Owner character hashes can mark player-owned property. Neither signal classifies a gang hideout as criminal.

**Combination at runtime**

Who you hit decides, not where you stand (Bragi's Phase 1 rule). **Position may narrow immunity but never grants it.** Location match is necessary and not sufficient.

1. If a story mission or scripted random event is running, or that state cannot be read, stand down.
2. Identify the crime **target** (the ped, vehicle, or business that was hit), for example the victim ped's relationship group or faction, or the entity and its owner. If the target cannot be identified, stay vanilla.
3. Resolve a location key for that target: `match.robbery_location_hash`, else `match.interior_name_hash` (and `match.room_key` if needed), else `bounds`. Player position alone is not a location key for immunity. Position may only narrow a match already tied to an identified target (inside `bounds`, or within spillover).
4. Look up that key. Immunity requires **both** `class` = `criminal` **and** `activity_type` on the compiled approved list (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`). If the two disagree, or either is missing, vanilla. Category toggles filter by `category`. A legit-looking front is criminal only when the edge-4 override also holds (`illegal_operation: true` and a `reason` that says the game lists it as an Illegal Operation). The override covers only that entry's own bounds, interior and room.
5. Require holder verification: the target must be the criminal place itself, a ped whose relationship group is listed in `faction`, or a vehicle listed in `vehicles`. Empty holder lists do **not** grant immunity from a location match alone.
6. Only vehicles the data lists as owned are immune. An unlisted vehicle is vanilla wherever it is parked and whoever drives it.
7. Cops stay vanilla everywhere, including inside a criminal location. Killing a civilian is vanilla everywhere. Non-lethal harm to a civilian at an enabled criminal location is immune (design edge 2). A listed script hash may confirm an activity; it never overrides a legit, public, or unknown target.
8. No matching entry, or unidentified target → unknown → vanilla.

### Recommended approach and fallback order

**Hybrid.** The per-location data file is the source of truth. Each entry names `class`, `category`, `activity_type`, `faction`, `bounds` and `vehicles`. The approved criminal activity types (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`) are compiled into the mod. A place is immune only if `class` is `criminal` **and** `activity_type` is on that list. Engine signals only *find* the location and *trigger* "an activity is happening". Position may narrow immunity but never grants it.

Fallback order when classifying a crime:

1. **Mission / random-event gate.** Story mission, scripted random event, or unreadable state → vanilla.
2. **Identify the target.** If the target cannot be identified, → vanilla. Never use the player's position as a substitute target.
3. **Data-file match by `match.robbery_location_hash`** of that target.
4. **Data-file match by `match.interior_name_hash`** (and `match.room_key` if needed). A front override covers only that entry's own interior and room. A shared interior, mall, or neighbouring storefront is never covered.
5. **Data-file match by `bounds`** for outdoor hideouts and street stash encounters. Bounds narrow a match; they do not grant immunity by themselves. A front override covers only that entry's own bounds.
6. **Property match (optional survey key).** If a surveyed `property` id is stored on the row, `VI_GET_PROPERTIES_PLAYER_IS_IN` / `VI_GET_PROPERTY_OWNERS` may confirm which property the player is in, or that the player owns it. Player-owned property is vanilla. A property owner list never classifies a place as criminal.
7. **Holder / owner verification (required).** The target must be the criminal place, a ped whose relationship group is in `faction`, or a vehicle listed in `vehicles`. Empty holder lists are not enough. A listed script hash may confirm the activity; it does not classify alone.
8. **Class and activity policy.** Immune only if `class` is `criminal` **and** `activity_type` is on the approved list. Disagreement or a missing field → vanilla. For a legit-looking front, also require `illegal_operation: true` and a `reason` that records the game's Illegal Operation mark.
9. **Unknown.** No row, unidentified target, cop, legit business, unlisted vehicle, player-owned property, or activity type not on the approved list → vanilla. Non-lethal civilian harm at an enabled criminal location follows edge 2; a civilian kill is vanilla.

Do not classify from relationship group, law area, script name, property-owner list, or player position alone. Do not treat a whole zone as criminal. Attacking a cop stays vanilla inside a criminal location as well as outside it. Killing a civilian stays vanilla everywhere.

Default remains: false "criminal" is worse than a missed hideout.

`VI_DOES_SHOP_OFFER_ITEM` `0xD790C2F4B1F419C5` (named & documented, `verified-descriptive`) can confirm a shop counter during a survey. It does not assign an activity type.

### `VI_GET_PROPERTY_OWNERS`

Looked up in NativeDB, `native-names.json`, and `natives.h`. The notebook and SDK docs do not mention it. Nothing was run in the game.

| Native | Id | Signature | Tag | Documented behaviour |
|---|---|---|---|---|
| `PATHFIND::VI_GET_PROPERTY_OWNERS` | `0x53C4A60D683DA651` | `Any VI_GET_PROPERTY_OWNERS(int p0)` | named & documented (`inferred-descriptive`) | `(property) -> list`. Name hashes of the characters that own a property. Code: finds the property in the table of owned properties and copies the character list; **gives 0 when the property is not in the table**. Scripts walk the list and compare each entry with `VI_GET_PLAYER_CHARACTER_HASH`. |
| `PATHFIND::VI_GET_PROPERTIES_OWNED_BY_CHARACTER` | `0xB2D3D1F420EDAE03` | `Any VI_GET_PROPERTIES_OWNED_BY_CHARACTER(int p0)` | named & documented (`inferred-descriptive`) | Inverse: properties a character owns. Scripts pass the player's character. |
| `PATHFIND::VI_GET_PLAYER_CHARACTER_HASH` | `0x6BB683FC651CCE47` | `int VI_GET_PLAYER_CHARACTER_HASH(int p0)` | named & documented (`verified-descriptive`) | Player character hash, for the owner-list comparison. |
| `_UNNAMED::VI_GET_ALL_PROPERTIES` | `0x0AA0D35B0AD89469` | `Any VI_GET_ALL_PROPERTIES()` | named & documented (`inferred-descriptive`) | Every property id. Scripts then ask `VI_GET_PROPERTY_OWNERS` about each. |
| `PATHFIND::VI_GET_PROPERTIES_PLAYER_IS_IN` | `0x7D0EAC92549AC8DD` | `Any VI_GET_PROPERTIES_PLAYER_IS_IN()` | named & documented (`inferred-descriptive`) | Property areas the player is in now. Each entry has the property hash and the kind of area, such as `INTERIOR`. |
| `_UNNAMED::VI_GET_PROPERTY_META_DATA` | `0x0BBFCA70F8D303A0` | `BOOL VI_GET_PROPERTY_META_DATA(int p0, Any p1)` | named & documented (`inferred-descriptive`) | Estate type bits: 1 safehouse, 2 stash house, 4 vehicle parking, 8 boat parking, 16 aircraft parking. |
| `PATHFIND::VI_GET_ENTITY_FROM_PROPERTY` | `0x38C1AF6813EE286F` | `Entity VI_GET_ENTITY_FROM_PROPERTY(int p0)` | named & documented (`inferred-descriptive`) | Entity that belongs to a property, or 0. |

**Can it identify owners as an engine signal?** Partially. It can name the **characters** that own a property that is already in the owned-property table. Scripts use that to ask "does the player own this?". It does **not** return a gang, a business name, or a legit/criminal flag. A property missing from the table returns 0, so many shops and hideouts may not be properties at all. Walking the `Any` list from a plugin is **guessed**: this build has no named `GET_LIST_SIZE` / list-item native, and the notebook never called these functions.

**Fallback order.** Keep the curated file as the classifier. After a survey, a stored property id may help identity (which place) and may mark player-owned garages and safehouses as vanilla. Do not treat a non-player owner hash as proof of a criminal business. Stash-house estate type bit 2 is a survey hint only until tested.

### Front override (design edge 4)

By default, a business that looks legit is legit. A curated row overrides that only when **all three** hold:

1. `class` is `criminal`
2. `activity_type` is on the compiled approved list
3. `illegal_operation` is `true`, and `reason` notes that the game itself lists the place as an **Illegal Operation**

The override covers **only that entry's own bounds, interior and room**. A shared interior, mall, or neighbouring storefront is never covered. Player property and loose caches stay vanilla even if they sit inside a flagged front. Bryan marked Exotic Animals Front, Cigar Import Front, Gas Station Meth Front and Backroom Weed Front this way. Killing a civilian and attacking cops still follow edges 2 and 10. A test row missing any one of the three conditions stays vanilla.

`illegal_operation` is optional and defaults to `false`. A missing or malformed value counts as `false`. `true` without a `reason` that notes the game's Illegal Operation mark is rejected at load and stays vanilla.

Fences that operate through public-facing shops (Tropik Haze, Leonida Auto World, Pay 'n' Spray) stay legit unless a later row meets the same three conditions. Back-alley fences are ordinary `criminal_business` rows, not front overrides.

### Seed data file

`data/locations.json` is the first-pass seed from Bryan's classification draft. Every row has `verification: "unverified"`. Criminal-row bounds centres are pre-filled from online game-file coordinates of build 1.0.2.1 and stay unverified. Live `match` hashes stay null until an in-game confirmation. Unconfirmed interior and robbery hashes sit in `candidate_keys`, which the matcher ignores. Each row keeps the draft's source links plus the game-file URLs. `python3 tools/validate_locations.py` checks that the JSON parses, that every row is unverified and has the required fields, that criminal rows use an approved type and matching category, that only the four named fronts set `illegal_operation`, that Bryan's decided rows keep their classes, and that the same example name is not listed under two different classes.

### Example data-file schema

Canonical field names follow Bragi's design (`schema_version`, `class`, `faction`, `bounds`, `category`, `vehicles`, `activity_type`, `illegal_operation`, `reason`). Matcher keys `robbery_location_hash`, `interior_name_hash` and `room_key` stay. The approved activity-type list is compiled into the mod, not stored in this file. Phase 2 can layer a payoff override on the target's effective class without changing the matcher.

```json
{
  "schema_version": 1,
  "locations": [
    {
      "id": "example_hideout",
      "class": "criminal",
      "category": "hideout",
      "activity_type": "gang_hideout_raid",
      "reason": "Game presents this as a gang hideout raid",
      "illegal_operation": false,
      "faction": [],
      "bounds": {
        "core": { "x": 0.0, "y": 0.0, "z": 0.0, "radius": 25.0 },
        "grounds": { "x": 0.0, "y": 0.0, "z": 0.0, "radius": 35.0 }
      },
      "vehicles": [],
      "match": {
        "robbery_location_hash": null,
        "interior_name_hash": null,
        "room_key": null
      },
      "verification": "unverified"
    },
    {
      "id": "example_front",
      "class": "criminal",
      "category": "criminal_business",
      "activity_type": "criminal_business",
      "reason": "Game lists this place as an Illegal Operation",
      "illegal_operation": true,
      "faction": [],
      "bounds": null,
      "vehicles": [],
      "match": {
        "robbery_location_hash": null,
        "interior_name_hash": null,
        "room_key": null
      },
      "verification": "unverified"
    },
    {
      "id": "example_corner_store",
      "class": "legit",
      "category": "legit_shop",
      "activity_type": "legit_shop",
      "reason": "Lawful business with a till",
      "illegal_operation": false,
      "faction": [],
      "bounds": null,
      "vehicles": [],
      "match": {
        "robbery_location_hash": null,
        "interior_name_hash": null,
        "room_key": null
      },
      "verification": "unverified"
    }
  ]
}
```

Rules for that file:

- `class` is `legit`, `criminal`, `public`, or omitted (unknown → vanilla).
- A place is immune only if `class` is `criminal` **and** `activity_type` is on the compiled approved list (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`). If they disagree, or either is missing, vanilla.
- `category` is `hideout` for `gang_hideout_raid` (Gang hideouts toggle) and `criminal_business` for both `drug_or_stash` and `criminal_business` (Criminal businesses toggle). A mismatch with `activity_type` is vanilla.
- A legit-looking front is criminal only with `class: criminal`, an approved `activity_type`, and `illegal_operation: true` with a `reason` that records the game's Illegal Operation mark. The override covers only that entry's own bounds, interior and room. Missing or malformed `illegal_operation` counts as `false`.
- `faction` lists holder relationship groups. `vehicles` lists vehicles owned by the location or its holders. An unlisted vehicle is vanilla wherever it is parked.
- Match keys are optional per entry; the first non-null key that hits wins, in the fallback order above. `bounds` may narrow a match and never grants immunity alone.
- Empty `faction` / `vehicles` does **not** grant immunity from a location match alone. A criminal entry still needs an identified target that is the place or a listed holder or owned vehicle.
- Unknown hashes are ignored.
- Seed rows stay `verification: "unverified"` until a permitted in-game check. Pre-filled bounds only narrow a match tied to an identified target. `candidate_keys` never grant immunity.

## (c) Suppressing dispatch and wanted stars only in the criminal case

### Candidate natives

| Native | Id | Tag | Role |
|---|---|---|---|
| `PLAYER::SET_MAX_WANTED_LEVEL` | `0x11DC91E6D75B42D3` | named & documented (`verified-high`) | Cap stars. Setting 0 also clears held stars and is a global cap. Not an acceptable Phase 1 fallback. |
| `PLAYER::GET_PLAYER_WANTED_LEVEL` | `0xF6740262543ACD06` | named & documented (`verified-medium`); seen in notebook | Read stars before and after. |
| `PLAYER::CLEAR_PLAYER_WANTED_LEVEL` | `0x6D738559B1B46693` | named & documented (`verified-medium`); seen in notebook (`notebook/functions.md` and `notebook/missions.md`) | Resets wanted level to 0. Call only when `stars_before == 0` **and** the rise is positively attributed to a criminal-classified crime. Never when `stars_before > 0`. |
| `PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL` | `0x88C97E5E37D82C5F` | named & documented (`inferred-medium`); seen in notebook (`notebook/functions.md`, "Police") | Raises wanted level at once. Useful in a later research session, not for Phase 1 suppression. |
| `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` | `0xB6D3463D3684A7C8` | named & documented (`inferred-descriptive`) | This script stops the player getting a wanted level; other scripts' blocks stay. Best candidate for "no new stars during this incident". ViceHook's notes say any script in that list "stops new law records for the ped". |
| `VI_IS_WANTED_LEVEL_BLOCKED` | `0x607BEC74A4846816` | named & documented (`verified-descriptive`) | True while a ped can't get a wanted level. Confirmed in 3 of 3 checks after `_SET_DISABLE_PLAYER_WANTED_LEVEL` (ViceHook names evidence, `docs/compat/larp-20261225-names.txt`; not in the kit notebook). |
| `PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL` | `0xC6E004E4798B2EC7` | named & documented (`guide`) | Guide name for a wanted-level disable switch. Prefer the `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` pair until this is tested. |
| `PLAYER::SET_POLICE_IGNORE_PLAYER` | `0x3CDC5451252F7504` | named & documented (`inferred-high`) | Police ignore the player. Global. Phase 1 must not use it, including as "restore on exit". |
| `PLAYER::SUPPRESS_CRIME_THIS_FRAME` | `0x2A828C7687AE881B` | named & documented (`corroborated`) | Must be called every frame while suppression is on. Crime-type arguments are not documented in the notebook. |
| `LAW::NUM_CRIMES_SUPPRESSED` | `0x6E0B837F3F717FB3` | named & documented (`corroborated`) | Read-back for the suppress call. |
| `VI_SET_WANTED_INCIDENT_DISPATCH_ENABLED` | `0x37C62CA51CFFFBFF` | named & documented (`inferred-descriptive`) | False: this incident may not send more police. |
| `MISC::ADD_DISPATCH_SPAWN_SPHERE_BLOCKING_AREA` | `0x55DF89ED587EA8DF` | named & documented (`inferred-medium`) | Stops police appearing inside a ball. |
| `MISC::REMOVE_DISPATCH_SPAWN_BLOCKING_AREA` | `0x797223A4B608AE09` | named & documented (`corroborated`) | Frees a spawn-block handle from the add call. |
| `VI_CLEAR_DISPATCH_SPAWN_BLOCKING_AREAS` | `0x3A33291F0FB70F9A` | named & documented (`inferred-descriptive`) | Clears script blocking areas. Too wide if other scripts use them. |
| `VI_CLEAR_REPORTED_CRIMES` | `0xA69A47FF7FACE4E7` | named & documented (`inferred-descriptive`) | Clears reported crimes for a law faction. Scripts call it after `CLEAR_PLAYER_WANTED_LEVEL`. |
| `VI_CLEAR_ENTITY_HEAT` / `VI_CLEAR_HEAT_FOR_FACTION` | `0x86C2F731EA528E4D` / `0xD2E370F78B14A944` | named & documented (`inferred-descriptive`) | Clears remembered heat. SDK docs: `police.heat_tier` only takes 0, and the game can bring heat and stars back within seconds (`docs/wiki/cpp-engine.md`). |
| `AUDIO::CANCEL_ALL_POLICE_REPORTS` | `0x898F4E904B06F050` | named & documented (`corroborated`) | Stops police radio reports. Cosmetic compared with dispatch. |
| `LAW::_ENABLE_DISPATCH_LAW_2` | `0xB59B3DEC8EFBB72B` | named & documented (`guide`) | Do not use until researched. |
| `LAW::_SET_CUSTOM_LAW_DISPATCH_RESPONSE` | `0x668D3D67FF63065D` | named & documented (`guide`) | Do not use until researched. |
| `PLAYER::SET_EVERYONE_IGNORE_PLAYER` | `0x76DA47ADCB9CF589` | named & documented (`corroborated`) | Too broad: civilians too. |

### Recommended suppression

Phase 1 never adds stars, never clears stars the player already holds, and never touches a mission's wanted level (design edges 5, 6 and 9).

**Intended behaviour when stars are already held (design edge 5).** Held stars are kept. No new stars are added for crimes against the criminal location. A chase under way continues. The hideout is not a refuge and not a free escape.

**Fallback.** A full stand-down when `stars_before > 0` is used only if the engine cannot reliably attribute a star increase to the immune crime while the player is already wanted. Stand-down leaves the held stars unchanged.

While a **criminal-classified** incident is active and the target is identified as that place or its holders:

1. Remember `stars_before` (`GET_PLAYER_WANTED_LEVEL`) and whether `VI_IS_WANTED_LEVEL_BLOCKED` was already true.
2. If `stars_before == 0`, call `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(player, TRUE)`. ViceHook's name notes say any script in that list "stops new law records for the ped" (`nativedb/native-names.json`). That is why a later civilian, cop, or legit-business crime cannot be detected by waiting for a *new* wanted incident.
3. If `stars_before > 0`, do **not** clear. Keep the held stars. Attribute any later increase with the path below. If attribution works, suppress only the increase that belongs to the immune crime, without lowering the held level. If attribution fails, stand down to vanilla for that encounter and leave the held stars alone.
4. If an incident id exists for the criminal crime only, `VI_SET_WANTED_INCIDENT_DISPATCH_ENABLED(id, FALSE)`.
5. Optionally add a dispatch spawn sphere around the criminal location and keep its handle. Remove it on every exit.
6. Call `SUPPRESS_CRIME_THIS_FRAME` each tick only if research shows the block-by-script native is not enough **and** the current target is still criminal-classified. Argument meaning is **guessed**.

### Attributing a star increase

`KEROSENE_EVENT_WANTED_CHANGED` and ViceHook `wanted_changed` give only `level` and `was`. They do not name the crime. Attribution, if it works, has to combine:

1. **Timing.** The increase arrives in the same short window as a tracked hostile act against an identified criminal target or holder.
2. **Law record / crime type.** `VI_GET_PED_WITNESSED_CRIME` copies the first active crime a witness knows: position at byte 16, crime name hash at byte 32, crime type at byte 132. `LAW::_GET_CRIME_DISPATCH_TYPE_FOR_PLAYER` is a `guide` name only. Crime-type numbers are unknown until a survey records them.
3. **Incident coords.** `VI_GET_WANTED_INCIDENT_BY_PLAYER` + `VI_GET_WANTED_INCIDENT_COORDS` (and `VI_GET_WANTED_INCIDENT_INFO`) place the incident. Coords may narrow a match already tied to an identified target. They never grant immunity.
4. **Target.** Damage and combat natives name who was hit. Concurrent vanilla crimes are detected by the target (civilian kill, cop, legit business, theft), not by waiting for a new wanted incident while a script block is on.

If any of those disagree, or the crime type cannot be read, attribution fails. Design assumption 5: never reset to a remembered star level. If the player is already wanted and the increase cannot be attributed, stand down and leave held stars unchanged.

`CLEAR_PLAYER_WANTED_LEVEL` may be called only when **both** are true: `stars_before == 0`, **and** the increase is positively attributed to a criminal-classified crime against an identified criminal target or holder. If `stars_before > 0`, never clear. If attribution is unknown, stand down rather than erase stars. `VI_CLEAR_REPORTED_CRIMES` is not a Phase 1 tool until a session shows it can drop only the criminal report.

Do **not** use `SET_MAX_WANTED_LEVEL(0)` at all in Phase 1. It is global, clears held stars, and would hide a concurrent legit, civilian, or cop crime. If `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` does nothing in this build, Phase 1 stands down to vanilla.

`SET_POLICE_IGNORE_PLAYER(player, TRUE)` is also global. Do not use it as a fallback, and do not list it as something to restore on exit: Phase 1 never sets it. If stars stay 0 but cops still arrive for the criminal target only, accept that and note it.

Detect a concurrent vanilla crime by the **target** (civilian kill, cop, legit business), using damage and combat natives, not by waiting for a new wanted incident while the script block is on. If a vanilla target is hit, lift suppression at once so that crime can raise stars.

### Restoring normal behaviour

Restore on all of: incident ended (location state back to idle, alarm off, player left the volume), player died (`player_died` / notebook: death relocates the player), player arrested, story mission or scripted random event started, mod toggle off, Kerosene `KEROSENE_EVENT_EFFECTS_OFF`, `unloadHandlerRegister` on Insert reload, and plugin detach.

**Required for Phase 1** (not implemented in this scaffold): register `unloadHandlerRegister` and handle `KEROSENE_EVENT_EFFECTS_OFF`, and restore all vanilla police/wanted state from one shared idempotent cleanup also called from `kerosene_addon_shutdown`. No handler code is added in this PR.

Restore means: `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(player, FALSE)` if **we** set it; re-enable incident dispatch if we disabled it; remove **our** spawn-block handle. Do not clear stars. Do not change `SET_MAX_WANTED_LEVEL`. Do not call `SET_POLICE_IGNORE_PLAYER`.

### Edge cases

**The player is the robber.** Phase 1 judges the **target**, including the player robbing a place. If the player is on the location's robber list (`VI_GET_ROBBERY_LOCATION_OF_PED` / `VI_HAS_ROBBER_FLAG_SET`) or `VI_DOES_PED_HAVE_ROBBER_COMPONENT` is true, that only helps identify the encounter; it does not grant immunity by itself. Attacking a cop is vanilla **inside** the criminal location as well as outside it. Killing a civilian is vanilla everywhere. Non-lethal harm to a civilian at an enabled criminal location is immune (edge 2). Detect those hits by the damaged or combat target (`HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY`, `IS_PED_IN_COMBAT`), not by a new wanted incident: `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` may stop new law records from forming. Law peds need a faction, relationship or model check (**guessed**); `VI_IS_LAW_VEHICLE` is for cars. This split is the hardest edge case.

**Overlapping crimes.** If a legit robbery, a civilian kill, or an attack on police overlaps a criminal hideout fight, **vanilla wins** for that overlapping crime: lift suppression so police respond. Track incidents as a set keyed by identified target. Suppression stays on only while every active tracked target is still allowed under the current rule (criminal-classified holders, or non-lethal civilian harm at that location, or a surviving unarmed brawl victim who is not a cop).

**Saves and reloads.** Wanted level and heat are game state. A plugin reload (Insert) does not call `kerosene_addon_shutdown`; cleanup must run from `unloadHandlerRegister`. After a save load, do not assume our previous block is still on: read `VI_IS_WANTED_LEVEL_BLOCKED` and `GET_PLAYER_WANTED_LEVEL` and re-apply only if a criminal-classified target is still identified. ViceHook `save_started` / `save_done` cover free-roam autosave, not pause-menu saves (`docs/wiki/cpp-events-and-storage.md`). Autosave is about once a minute (`notebook/game.md`). Do not persist "suppression on" into the save.

**Death and arrest.** Notebook: if the player dies they reappear a few seconds later somewhere else (`notebook/game.md`). Clear suppression on death. Arrest natives (`IS_PLAYER_BEING_ARRESTED` `0x9C3A7C8B37E7C516`, `guide-order-conflict`) are not trustworthy; `VI_IS_PLAYER_IN_ANY_ARREST_STATE` `0x379D9C2ABBEBA368` is `inferred-descriptive`.

**Mission or scripted random event.** Pause and restore vanilla wanted behaviour for the mission or random event. If that state cannot be read, stand down.

**Vehicle ownership.** Only vehicles the data lists in `vehicles` are immune. An unlisted vehicle is vanilla wherever it is parked and whoever drives it, including a civilian car inside a hideout. `VI_IS_LAW_VEHICLE` `0x1A222320871FDED3` (named & documented, `verified-descriptive`) can mark a law vehicle; it does not prove gang ownership.

## (d) Q3: civilian death vs non-lethal harm at a criminal location

Design edges 2 and 11, and Bryan's decision 3: **killing a civilian at a criminal location is vanilla**. Non-lethal harm to a civilian at an enabled criminal location keeps immunity. If a wounded civilian later dies from that harm, the death is vanilla. If the mod cannot tell whether the civilian died, vanilla. Attacking cops always gets a response.

### How to tell a death from a wound

Track each civilian the player damages at the criminal location until the encounter ends. A death is vanilla. A confirmed wound with the victim still alive keeps immunity. An unconfirmed or unattributed death is vanilla.

| Native / event | Id | Tag | Use |
|---|---|---|---|
| `ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY` | `0xEEBC537984918413` | corroborated; seen in notebook (probable) | Attribute the hit to the player. Clear with `CLEAR_ENTITY_LAST_DAMAGE_ENTITY` `0xB23102F044E65382` (corroborated). |
| `ENTITY::VI_HAS_ENTITY_BEEN_DAMAGED_BY_ANY_ENTITY` | `0x5D24D958058FF276` | named & documented (`verified-descriptive`) | Someone damaged this entity. Does not name the attacker. |
| `PED::IS_PED_DEAD_OR_DYING` | `0x7736AFC7CCE82124` | corroborated | Death or dying. Second argument meaning is undocumented here. |
| `PED::IS_PED_FATALLY_INJURED` | `0xA912A57F27C6BAF8` | corroborated | Fatal injury. |
| `ENTITY::IS_ENTITY_DEAD` | `0x18AFB44582A4E077` | corroborated | Entity is dead. |
| `PED::GET_PED_SOURCE_OF_DEATH` | `0x147B8D736C3749B2` | corroborated | Entity that caused the death. Attribute to the player when it matches. |
| `PED::GET_PED_CAUSE_OF_DEATH` | `0x4D2D23A6E9001BD5` | corroborated | Weapon or cause hash of the death. |
| `ENTITY::DOES_ENTITY_EXIST` | `0xD1F0E9882BD42914` | corroborated; seen in notebook | Victim still present. A tracked victim that disappears, or whose state cannot be read, at any point before the encounter ends is an unconfirmed death → vanilla, including after suppression was already released. |
| `ENTITY::GET_ENTITY_HEALTH` | `0x158C3F087DC97878` | named & documented (`verified-high`); seen in notebook | Health can drop by itself (`notebook/faults.md`). Do not use a health drop alone as proof of a hit. |
| `VI_GET_PED_WITNESSED_CRIME` | `0xC10B2518DEDEC47C` | named & documented (`inferred-descriptive`) | Crime type and name hash, if a witness recorded the kill. Type numbers unknown. |
| `KEROSENE_EVENT_WANTED_CHANGED` / `wanted_changed` | API 1.3 / SDK | named & documented | Stars changed. Does not say death vs wound. |
| Kerosene / ViceHook ped-death event for NPCs | — | guessed (absent) | Named death events exist for the **player** (`player_died`, `KEROSENE_EVENT_PLAYER_DIED`). No kit event reports an NPC death. Poll the death natives. |

**Timing.** Death can lag the hit: bleed-out, traffic, drowning. Keep tracking a wounded civilian after the fight, on the same window as the brawl rule (until the encounter ends). A death in that window is vanilla even if the immediate cause is a car or a fall. If a tracked victim disappears, or its state cannot be read, at any point before the encounter ends, vanilla, including after suppression was already released.

**Crime / law-record types.** If a survey shows a distinct crime type for murder vs assault, that can confirm a kill. Until those numbers are known, death natives plus attribution to the player are the planned path. If the law record cannot be read, do not guess.

**Associates vs civilians.** Design edge 2: associates are peds whose relationship group is listed as a holder of that location. Anyone else is a civilian. Empty `faction` lists mean every non-holder ped is a civilian.

## (e) Global brawl rule (design section 1a)

Non-lethal fights with NPCs never give stars, anywhere. Killing an NPC still gives stars. This rule does not depend on location classification. It only adds immunity. The master switch and the brawl toggle must both be on. Missions and scripted random events still stand the mod down.

### Unarmed fist-fights only

| Native | Id | Tag | Use |
|---|---|---|---|
| `WEAPON::GET_CURRENT_PED_WEAPON` | `0x465FE2ABC5781BB4` | corroborated | Weapon the player holds. Compare with the unarmed hash. |
| Notebook fists key `0x5595784F` | — | seen in notebook (`notebook/functions.md`, "Spawning") | Fists weapon key used with `giveWeapon`. Confirm it is the hash `GET_CURRENT_PED_WEAPON` returns. |
| `WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH` | `0x12D191DEF700EF66` | named & documented (`guide`) | Unchecked unarmed hash. Do not rely on it until tested. |
| `VEHICLE::VI_IS_CURRENT_PED_WEAPON_IN_GROUP` | `0xC981A23D29869D65` | named & documented (`verified-descriptive`) | True when the held weapon is in a group. Scripts pass `GROUP_UNARMED`. The group hash value still needs a survey. Game checks so far used a pistol, not fists. |
| `WEAPON::GET_WEAPONTYPE_GROUP` | `0xAE6600DA1235EB35` | corroborated | Group of a weapon hash. |
| `WEAPON::IS_PED_ARMED` | `0xF5C1568E3496F097` | corroborated | Armed check. Flag meanings for "unarmed" need a test. |
| `WEAPON::IS_WEAPON_MELEE_WEAPON` | `0x2BDFBF256A6C7C23` | corroborated | Knives, bats and other melee weapons. Bryan 2027-01-02: a non-lethal melee hit is a brawl. Prefer `GET_WEAPONTYPE_GROUP`. |
| `PED::IS_PED_IN_MELEE_COMBAT` | `0xE152AEA6B1DF64D3` | corroborated; seen in notebook | Melee fight in progress. Does not say fists vs bat. |
| `PED::GET_MELEE_TARGET_FOR_PED` | `0xED6802C6E75C1611` | corroborated | Current melee target. |
| `PED::IS_PED_PERFORMING_MELEE_ACTION` | `0x0667F0282335E6E2` | corroborated | Melee action in progress. |
| `ENTITY::VI_HAS_ENTITY_BEEN_DAMAGED_BY_DAMAGE_TYPE` | `0x887F389DDD2CD743` | named & documented (`inferred-descriptive`) | Last damage from the other entity was of a given type. Scripts often pass 7, 8, 4 or 17. Which type is unarmed melee is **guessed**. |
| `PED::IS_PED_SHOOTING` | `0x32F80E5ECB9E97D7` | corroborated | Gunfire is vanilla. |
| `ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE` | `0x219A3BDC96A283D9` | corroborated | Vehicle hit is vanilla. |
| `PED::VI_IS_PED_BRAWLING_FLAG_SET` | `0x103436A0113B31BA` | named & documented (`inferred-descriptive`) | Numbered fist-fight flag. Flag meanings unknown. |

A brawl counts when the player is unarmed or holding a melee-group weapon, the victim survives, and no gun, throwable, explosive or vehicle is involved. Classify with `WEAPON::GET_WEAPONTYPE_GROUP` (`0xAE6600DA1235EB35`, corroborated in ViceHook and the hash database; unnamed in gta6-native-db). Group hashes are joaat of `GROUP_UNARMED` `0xa00fc1e4` and `GROUP_MELEE` `0xd49321d4` from the community hash database, not yet surveyed in this game. If the weapon or group cannot be identified, vanilla.

### Tracking, death, theft, cops

- Track each victim from the first punch until the encounter ends. Once the player is more than 50 m from every tracked victim, or is out of combat with all of them, start a 60-second countdown; another punch cancels it. The encounter ends when the countdown expires. Do not start the countdown while the player is still fighting another tracked victim.
- Any death of a tracked victim in that window, or a death the mod cannot confirm or attribute, is **vanilla**. A tracked victim that disappears, or whose state cannot be read, at any point before the encounter ends makes the whole brawl vanilla, including after suppression was already released. Lift brawl suppression so the game can apply death stars.
- Theft or robbery while brawl suppression is still held is **vanilla**, including after the punches stop and before the encounter ends. If brawl stars cannot be separated from theft stars, the whole encounter is vanilla.
- Cops, including off-duty and undercover cops, are excluded. Attacking them always gets a response.
- Crimes against legit businesses still bring police as normal. A brawl inside a legit shop gives no stars for the punches; robbing or damaging the shop is vanilla.

### Guards and law classification

This build has **no** named `GET_PED_TYPE`, `PED_TYPE_COP`, or `IS_PED_A_COP` in NativeDB, and no documented ped-type enum. Guard and law checks have to use the natives that do exist. The unnamed native `0xCC532654BF7AE433` is listed as `_IS_PED_A_COP` only in the research-pack hash database (`openrage:exe-ghidra-consensus`); it is not a ped-type enum.

| Native | Id | Tag | What it can say |
|---|---|---|---|
| `PED::GET_PED_RELATIONSHIP_GROUP_HASH` | `0x9D26A0FB82422FB7` | corroborated | Relationship group. Cop vs civilian hashes unknown; `notebook/missions.md` lists group relationships as untested. |
| `ENTITY::VI_GET_ENTITY_FACTION` | `0x5DC1ECAACB63CB15` | named & documented (`inferred-descriptive`) | Faction name hash, "for example the law". |
| `VI_IS_FACTION_OF_TYPE` | `0x59C5FD2519E6ADD4` | named & documented (`inferred-descriptive`) | Faction type number 0 to 4, mostly 0 or 2. Which number is law is **guessed**. |
| `PED::VI_GET_GUARD_PED_STATE` | `0x8D4CF3094A393F5F` | named & documented (`inferred-descriptive`) | Guard-component state. Scripts compare with 2, 4 and 8. A default may come back for a non-guard; confirm. |
| `PED::VI_GET_GUARD_PED_BEHAVIOUR` | `0xD2089D29DD0ED348` | named & documented (`inferred-descriptive`) | Guard behaviour hash. A default comes back when the ped has no guard data. |
| `LAW::_IS_GUARD_PED_INVESTIGATING` | `0xC0B8505228BC3BD6` | named & documented (`guide`) | Guard investigating. Unchecked name. |
| `LAW::_SET_PED_LAW_BEHAVIOUR` | `0x0E8BD0B87E6522A1` | named & documented (`guide`) | Sets law behaviour. Not a classifier. |
| `PED::GET_PED_CONFIG_FLAG` | `0x376D4AEC811ACEE7` | corroborated | Config flag by number. No documented "is cop" flag number in this kit. |
| `VI_IS_LAW_VEHICLE` | `0x1A222320871FDED3` | named & documented (`verified-descriptive`) | Law **vehicle**, not a ped. A ped in a law car is a hint only. |
| `PED::IS_PED_HUMAN` | `0x566D8862467FF9E2` | corroborated | Human vs animal. Not cop vs civilian. |

**Working rule.** Guards count as NPCs unless the engine classifies them as law. Until a survey records law faction hashes, cop relationship groups, and whether off-duty cops still carry a law faction, an NPC whose role is unknown makes the fight vanilla (design assumption 16). A guard component alone does not make a ped law.

### Telling a brawl from other crimes

Use the same attribution stack as edge 5: damage/death natives for the victim, unarmed weapon checks, `VI_GET_PED_WITNESSED_CRIME` type and name hash, incident coords, and `wanted_changed` timing. An assault/brawl record, if the survey finds one, can confirm the punch. A robbery, theft, murder or cop-assault record makes that crime vanilla. If the crime type cannot be read, vanilla.

### Suppressing only the brawl stars

Same guards as criminal-location suppression: never clear stars the player already had; never mask a legit crime happening at the same time; never reset to a remembered level. If `stars_before > 0` and the increase cannot be attributed to the brawl, stand down and leave held stars. An unidentified case is vanilla. Suppression must not prevent the game from registering a later death.

## What only a real in-game test can confirm

Bryan's explicit OK is required before any of this.

1. Whether `VI_GET_ROBBERY_LOCATION_*` returns hashes for ordinary shops, banks, and any gang hideout or drug front.
2. The meaning of robbery-location state numbers (especially 1, 2 and 7) and of robber-flag bits.
3. Whether a hideout fight creates a wanted incident at all, and whether that incident's coords match the hideout.
4. Whether `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` actually prevents stars and dispatch for a criminal-target crime in build 1.0.2.1 on Bryan's layer.
5. Does a concurrent incident form under `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT`? Specifically: when the player then hits a civilian or attacks a cop, does a new wanted incident still form, or must concurrent vanilla crimes be detected by target rather than by `wanted_changed`?
6. Whether `SET_POLICE_IGNORE_PLAYER` still works on ViceHook 0.37+ / current Kerosene (notebook tests were 0.27–0.29). Phase 1 still must not use it, because it is global.
7. Whether stars that rise during a blocked criminal fight can be left alone without clearing, and whether cops already sent stay or leave.
8. Whether `SUPPRESS_CRIME_THIS_FRAME` argument values match GTA V habits (they must not be assumed).
9. Interior name hashes, robbery-location hashes, property ids, and coord volumes for candidate shops and hideouts, plus filling `data/locations.json` from this unverified seed.
10. Relationship groups of clerks vs gang members, and any script name hashes that run during a hideout raid, stash job, or criminal-business encounter.
11. Whether `DOES_SCRIPT_WITH_NAME_HASH_EXIST` can see those activity scripts from a plugin.
12. Behaviour when the player is the robber, when two crimes overlap, after death, after arrest, after autosave, after pause-menu save, and after Insert reload. Include killing a civilian, wounding a civilian, and attacking a cop **inside** a criminal location.
13. Whether story missions or scripted random events already manipulate wanted level in a way Phase 1 would fight, and how to detect a scripted random event if `mission_started` does not fire.
14. Heat (`police.heat_tier`) returning after stars change (`docs/wiki/cpp-engine.md` already saw stars come back within seconds on ViceHook 0.32.0).
15. **Held stars / attribution (edge 5).** Get 2 stars at a store, then fight a hideout. Intended: the 2 stars stay, the chase continues, and the hideout fight adds no new stars. Record whether `wanted_changed`, witness crime type, and incident coords can attribute a further increase to the hideout crime. If they cannot, confirm the fallback: stand down without clearing the 2 stars.
16. **Q3 death vs wound.** Wound a bystander inside a hideout without killing them: no stars. Kill a bystander inside a hideout: vanilla stars for that kill. Wound a bystander and let them die later from that harm: vanilla at the death. Make a wounded bystander disappear before death can be read: vanilla. Confirm `IS_PED_DEAD_OR_DYING`, `IS_PED_FATALLY_INJURED`, `GET_PED_SOURCE_OF_DEATH` and `GET_PED_CAUSE_OF_DEATH` on a player kill, a traffic death, and a bleed-out.
17. **Q3 crime types.** Record `VI_GET_PED_WITNESSED_CRIME` type numbers and name hashes for assault, murder, robbery, theft and cop assault. Note whether a wanted block stops those records from forming.
18. **Brawl unarmed detection.** Punch a civilian with fists: which weapon hash and group `GET_CURRENT_PED_WEAPON` / `VI_IS_CURRENT_PED_WEAPON_IN_GROUP` return. Repeat with a knife, a bat, a gun, and a vehicle hit. Record damage-type numbers from `VI_HAS_ENTITY_BEEN_DAMAGED_BY_DAMAGE_TYPE`.
19. **Brawl deaths and theft.** Punch until death: stars only at death. Punch into traffic: stars. Knock down and steal the car, or mug: vanilla for the theft. Punch with stars already held: held stars stay, brawl adds none.
20. **Guards and cops.** Punch an on-duty cop, an off-duty cop, a jewellery-store guard, and a hideout guard. Record relationship group, `VI_GET_ENTITY_FACTION`, `VI_IS_FACTION_OF_TYPE`, `VI_GET_GUARD_PED_STATE` and whether stars appear. Confirm whether any of those peds count as law.
21. **Front override.** Rob an unflagged legit-looking shop: vanilla. Attack each of the four flagged fronts: no stars for crimes against that location. Confirm the override does not cover a neighbouring legit business that shares a building. A test row missing `illegal_operation` or the Illegal Operation reason stays vanilla.
22. **`VI_GET_PROPERTY_OWNERS`.** Walk `VI_GET_ALL_PROPERTIES`, call `VI_GET_PROPERTY_OWNERS` on a player garage, a safehouse, a shop, and a hideout. Record whether the call returns 0, a player character hash, or another character hash. Confirm how to walk the returned list from a plugin. Confirm `VI_GET_PROPERTIES_PLAYER_IS_IN` while standing in a owned garage vs a shop.
23. **Brawl vs concurrent crime.** Punch a customer in a legit shop, then rob the shop: vanilla for the robbery. Punch a civilian while a cop is attacked: vanilla for the cop.

## Feasibility verdict

**Conditionally feasible, not yet proven.**

Detection of shop robberies looks plausible because this build has robbery-location natives, witness/crime records, and wanted-incident natives. Classification of legit vs criminal-owned is **not** provided by zones (those natives are missing), interiors, law areas, untested relationship groups, or `VI_GET_PROPERTY_OWNERS`. **Recommendation:** a hybrid. The per-location data file is the source of truth; a compiled list of criminal activity types (`gang_hideout_raid`, `drug_or_stash`, `criminal_business`) is the policy; engine signals only find the location and trigger that an activity is happening. Who you hit decides. Position may narrow immunity but never grants it. A place is immune only if `class` is `criminal` and `activity_type` is on the approved list. A legit-looking front also needs the edge-4 override. Fallback order: mission/random-event gate → identify the target → robbery-location hash → interior hash → bounds → optional property identity → required holder/vehicle verification → class and activity policy → unknown or unidentified target = vanilla. Only listed vehicles are immune. Suppression uses `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` when the target is criminal-classified. Held stars stay. No new stars for crimes against the location, if the increase can be attributed. If `stars_before > 0` and attribution fails, stand down without clearing. `CLEAR_PLAYER_WANTED_LEVEL` is allowed only when `stars_before == 0` and the rise is attributed. Do not use `SET_MAX_WANTED_LEVEL(0)` or `SET_POLICE_IGNORE_PLAYER`. If the script block fails, stand down to vanilla.

**Q3 feasibility.** Conditionally feasible on paper, not proven. Death natives (`IS_PED_DEAD_OR_DYING`, `IS_PED_FATALLY_INJURED`, `GET_PED_SOURCE_OF_DEATH`, `GET_PED_CAUSE_OF_DEATH`) exist and are corroborated, not behaviour-checked. Damage attribution exists and is probable in the notebook. There is no NPC death event. Delayed death, a vanished victim, and crime-type numbers are open. Fallback: if death cannot be distinguished from a wound, that civilian harm is vanilla.

**Brawl-rule feasibility.** Conditionally feasible on paper, not proven. Unarmed detection has a verified weapon-group native and a notebook fists key, but the unarmed group hash and damage-type numbers are untested. Guard classification cannot use `GET_PED_TYPE` (absent); faction, relationship group and guard-component natives need a survey. Off-duty cops have no dedicated native. Suppression has the same attribution limit as edge 5. **Bryan's decision (Jan 2, 2027, 18:02):** if the weapon group cannot be read during a brawl-type attack, allow it. Bryan accepted that an unknown firearm group could slip through. A weapon that reads as a firearm or throwable stays vanilla. **Bryan's decision (Jan 2, 2027, 18:03):** if the cop native cannot be read, treat the victim as not a cop. A native that reads true, or a Cop or GuardLaw role, stays vanilla.

**Accepted gap.** A keyless damaged car during a held outdoor brawl is ignored. Bryan accepted at 14:55 that a mugging or car theft during an outdoor brawl can go unpunished. The 18:02 fail-open rule covers the same case.

**Loot feasibility.** s5.log and s6.log never show a loot or search crime. `_FIND_ENTITY_LOOTING_PED` `0x3197B0F710D26128` is listing-guess; ViceHook types the return as Entity, gta6-native-db as VEC. `WAS_PED_KNOCKED_OUT` is in the SDK and unnamed in native-db. The game cannot yet tell unconscious loot from corpse loot. **Bryan's decision (Jan 2, 2027, 18:02):** if they cannot be told apart, or the alive/dead state cannot be read, allow looting on a non-cop. A known corpse stays vanilla.

Biggest unknowns: whether criminal hideouts appear in the robbery-location list at all; whether blocking wanted level also stops dispatch; whether that block also hides a concurrent civilian or cop crime from `wanted_changed`; how to identify the crime target reliably; which script names or relationship groups, if any, mark a hideout raid at runtime; whether star increases can be attributed while already wanted; whether NPC death can be confirmed after a wanted block; and how the engine marks cops, off-duty cops and guards.

Phase 1 should not start gameplay code until a permitted in-game survey fills the data file and confirms the suppression native that actually works on Bryan's install.
