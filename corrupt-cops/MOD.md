# Corrupt Cops

| | |
|---|---|
| **What it does** | In free roam, police ignore crimes against criminal-owned places, listed gang members anywhere, and non-lethal fist fights and melee-weapon fights with NPCs other than cops. The master switch starts off |
| **Where it is in the game** | F4 > Addons > Corrupt Cops |
| **Options** | Corrupt Cops enabled (off). Gang hideouts (on). Criminal businesses (on). Brawls don't draw stars (on). Gang members anywhere (on). Spillover radius 40 m. Spillover grace time 10 s. Strictness Normal. Feedback Notice. Debug overlay (off). Survey mode (off). Presence log (on). Log this spot. Teleport to next spot-check place. Reset to defaults. Status rows |
| **Keys** | Survey log hotkey, default U, rebindable in Kerosene Settings > Hotkeys |
| **What it changes in the game** | Wanted-level script block and incident dispatch, only while an immune crime is active and the master switch is on. Released on disable, Turn Everything Off, death and reload. Survey mode is read-only. Survey teleport only moves the player |
| **Files it installs** | `CorruptCops.asi` and `locations.json`, in the mods folder |
| **How to remove it** | Delete those files. Settings are in `Kerosene\addons\corruptcops.main` |
| **Version** | 0.3.6 |
| **Unverified functions it uses** | Robbery-location, interior, wanted-incident, wanted-block, faction, guard, death and robber-component natives listed in `docs/research-phase1.md`. Each miss falls back to vanilla. Survey also reads `VI_GET_ROBBERY_LOCATION_NEAR_COORDS` and `VI_GET_ROBBERY_LOCATION_DATA` (inferred). Ground probe uses `GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD` |

## Quality control

| Step | Who | Result | Date |
|---|---|---|---|
| Builds and passes `build.cmd` | Völund | 211 of 211 tests passed (204 of them from tests.txt) | 2027-01-02 |
| Code review | Forseti | pending | |
| In-game test | Forseti | pending | |

## Decided without asking

- Folder `corrupt-cops/`, output `CorruptCops.asi`, Kerosene id `corruptcops.main`.
- Until law-faction hashes are surveyed, an NPC whose role cannot be read is vanilla, except the brawl rule. Bryan decided on Jan 2, 2027 at 18:03 that an unreadable cop native is treated as not a cop. A native that reads true, or a Cop or GuardLaw role, stays vanilla.
- Scripted random events are detected by cutscene and by a surveyed script hash; the fake game uses `0xC0FFEE00`.
- Debug logging follows the Debug overlay toggle and writes through `logLine` to `ViceHook.log`.
- Survey mode is a separate toggle, off by default, and works with the master switch off. It logs player coords, interior name hash, room key and nearest robbery hash. Distance stays `-1` until the robbery-location data layout is known. Automatic lines fire about every 3 s only when the reading changed. Log this spot and the U hotkey write at once. Survey never changes police, wanted level, stars or wanted blocks.
- Session 2: a Place entry at the player with no robbery hash or interior does not veto a brawl. The robber-component native only reports that the component exists. A theft with a robbery hash, a weapon, a death or a real ped target still forces vanilla.
- This build has no GET_PED_TYPE and no documented ped-type enum. Unnamed native `0xCC532654BF7AE433` (hash-database name `_IS_PED_A_COP`) marks law when true. For non-lethal brawls, any victim is eligible unless that native reads true or the role is Cop or GuardLaw. Bryan decided on Jan 2, 2027 at 18:03: an unreadable cop native is treated as not a cop. Unknown role or relationship, including `0x2836dad`, is eligible for that brawl rule only. Survey logs nearby peds' raw cop-native answer, relationship group, model and faction.
- Bryan decided on Jan 2, 2027 at 18:02: "let's have less stars rather than more. So if we can't tell, just allow it." An unknown weapon group during a brawl-type attack is immune. Bryan accepted that an unknown firearm group could slip through. A known gun or throwable stays vanilla. If unconscious loot and corpse loot cannot be told apart, or the alive/dead state cannot be read, looting a non-cop is immune. A known corpse stays vanilla.
- Survey teleport cycles Brian's Lockup, Kingpin Bowling, then the optional other spot-check centres. Ground probe: high hit, hit from stored z+2, hit from stored z-8; prefer the lowest hit within 8 m of the stored z so a roof loses to street level. After arrival, wait until the player has stood still about 3 s, then one survey line. Refuse in a vehicle (leave it first) and during a mission or cutscene. Only the player position changes.
- With the master switch off, the nearby ped and vehicle crime scan is skipped. That scan was the obvious per-frame cost while idle.
- Criminal-row bounds centres come from LeonidaPedia game-file points of build 1.0.2.1. Bryan decided on Jan 1, 2027: "Make sure we apply those same room and zone fixes to all criminal sites. When in doubt, go large on the radius - I'd rather we spill over a bit than to get stars because of a zone being too tight." Fronts keep core 25 m and grounds 35 m. Other criminal businesses use core 40 m and grounds 75 m. Compounds use core 50 m and grounds max(plausible trigger volume, 150 m), cap 250 m. Non-front rows set `match.room_optional` true so a live interior matches without the room key. Fronts keep own-room.
- Bryan decided on Jan 1, 2027: "Yes, attacking listed gang members is star-free anywhere." The loader builds a faction union once from sourced factions on criminal rows. `0x0` never enters it. Toggle **Gang members anywhere** defaults on; off falls back to site-only gang+area.
- Unconfirmed interior joaat hashes and the three front robbery hashes live in `candidate_keys`. The matcher ignores that block. The loader ignores live match hashes and bounds unless `verification` is `verified`. Survey teleport may still read an unverified row's stored centre.
- Bryan decided on Jan 1, 2027: the listed gang inside a trusted area counts. A ped whose known faction is on a verified criminal row's list, standing inside that row's bounds, resolves to that row. Unknown or `0x0` faction does not. A legit robbery hash or interior wins over criminal bounds. Overlapping criminal bounds keep only matching factions; nearest centre wins; equal distance stays vanilla. Faction hashes come from LeonidaPedia map_businesses.csv. Kolt `0x15ec0179` is confirmed by s3.log. Other filled factions are source-only and may drive gang+area. Five fence rows have no source faction and stay empty.
- `tools/import_survey_log.py` reads the debug log and proposes `locations.json` updates. Dry-run is the default. A spot-check passes on the 5.0 m coordinate rule. A wrong joaat candidate is marked disproven and does not fail that check. `--apply` may write a logged interior and room from a passing spot-check. A logged robbery hash stays an unconfirmed candidate.
- Bryan decided on Jan 1, 2027: if every spot-check passes, trust the other criminal locations in bulk for coordinates and bounds only. Later the same day he decided the spot-check can be just Brian's Lockup and Kingpin Bowling. `--bulk-verify-bounds` accepts at least two passing places, refuses on any failure, and never promotes candidate hashes.
- M7 Compound grounds are 62 m from its trigger volume and cover the GTAVIMap point 36.7 m away. Weed Grow grounds are 45 m and cover the GTAVIMap point 29.4 m away.
- Session 5, Bryan: err on the side of no cops. A Place whose robbery hash and interior match no row, standing inside a verified non-front criminal row's grounds, resolves to the nearest such centre. Fronts stay own-interior and own-room, and a neighbour's bounds never cover a front's Place. A known legit robbery or interior still wins. Each such resolution logs once per key set as `learned robbery=0x… interior=0x… room=0x… row=<id>`.
- Gang-anywhere labels the nearest criminal row with that faction, not the first row in the file.
- While a brawl is held, a keyless faction-0 target that is not a cop and not dead does not veto the brawl: an unarmed ped hit, or a bumped vehicle. Death, any weapon, theft or mugging with a robbery hash, a cop, and a known legit key stay vanilla. An unknown interior with no robbery hash, outside criminal bounds, is ignored during a held brawl the same way as a phantom Place.
- Accepted gap: a keyless damaged car during a held outdoor brawl is ignored. Bryan accepted at 14:55 that a mugging or car theft during an outdoor brawl can go unpunished. The 18:02 fail-open rule covers the same case, because the mod cannot tell a bump from a steal when the car has no robbery or interior key.
- `tools/import_survey_log.py --promote-learned` proposes live keys after 2 distinct sessions or encounters. Session is the log file. Encounter is a run of learned lines for that key set with no gap of 60 s or more. Promotion is refused when a learned robbery or interior hash already belongs to another row's match keys or candidate keys.
- Loot immunity follows the **Brawls don't draw stars** toggle. Off means looting stays vanilla.
- Presence log is a read-only probe. Default on. It writes only while **Corrupt Cops enabled** and **Debug overlay** are also on. It never changes immunity or vanilla decisions. Scan radius 100 m, nearest 80 peds, tracking table 64 slots, no per-frame heap. If the table fills, one `presence-cap slots=64` line is written. Out of combat it scans every 2 s and logs on a count change or at most every 10 s. Combat, wanted, a hostile nearby ped, a tracked body, or the 60 s tail after a death or knockout scans every 1 s and logs on change. A crime or star event forces one line at once. `pedFaction` still falls back to the relationship group, including on dead peds. `0x2836dad` and `0x0` count as civilians. Cops win over a listed gang faction. `gangpct = round(100*gang/total)`, or 0 when total is 0. The player is excluded. Dead and knocked-out peds stay in the total and in their class. Presence lines also carry the top 5 relationship-group counts as `rel 0xhash:count`, and a `seq=` number.
- Wanted changes log as `wanted from=a to=b t=… seq=…` on the same millisecond clock as the other presence lines. Death is logged before the wanted change on the same tick, so a kill that raises stars can be ordered.
- Each dead or knocked-out ped writes `presence-body faction=0x… rel=0x… readable=0/1 age=Ns seq=…` once per second until it despawns, then one `presence-despawn` line. `readable=1` means the faction and relationship-group reads succeeded. A ped with no model is `readable=0`.
- Robbery and alarm events use the existing hooks `VI_GET_ROBBERY_LOCATION_OF_PED`, `GET_INTERIOR_FROM_ENTITY`, `GET_INTERIOR_LOCATION_AND_NAMEHASH`, `GET_ROOM_KEY_FROM_ENTITY` and `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE`. Each new robbery key set logs `presence-event kind=robbery ... match=<row|none>`. An active alarm logs `kind=alarm`. Match is a live robbery or interior row only; an unmatched legit-shop hash still logs its keys with `match=none`.
- Combat mode uses `GET_PLAYER_WANTED_LEVEL` (verified-medium, tested in this game), `IS_PED_IN_MELEE_COMBAT` and `IS_PED_IN_COMBAT` (corroborated; the notebook saw combat reads in this game), and `GET_RELATIONSHIP_BETWEEN_PEDS` (corroborated, not run in this project). Relationship 4 or 5 counts as hostile. A relationship outside 0-5 fails toward more logging. A missed combat read can only delay the 1 s cadence; it does not change a decision.
- `WAS_PED_KNOCKED_OUT` is corroborated in the ViceHook table and unnamed in native-db. It has not been run in this game. The fake game treats health 1-39 as knocked out. A dead ped is counted as dead, not knocked out. If the native is wrong in the real game, `ko=` can be wrong; decisions stay unchanged.
- `worldGetNear` is probable, not tested in this game. The probe reads faction on every returned ped, including dead ones. If the real pool drops dead peds, the log will show a count drop or `presence-despawn`.
- An all-zero learned key set, and a room-only key with robbery 0 and interior 0, is not logged as learned and is not a sighting. Existing design already said a room key alone does not promote. The Place can still resolve by bounds. `tools/import_survey_log.py` rejects those learned lines with a logged reason.

## To see in the game

What the made-up game can't prove. All of it goes in one game session. Real in-game tests need Bryan's explicit OK. Full steps: `docs/ingame-test-plan.md`.

- Survey mode on, master switch off: standing at Brian's Lockup or Kingpin Bowling, Log this spot writes a survey line. Teleport targets may land on roofs; walk to street level first.
- After this fix: master switch on, punch a civilian on the street, no stars, even if the debug log also shows a Place entry at the player with robbery `0x0`.
- Hit a civilian with a bat or knife without killing them: no stars. Kill them with that weapon: stars. Hit a cop with a bat: stars.
- Loot a knocked-out civilian: no stars if the loot native sees the body. Loot a dead civilian: stars. Loot a cop: stars. If the alive/dead state cannot be read: no stars on a non-cop.
- Punch a civilian whose cop native cannot be read: no stars. Punch a Cop-role ped whose cop native cannot be read: stars.
- Hit a civilian with a weapon whose group cannot be read: no stars. Hit them with a gun: stars.
- Punch until the civilian dies: stars. Punch with a gun: stars. Steal during the brawl at a robbery location: stars.
- Hideout fight: no stars. Store robbery: stars as vanilla.
- Held stars stay. Killing a civilian is vanilla. Punching a cop is vanilla.
- Standing inside a bulk-verified bound with no live match key and no listed holder: vanilla.
- After faction hashes are surveyed: attacking a listed holder inside that row's verified bounds, no stars. Wrong faction or `0x0` faction: vanilla. With Gang members anywhere on, a listed member far from the site: no stars. With that toggle off, the same far member: vanilla. A legit shop hash or interior inside those bounds: vanilla.
- Kingpin Bowling raid, including rooms other than `0xdbd872aa`: no stars for the building or its Kolt members.
- Kolt Stash House raid: gang targets labelled stash_house, unknown Place keys inside the grounds, no stars.
- Street brawl: punch a civilian, bump a car or hit a faction-0 ped unarmed, no stars. Kill, draw a gun, rob with a robbery hash, or hit a cop: stars. Accepted gap: a keyless car theft during that outdoor brawl can also go unpunished.
- Off-duty cop and shop guard cop-native readings are still open.
- Presence log: master switch on, Debug overlay on, Presence log on. Stand near mixed peds. The log writes `presence t=...` with total, gang, otherfaction, civ, cop, dead, ko, gangpct, r50, faction counts, `rel 0x...` counts and `seq=`. A crime or star writes a line at once. Out of combat, unchanged counts stay quiet until 10 s. In combat or wanted, a count change can log every 1 s. A wanted change writes `wanted from=a to=b t=... seq=...`. Kill or knock out a nearby ped: `presence-death faction=0x... listed=0/1 cop=0/1 dist=... seq=...`, then `presence-body ... age=Ns` once a second until despawn. After the last death or knockout, the 1 s cadence holds for 60 s. A vanished body writes `presence-despawn`. Rob a shop or trip an alarm: `presence-event kind=robbery|alarm` with the live keys, even when `match=none`. Turning Presence log off, Debug overlay off, or the master switch off stops the lines. Stars and immunity stay as they were with the probe off.
- After this zero-key fix: a Place with robbery `0x0` and interior `0x0` inside criminal bounds must not write `learned robbery=0x0 interior=0x0`.

## Changes

- 0.3.6: Read-only presence probe with combat cadence, death/knockout/despawn lines, and a 60 s tail. All-zero and room-only learned keys are not logged or imported.
- 0.3.5: Session 5 unknown Place keys inside criminal bounds, nearest gang-anywhere label, learned-key log and importer, brawl hold ignores a keyless faction-0 ped or bumped vehicle.
- 0.3.4: Session 4 Kingpin Place and room fix, Bryan's larger zones and room-optional non-fronts, Kingpin robbery `0xf30fd614` live, listed gang members star-free anywhere, one immunity notice per encounter with a 60 s cooldown.
- 0.3.3: Bryan's listed-gang-in-verified-bounds rule. Weed Grow grounds tightened to 35 m. M7 Compound stays at 75 m.
- 0.3.2: Session 2 brawl veto fix, survey `dist=-1`, Brian's Lockup and Kingpin Bowling live interior and room keys, bulk bounds verify for the other criminal rows.
- 0.3.0: Survey mode, survey log hotkey, survey teleport with roof-to-street ground probe, idle crime-scan skip while the master switch is off. Bulk bounds verify accepts a spot-check set of at least two passing places.
- 0.2.0: Phase 1 gameplay, runtime locations loader, Kerosene page, debug survey log. Criminal bounds pre-filled from online game-file coordinates; candidate keys cannot grant immunity.
- 0.1.0: scaffold from the kit template.
