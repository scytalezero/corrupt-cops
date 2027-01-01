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

### Approaches considered

| Approach | Verdict | Why |
|---|---|---|
| Zones / `GET_NAME_OF_ZONE` | Not viable as a primary signal | Those natives are not in this build's table. Law areas name the responding faction, not the owner of a business. |
| Interiors | Useful as a **key**, not as a classifier | `INTERIOR::GET_INTERIOR_FROM_ENTITY` `0xA89B909E4BE89767`, `GET_INTERIOR_AT_COORDS` `0xA3B96F8F322C9361`, `GET_INTERIOR_LOCATION_AND_NAMEHASH` `0xC3D4FD797BAE1782`, `IS_VALID_INTERIOR` `0xA6086093FE83E4CE` are named & documented (`corroborated`). An interior id or name hash can identify *which* shop. Nothing in NativeDB says "this interior is a gang hideout". |
| Ped relationship groups | Weak fallback | `PED::GET_PED_RELATIONSHIP_GROUP_HASH` `0x9D26A0FB82422FB7` and `GET_RELATIONSHIP_BETWEEN_PEDS` `0xF1508EDE145A52C5` are named & documented (`corroborated`). `notebook/missions.md` lists relationships between groups as **untested**. A clerk and a gang member may share or not share groups in ways we have not seen. `PED::SET_RELATIONSHIP_GROUP_AFFECTS_WANTED_LEVEL` `0x72B764C3DFEE0542` (`inferred-medium`) might change who generates stars, but that is a global group switch, not a per-shop classifier. |
| Script / mission state | Needed as a **gate**, not a classifier | Pause Phase 1 during story missions and cutscenes. Mission state does not say a free-roam shop is criminal-owned. |
| Robbery-location hash | Best **identity** for shops | The game already names robbery locations. `VI_GET_ROBBERY_LOCATION_DATA` says the about-text includes "such as a shop". Whether gang hideouts appear in that same list is **unknown**. |
| Law area | Wrong question | `VI_GET_LAW_AREA_*` answers "who polices here", not "who owns this till". |
| Curated list | **Recommended classifier** | A table of robbery-location hashes, interior name hashes, and/or coord volumes, each tagged `legit` or `criminal`. Built from an in-game survey. Unknown places default to **legit** so police still respond unless we are sure. |

### Recommended approach, with fallbacks

1. **Primary identity:** robbery-location name hash from `VI_GET_ROBBERY_LOCATION_OF_PED` / `VI_GET_ROBBERY_LOCATION_NEAR_COORDS`. Look the hash up in a curated table shipped with the mod.
2. **Fallback identity:** interior from `GET_INTERIOR_FROM_ENTITY(player)` plus `GET_INTERIOR_LOCATION_AND_NAMEHASH`, looked up in the same table.
3. **Second fallback:** coord volume (centre + radius, or a box) for outdoor hideouts that have no robbery location and no interior.
4. **Weak hint only:** nearby peds' `GET_PED_RELATIONSHIP_GROUP_HASH`. Use it to *suggest* a table entry during research, not to suppress police at runtime until relationship groups are tested in the game.
5. **Default:** if the place is not in the table, treat it as **legit**. Phase 1 then changes nothing. False "this is criminal" is worse than a missed hideout.

`VI_DOES_SHOP_OFFER_ITEM` `0xD790C2F4B1F419C5` (named & documented, `verified-descriptive`) can confirm a shop counter, but it does not say the shop is lawful.

Bragi should own the first curated list after a survey session Bryan allows. Until that list exists, Phase 1 cannot classify.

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
8. Interior name hashes for candidate shops and hideouts, and a first curated list.
9. Relationship groups of clerks vs gang members.
10. Behaviour when the player is the robber, when two crimes overlap, after death, after arrest, after autosave, after pause-menu save, and after Insert reload.
11. Whether story missions already manipulate wanted level in a way Phase 1 would fight.
12. Heat (`police.heat_tier`) returning after we clear stars (`docs/wiki/cpp-engine.md` already saw stars come back within seconds on ViceHook 0.32.0).

## Feasibility verdict

**Conditionally feasible, not yet proven.**

Detection of shop robberies looks plausible because this build has robbery-location natives, witness/crime records, and wanted-incident natives. Classification of legit vs criminal-owned is **not** provided by zones (those natives are missing), interiors, law areas, or untested relationship groups. A **curated list**, keyed first by robbery-location hash and then by interior or coords, is the only approach that matches the data we have. Suppression has verified read/clear/max-wanted natives and a script wanted-block that ViceHook has at least partly checked; dispatch-specific natives are named but mostly unverified.

Biggest unknowns: whether criminal hideouts appear in the robbery-location list at all; whether blocking wanted level also stops dispatch; and how to keep a concurrent legit crime from being silenced.

Phase 1 should not start gameplay code until a permitted in-game survey fills the curated list and confirms the suppression native that actually works on Bryan's install.
