# Corrupt Cops: in-game test plan (Phase 1)

Nothing here is run until Bryan says the game may be opened. Each step is "I do X → Y must happen". Passing the fake-game tests does not prove the real game obeys.

## Saves, install and rollback

1. Before any install, I back up the current saves and note the playthrough slot → Bryan's playthrough is not the test save.
2. I use a dedicated test save slot only, and I do not save over the playthrough → a bad session can be thrown away.
3. I install only after Bryan's OK, with `install.ps1` → an existing `CorruptCops.asi` and `locations.json` are each copied to a `.before-*` backup first.
4. To uninstall, I delete `CorruptCops.asi` and `locations.json`, restore the `.before-*` backups if they exist, and reload or restart → police and wanted stars behave as vanilla, with the mod gone.

## Setup and calibration spot-check

5. I start offline story mode on the test save, and open F4 > Addons > Corrupt Cops → the master switch is off, Survey mode is off, and police behave as vanilla.
6. I turn on **Survey mode**. The master switch may stay off. Survey mode is read-only: it never changes police, wanted level, stars or wanted blocks. I walk to a convenience store, a hideout, a flagged front and a player garage, or I stand at a spot-check place → about every 3 s, and only when the reading changed (moved more than about 1 m, or interior, room or nearest robbery changed), the log next to the usual ViceHook log writes a line of this form:
   `[CorruptCops] debug robbery=0x... interior=0x... room=0x... coords=x,y,z faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey dist=...`
   **Log this spot** and the survey hotkey (default **U**, rebindable in Kerosene Settings > Hotkeys) write the same line at once. Debug overlay is a separate toggle and is not required.
7. I do a calibration spot-check. **Bryan's decision (Jan 1, 2027):** the spot-check can be just 2 places, Brian's Lockup and Kingpin Bowling. Kerosene's location DB lacks the other four and he does not have them on his map. Watson Bay Safehouse, Vespucci Mansion, M7 Compound and Weed Grow stay optional.
   At each place I stand still. Teleport targets may land on roofs: if I used a teleport or Kerosene's location hop, I walk to street level before logging. Then I press **Log this spot** (or the survey hotkey). After that I run `python3 tools/import_survey_log.py ViceHook.log`.
   Optional help: with Survey mode on, **Teleport to next spot-check place** cycles Brian's Lockup, Kingpin Bowling, then the optional others, using each row's stored centre. The ground probe looks from high, from just above the stored z, and from below it, and prefers the lowest walkable hit near the stored z so a roof does not win. After arrival it waits until the player has stood still about 3 s, then writes one survey line. The master switch may stay off. The teleport refuses during a mission or cutscene, and refuses while the player is in a vehicle (leave the vehicle first). Only the player position changes.
   A place **passes** when the logged coords are within **5.0 m** of that row's stored centre, except at M7 Compound and Weed Grow (see below). A wrong precomputed interior or robbery candidate is **candidate disproven**. It does not fail the coordinate check. Session 2 showed that joaat-of-interior-name is not the hash `GET_INTERIOR_LOCATION_AND_NAMEHASH` returns.
   Places and stored centres:
   - Brian's Lockup: centre `-3255.8, -6552.6, 3.2`; pass if logged coords are within 5.0 m.
   - Kingpin Bowling: centre `-6388.35, 3216.22, 5.6`; pass if logged coords are within 5.0 m.
   - Optional: Watson Bay Safehouse: centre `-4576.41, -2931.78, 8.0`; pass if logged coords are within 5.0 m and the interior hash is `0x0ad56dd7` when an interior is reported.
   - Optional: Vespucci Mansion: centre `489.2, 1212.5, 3.0`; pass if logged coords are within 5.0 m and the interior hash is `0xfda5e91c` when an interior is reported.
   - Optional: M7 Compound: LeonidaPedia centre `-2491.49, -3372.64, 9.0`; GTAVIMap point `-2482.5, -3408.0, 12.5`. Pass if logged coords are within 5.0 m of **either** point. Record which source was right (`LeonidaPedia`, `GTAVIMap`, or `neither`). Candidate interiors: `0x64e1e720`, `0x8ff8b625`.
   - Optional: Weed Grow: LeonidaPedia centre `-1360.16, 7115.22, 32.24`; GTAVIMap point `-1383.7, 7131.3, 39.3`. Pass if logged coords are within 5.0 m of **either** point. Record which source was right. Candidate interior: `0x5283de9d`.
   After a coordinate pass, `python3 tools/import_survey_log.py ViceHook.log --apply` may write the logged interior and room hashes as live match keys. A logged robbery hash stays an unconfirmed candidate and is not copied into `match.robbery_location_hash`. A room key alone never promotes.
   **Bryan's decision (relayed Jan 1, 2027):** "If the spot-check passes, trust the other 39 locations in bulk." **Bryan's later decision (Jan 1, 2027):** a spot-check set of at least 2 places is enough, and those places must all pass. Only then one explicit bulk step marks the remaining criminal rows `verified` for coordinates and bounds only: `python3 tools/import_survey_log.py ViceHook.log --bulk-verify-bounds --apply`. Candidate hashes stay candidates and are not copied into live `match` keys until the log actually sees them. The bulk flag refuses unless at least two spot-check places are in the log and every logged spot-check place passed. Any failure still means no bulk accept. Dry-run stays the default.
   **Bryan's decision (Jan 1, 2027):** "Yes, the listed gang inside a trusted area counts." Position alone still never grants immunity. A listed gang holder inside that row's verified bounds can resolve to the row. Unknown or `0x0` faction cannot. Faction hashes now come from LeonidaPedia `map_businesses.csv`. Kolt & Associates `0x15ec0179` is confirmed by s3.log. Other filled factions are source-only and may still drive gang+area because those bounds are verified. Five fence rows have no source faction and stay empty. A live legit robbery hash or interior still wins over criminal bounds.
   **Bryan's decision (Jan 1, 2027):** "Make sure we apply those same room and zone fixes to all criminal sites. When in doubt, go large on the radius - I'd rather we spill over a bit than to get stars because of a zone being too tight." Non-front criminal rows have `match.room_optional` true. Fronts stay own-room. Non-front criminal businesses use at least 75 m grounds. Compounds use max(plausible trigger volume, 150 m), cap 250 m. Fronts stay at 35 m.
   **Bryan's decision (Jan 1, 2027):** "Yes, attacking listed gang members is star-free anywhere."
   **s3.log (Brooks Boatworks, main a1cfb95, 14:38-14:51):** survey mode was mostly off. There is one survey line, at `-6524.4,4278.5,5.4`, 63.8 m from the stored centre. The centre check is from crime readings, not a survey spot-check. Closest Kolt crime reading is 9.7 m from `(-6555.95, 4333.89)`. Six `survey-ped` lines show `faction=0x15ec0179` and `rel=0xcc7d7358`. The fight spilled to about 495 m.
   **If any spot-check fails:** no bulk accept at all. I record the place, logged coords, hashes, distance to each stored point, and which check failed. That row stays `unverified`. The remaining rows stay unverified. If `--apply` already wrote the file, I restore `locations.json` from the timestamped `.before-import-survey-log-*` backup, reload the mod, and confirm police are vanilla.
   M7 Compound and Weed Grow were not in the session-2 spot-check. Do not treat a later pass as already done.
   The loader ignores live match hashes and bounds unless `verification` is `verified`. Survey teleport may still read an unverified row's stored centre. `python3 tools/import_survey_log.py ViceHook.log` proposes updates and writes nothing unless `--apply` is given. A later load accepts the file; a bad file stays vanilla and is logged. Candidate keys never grant immunity.

   Side evidence from the first in-game look (no data change; rows stay unverified until the import flow says otherwise):
   - Kerosene's own Brian's Lockup teleport target was `(-3256.8, -6557.1)`, 4.6 m from our centre `(-3255.8, -6552.6)`. Its ground z 5.5 was a roof, and the player ended at street level `(-3251.5, -6553.4, 2.5)`. Teleport targets may land on roofs; walk to street level before logging.
   - Bryan's map-marker waypoint at Kingpin Bowling logged `(-6388.3, 3216.2)` vs our centre `(-6388.35, 3216.22)`, so Kingpin's coordinates are confirmed from the game's own blip. This is evidence only. Do not mark the row verified in data from this note; the import flow does that.
8. I record relationship groups and factions of clerks, gang holders, on-duty cops, off-duty cops and shop guards → unknown roles stay vanilla for everything except the non-lethal brawl rule. A cop native that reads true stays vanilla. An unreadable cop native is treated as not a cop (Bryan, Jan 2, 2027, 18:03).
9. I note whether a hideout fight creates a wanted incident and whether its coords match the hideout → failed coords stay vanilla.

## Master switch and menu

10. I leave Corrupt Cops enabled off and rob a store → stars and police as vanilla.
11. I turn it on → the first-enable line appears, and saved rows keep their values after a reload.
12. I turn Gang hideouts off and attack a hideout → vanilla. I turn Criminal businesses off and attack a stash → vanilla.
13. I set Strict, Normal and Loose, and change spillover and grace → Strict ignores spillover; radius 0 means no spillover.
14. I set Feedback to Off, Notice and Phone → Off is silent; Notice uses the game notice on Kerosene 0.15.0 and the corner notice on 0.13.5; Phone uses the text card or drops back if the card is missing.
15. I press Turn Everything Off, then disable the addon, then Insert-reload → held suppression is released and police are vanilla.

## Criminal-location immunity

16. I turn the master switch on and attack a surveyed hideout holder inside the core → no new stars and no dispatch for that crime.
17. I rob the store beside that hideout → vanilla.
18. I attack one of the four flagged fronts → no stars for crimes against that location. I rob an unflagged legit-looking shop → vanilla.
19. I attack a neighbouring till that shares a building with a flagged front → vanilla. Player property and a loose cache inside a front stay vanilla.
20. I fight hideout holders 20 m past the edge within grace → immune on Normal. At 60 m, or after grace expires, or on Strict → vanilla.
21. Position alone, with no identified target → vanilla. Standing inside a verified bound with no listed holder → vanilla. An unverified row → vanilla.
21a. **Bryan's decision (Jan 1, 2027):** I attack a listed gang holder inside that row's verified bounds → no stars for that crime. A wrong faction, a faction of `0x0`, an empty faction list, or the same holder outside the bounds with **Gang members anywhere** off → vanilla. A legit shop hash or interior inside those bounds → vanilla. A civilian or cop there → vanilla. Killing a civilian there → vanilla. At Brooks Boatworks, a Kolt victim 75 m from the centre is inside the 150 m grounds. The s3 raid spilled about 500 m, which is outside grounds and outside the default 40 m spillover.
21b. **Bryan's decision (Jan 1, 2027):** "Yes, attacking listed gang members is star-free anywhere." I attack a listed gang member far from any site, any weapon, lethal or not → no stars. A cop with that gang faction, a civilian killed beside the fight, a mission, a legit robbery hash in the same tick, theft from a non-gang target, or faction `0x0` → vanilla. I turn **Gang members anywhere** off and attack a listed member far from the site → vanilla; the same member inside the zone → no stars.
21c. Session 4 Kingpin: I raid Kingpin Bowling, including rooms other than `0xdbd872aa` → no stars for crimes against the building or its Kolt members. A Place entry whose live robbery or interior is Kingpin does not veto the tick.

## Held stars, Q3, cops

22. I get 2 stars at a store, then fight a hideout → the 2 stars stay and the chase continues; the hideout fight adds none. If attribution fails, the mod stands down and still does not clear the 2 stars.
23. I wound a bystander inside a hideout without killing them → no stars. I kill a bystander there → vanilla for that kill. A later death from that wound → vanilla.
24. I shoot a cop beside a hideout → stars and response as vanilla.
25. I steal an unlisted civilian car inside a hideout → vanilla stars.

## Brawls

26. I punch a civilian on the street without killing them → no stars. I punch until they die → stars at the death.
27. I punch a civilian into traffic and they die → stars. A vanished body before the encounter ends → vanilla.
28. I knock a civilian down and steal their car, or mug them, including after the punches stop while suppression is still held → vanilla for the theft.
29. I punch an on-duty cop → vanilla. I punch an off-duty cop → vanilla only if `copnative=1`; otherwise I record the reading and take it back to Bryan. I punch a shop guard the engine does not mark as law → no stars. **Bryan's decision (Jan 1, 2027):** a non-lethal fist fight with an unknown-role NPC whose cop native reads false → no stars. **Bryan's decision (Jan 2, 2027, 18:03):** "Unreadable cop status should fail open, no stars." If the cop native cannot be read → no stars, unless the role is Cop or GuardLaw.
   Cop-native survey: turn Survey mode on, stand near the ped, press Log this spot. Read the `survey-ped` line `copnative=` value (`1` true, `0` false, `-1` unreadable). Confirm `copnative=1` on an on-duty cop. Record `copnative` on an off-duty cop and on a shop security guard. If an off-duty cop or a guard reads `0`, that ped would be eligible for the brawl rule; take that finding back to Bryan before treating those fights as settled.
   **Session 2 (1 Jan 2027, main a1cfb95):** on-duty cop native confirmed. Log lines 717-720 and 733-736 show `copnative=1` with `rel=0xa49e591c` (= joaat `COP`) and `faction=0x64fe886e`. The same session did not identify an off-duty cop or a shop guard: every other nearby ped read `copnative=0`, and the log never names those roles. Those two readings stay open.
30. I hit a civilian with a bat or knife without killing them → no stars. **Bryan's decision (Jan 2, 2027):** a melee weapon counts as a brawl. I keep hitting until they die → stars. I hit a cop with a bat → vanilla. I throw a grenade or use a gun → vanilla. **Bryan's decision (Jan 2, 2027, 18:02):** if the weapon group cannot be read during a brawl-type attack → no stars. Bryan accepted that an unknown firearm group could slip through under that rule.
31. Out of combat means out of combat with every tracked victim: I keep fighting a second victim → tracking continues.

## Missions and hard rules

32. I play a story mission that gives stars → vanilla. I commit a crime during a scripted random event at a hideout → vanilla.
33. I never see the mod add stars, and it never clears stars I already had.
34. After death, arrest, save/load or Insert reload → immunity is recomputed and nothing stays suppressed.

## Open research unknowns

35. Do robbery-location hashes exist for hideouts and fronts? Online candidates exist for Three Sheets (`0xa6bc8c2f`, Exotic Animals Front), Palmis (`0x74b5f13b`, Cigar Import Front) and 247 Emerald Springs (`0x45bb24f9`, Gas Station Meth Front). The salon front has none.
36. Does the wanted-block native stop stars and dispatch, and does a concurrent civilian or cop crime still form a record?
37. Can a star increase be attributed while already wanted?
38. Do death natives confirm a delayed or indirect kill after a wanted block?
39. Which faction or relationship hashes mark law, off-duty cops and holders?
40. How can a plugin see a scripted random event if mission events do not fire?
41. Do `GET_INTERIOR_LOCATION_AND_NAMEHASH` values equal the joaat of the interior internal names stored as candidates? **Session 2:** no. Brian's Lockup logged interior `0x0a404c49` and room `0xe6bf3105`; the joaat candidate `0xc3555bdb` was wrong. Kingpin Bowling logged interior `0xfc40d6ce` and room `0xdbd872aa`; the joaat candidates `0x6361c9ca` and `0x29039ca5` were wrong. Treat every other joaat interior candidate as unconfirmed and suspect.
42. Session 2 survey `dist=` is not usable. Brian's Lockup logged `dist=7316.7`, equal to the distance from those coords to the origin. Kingpin Bowling logged `dist=9640.4`, which is not the origin distance (`7152.4`). NativeDB and the hash database do not give the `VI_GET_ROBBERY_LOCATION_DATA` field order, so survey now writes `dist=-1`. Brian's Lockup robbery `0x2e12ef97` stays an unconfirmed candidate. Kingpin robbery `0xf30fd614` is a live match key from the session-2 centre survey and the session-4 survey and raid.
43. Session 2 brawl: master switch on, victims logged `reason=non-lethal brawl` with faction `0x2836dad`, and every tick also logged a Place entry at the player coords with `faction=0x0` and `reason=no data-file match for the identified target`. That entry vetoed the brawl. After the fix, the same pattern must give no stars. A real unmatched crime in the same tick must still be vanilla.
44. Session 5 Kolt Stash House: gang targets labelled `stash_house`, unknown Place keys inside the grounds, no stars.
45. Session 6 street brawl near `(-6577, 3905)` at 17:53-17:54: civilian `0x2836dad` brawl, no stars. A death, gun, theft with a robbery hash, or cop in the same fight → vanilla. **Accepted gap:** a keyless damaged car during that held brawl can stay immune. Bryan accepted at 14:55 that a mugging or car theft during an outdoor brawl can go unpunished. The 18:02 fail-open rule covers the same case, because a bump and a steal look the same when the car has no robbery or interior key.
46. Loot check. Survey mode on. Knock a civilian out without killing them, Log this spot, loot the body. Record `survey-ped` `knocked=` and `dead=`, whether stars rose, and every debug crime line on that tick. Repeat on a dead civilian. **What the logs showed:** s5.log and s6.log never show a loot crime. `_FIND_ENTITY_LOOTING_PED` is listing-guess and the return type disagrees across tables, so a miss does not prove there is no loot. `WAS_PED_KNOCKED_OUT` is unnamed in native-db and untested in this game. **Bryan's decision (Jan 2, 2027, 18:02):** if unconscious loot and corpse loot cannot be told apart, or the alive/dead state cannot be read, allow looting on a non-cop. A known corpse stays vanilla. A cop stays vanilla. Loot immunity follows **Brawls don't draw stars**. With that toggle off, looting stays vanilla.
47. Presence probe, read-only. Turn **Corrupt Cops enabled**, **Debug overlay** and **Presence log** on. Walk to a street, then a gang site. Look in `ViceHook.log` for `presence t=` lines, including `rel 0x...` counts and `seq=`. Out of combat, a still scene should not write a new line every 2 s; a 10 s heartbeat is allowed. Punch someone or gain a star: a line at once, then 1 s cadence while combat, wanted, or a hostile nearby ped lasts. A wanted change writes `wanted from=a to=b t=... seq=...` on the same millisecond clock. Kill or knock out nearby peds: each transition writes `presence-death ... seq=...`, then `presence-body faction=0x... rel=0x... readable=0/1 age=Ns` once a second until despawn. After the last death or knockout, 1 s logging on change continues for 60 s, including `presence-despawn` if a body vanishes. Dead bodies should still count, with faction if the pool still returns them. Civilians, including `0x2836dad`, are in `civ=`. Cops are in `cop=`, even with a gang faction. The player is not in `total=`. Rob a legit shop: `presence-event kind=robbery|alarm` with the live keys and `match=none` if no row matches. Repeat one hideout fight and one cop punch with Presence log off: stars must match the probe-on run. Turn Debug overlay off: presence lines stop.
48. Zero-key learned guard. Master switch and Debug overlay on. Cause a Place tick with robbery `0x0` and interior `0x0` inside a criminal bound. The log must not contain `learned robbery=0x0 interior=0x0`. `python3 tools/import_survey_log.py ViceHook.log --promote-learned` must reject that line with a reason if an old log still has it.
49. Inverted default. Master switch on. Kill a street civilian → no stars. Punch a cop → stars. Rob a known legit shop → stars. Start a mission → vanilla. Master switch off → vanilla.
50. Presence lock. Arrive at Hog Stars or San4San. If listed-gang humans are at least 50% of humans within 50 m and there are at least 3 gang peds, the log writes `lock formed id= centre= radius= gang= humans= pct= faction=` and the notice "Gang territory: cops won't respond" follows Feedback. Birds and other animals are not in `humans=`. `0xe884f9b9` counts as civ. A cop or legit key inside the lock still brings stars. The lock is gone after Insert reload.
51. Jump clear. After a teleport or a jump of more than 200 m, a stale robbery hash from the previous site must not write `learned ... row=` for the new row.
52. Wanted log. With Debug overlay off, a wanted change still writes `wanted from= to= t=`. Holding stars writes `stars-blocked reason=held`.
