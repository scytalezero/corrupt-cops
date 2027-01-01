# Corrupt Cops

| | |
|---|---|
| **What it does** | In free roam, police ignore crimes against criminal-owned places, listed gang members anywhere, and non-lethal fist fights with NPCs other than cops. The master switch starts off |
| **Where it is in the game** | F4 > Addons > Corrupt Cops |
| **Options** | Corrupt Cops enabled (off). Gang hideouts (on). Criminal businesses (on). Brawls don't draw stars (on). Gang members anywhere (on). Spillover radius 40 m. Spillover grace time 10 s. Strictness Normal. Feedback Notice. Debug overlay (off). Survey mode (off). Log this spot. Teleport to next spot-check place. Reset to defaults. Status rows |
| **Keys** | Survey log hotkey, default U, rebindable in Kerosene Settings > Hotkeys |
| **What it changes in the game** | Wanted-level script block and incident dispatch, only while an immune crime is active and the master switch is on. Released on disable, Turn Everything Off, death and reload. Survey mode is read-only. Survey teleport only moves the player |
| **Files it installs** | `CorruptCops.asi` and `locations.json`, in the mods folder |
| **How to remove it** | Delete those files. Settings are in `Kerosene\addons\corruptcops.main` |
| **Version** | 0.3.4 |
| **Unverified functions it uses** | Robbery-location, interior, wanted-incident, wanted-block, faction, guard, death and robber-component natives listed in `docs/research-phase1.md`. Each miss falls back to vanilla. Survey also reads `VI_GET_ROBBERY_LOCATION_NEAR_COORDS` and `VI_GET_ROBBERY_LOCATION_DATA` (inferred). Ground probe uses `GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD` |

## Quality control

| Step | Who | Result | Date |
|---|---|---|---|
| Builds and passes `build.cmd` | Völund | 141 of 141 fake-game tests passed | 2027-01-01 |
| Code review | Forseti | pending | |
| In-game test | Forseti | pending | |

## Decided without asking

- Folder `corrupt-cops/`, output `CorruptCops.asi`, Kerosene id `corruptcops.main`.
- Until law-faction hashes are surveyed, an NPC whose role cannot be read is vanilla, except Bryan's Jan 1, 2027 brawl rule: a non-lethal fist fight is eligible unless the cop native reads true or cannot be read.
- Scripted random events are detected by cutscene and by a surveyed script hash; the fake game uses `0xC0FFEE00`.
- Debug logging follows the Debug overlay toggle and writes through `logLine` to `ViceHook.log`.
- Survey mode is a separate toggle, off by default, and works with the master switch off. It logs player coords, interior name hash, room key and nearest robbery hash. Distance stays `-1` until the robbery-location data layout is known. Automatic lines fire about every 3 s only when the reading changed. Log this spot and the U hotkey write at once. Survey never changes police, wanted level, stars or wanted blocks.
- Session 2: a Place entry at the player with no robbery hash or interior does not veto a brawl. The robber-component native only reports that the component exists. A theft with a robbery hash, a weapon, a death or a real ped target still forces vanilla.
- This build has no GET_PED_TYPE and no documented ped-type enum. Unnamed native `0xCC532654BF7AE433` (hash-database name `_IS_PED_A_COP`) marks law when true. Bryan decided on Jan 1, 2027: for non-lethal fist fights only, any victim is eligible unless that native reads true or cannot be read. Unknown role or relationship, including `0x2836dad`, is eligible for that brawl rule only. Survey logs nearby peds' raw cop-native answer, relationship group, model and faction.
- Survey teleport cycles Brian's Lockup, Kingpin Bowling, then the optional other spot-check centres. Ground probe: high hit, hit from stored z+2, hit from stored z-8; prefer the lowest hit within 8 m of the stored z so a roof loses to street level. After arrival, wait until the player has stood still about 3 s, then one survey line. Refuse in a vehicle (leave it first) and during a mission or cutscene. Only the player position changes.
- With the master switch off, the nearby ped and vehicle crime scan is skipped. That scan was the obvious per-frame cost while idle.
- Criminal-row bounds centres come from LeonidaPedia game-file points of build 1.0.2.1. Bryan decided on Jan 1, 2027: "Make sure we apply those same room and zone fixes to all criminal sites. When in doubt, go large on the radius - I'd rather we spill over a bit than to get stars because of a zone being too tight." Fronts keep core 25 m and grounds 35 m. Other criminal businesses use core 40 m and grounds 75 m. Compounds use core 50 m and grounds max(plausible trigger volume, 150 m), cap 250 m. Non-front rows set `match.room_optional` true so a live interior matches without the room key. Fronts keep own-room.
- Bryan decided on Jan 1, 2027: "Yes, attacking listed gang members is star-free anywhere." The loader builds a faction union once from sourced factions on criminal rows. `0x0` never enters it. Toggle **Gang members anywhere** defaults on; off falls back to site-only gang+area.
- Unconfirmed interior joaat hashes and the three front robbery hashes live in `candidate_keys`. The matcher ignores that block. The loader ignores live match hashes and bounds unless `verification` is `verified`. Survey teleport may still read an unverified row's stored centre.
- Bryan decided on Jan 1, 2027: the listed gang inside a trusted area counts. A ped whose known faction is on a verified criminal row's list, standing inside that row's bounds, resolves to that row. Unknown or `0x0` faction does not. A legit robbery hash or interior wins over criminal bounds. Overlapping criminal bounds keep only matching factions; nearest centre wins; equal distance stays vanilla. Faction hashes come from LeonidaPedia map_businesses.csv. Kolt `0x15ec0179` is confirmed by s3.log. Other filled factions are source-only and may drive gang+area. Five fence rows have no source faction and stay empty.
- `tools/import_survey_log.py` reads the debug log and proposes `locations.json` updates. Dry-run is the default. A spot-check passes on the 5.0 m coordinate rule. A wrong joaat candidate is marked disproven and does not fail that check. `--apply` may write a logged interior and room from a passing spot-check. A logged robbery hash stays an unconfirmed candidate.
- Bryan decided on Jan 1, 2027: if every spot-check passes, trust the other criminal locations in bulk for coordinates and bounds only. Later the same day he decided the spot-check can be just Brian's Lockup and Kingpin Bowling. `--bulk-verify-bounds` accepts at least two passing places, refuses on any failure, and never promotes candidate hashes.
- M7 Compound grounds are 62 m from its trigger volume and cover the GTAVIMap point 36.7 m away. Weed Grow grounds are 45 m and cover the GTAVIMap point 29.4 m away.

## To see in the game

What the made-up game can't prove. All of it goes in one game session. Real in-game tests need Bryan's explicit OK. Full steps: `docs/ingame-test-plan.md`.

- Survey mode on, master switch off: standing at Brian's Lockup or Kingpin Bowling, Log this spot writes a survey line. Teleport targets may land on roofs; walk to street level first.
- After this fix: master switch on, punch a civilian on the street, no stars, even if the debug log also shows a Place entry at the player with robbery `0x0`.
- Punch until the civilian dies: stars. Punch with a gun: stars. Steal during the brawl at a robbery location: stars.
- Hideout fight: no stars. Store robbery: stars as vanilla.
- Held stars stay. Killing a civilian is vanilla. Punching a cop is vanilla.
- Standing inside a bulk-verified bound with no live match key and no listed holder: vanilla.
- After faction hashes are surveyed: attacking a listed holder inside that row's verified bounds, no stars. Wrong faction or `0x0` faction: vanilla. With Gang members anywhere on, a listed member far from the site: no stars. With that toggle off, the same far member: vanilla. A legit shop hash or interior inside those bounds: vanilla.
- Kingpin Bowling raid, including rooms other than `0xdbd872aa`: no stars for the building or its Kolt members.
- Off-duty cop and shop guard cop-native readings are still open.

## Changes

- 0.3.4: Session 4 Kingpin Place and room fix, Bryan's larger zones and room-optional non-fronts, Kingpin robbery `0xf30fd614` live, listed gang members star-free anywhere, one immunity notice per encounter with a 60 s cooldown.
- 0.3.3: Bryan's listed-gang-in-verified-bounds rule. Weed Grow grounds tightened to 35 m. M7 Compound stays at 75 m.
- 0.3.2: Session 2 brawl veto fix, survey `dist=-1`, Brian's Lockup and Kingpin Bowling live interior and room keys, bulk bounds verify for the other criminal rows.
- 0.3.0: Survey mode, survey log hotkey, survey teleport with roof-to-street ground probe, idle crime-scan skip while the master switch is off. Bulk bounds verify accepts a spot-check set of at least two passing places.
- 0.2.0: Phase 1 gameplay, runtime locations loader, Kerosene page, debug survey log. Criminal bounds pre-filled from online game-file coordinates; candidate keys cannot grant immunity.
- 0.1.0: scaffold from the kit template.
