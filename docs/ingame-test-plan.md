# Corrupt Cops: in-game test plan (Phase 1)

Nothing here is run until Bryan says the game may be opened. Each step is "I do X → Y must happen". Passing the fake-game tests does not prove the real game obeys.

## Saves, install and rollback

1. Before any install, I back up the current saves and note the playthrough slot → Bryan's playthrough is not the test save.
2. I use a dedicated test save slot only, and I do not save over the playthrough → a bad session can be thrown away.
3. I install only after Bryan's OK, with `install.ps1` → an existing `CorruptCops.asi` and `locations.json` are each copied to a `.before-*` backup first.
4. To uninstall, I delete `CorruptCops.asi` and `locations.json`, restore the `.before-*` backups if they exist, and reload or restart → police and wanted stars behave as vanilla, with the mod gone.

## Setup and calibration spot-check

5. I start offline story mode on the test save, and open F4 > Addons > Corrupt Cops → the master switch is off, and police behave as vanilla.
6. I turn on Debug overlay, walk to a convenience store, a hideout, a flagged front and a player garage → the log next to the usual ViceHook log records robbery-location hash, interior name hash, room key, coords, faction and the vanilla decision.
7. I do a calibration spot-check at six spread-out places. At each place I stand still and log coords, interior name hash, room key and robbery-location hash. A place **passes** only when both of these hold:
   - the logged coords are within **5.0 m** of that row's stored centre, except at M7 Compound and Weed Grow (see below);
   - every non-zero logged interior hash equals one of that row's `candidate_keys.interior_name_hash` values, and a non-zero logged robbery hash equals that row's candidate robbery hash when the row has one.
   Places and stored centres:
   - Brian's Lockup: centre `-3255.8, -6552.6, 3.2`; pass if logged coords are within 5.0 m and the interior hash is `0xc3555bdb` when an interior is reported.
   - Kingpin Bowling: centre `-6388.35, 3216.22, 5.6`; pass if logged coords are within 5.0 m and the interior hash is `0x6361c9ca` when an interior is reported.
   - Watson Bay Safehouse: centre `-4576.41, -2931.78, 8.0`; pass if logged coords are within 5.0 m and the interior hash is `0x0ad56dd7` when an interior is reported.
   - Vespucci Mansion: centre `489.2, 1212.5, 3.0`; pass if logged coords are within 5.0 m and the interior hash is `0xfda5e91c` when an interior is reported.
   - M7 Compound: LeonidaPedia centre `-2491.49, -3372.64, 9.0`; GTAVIMap point `-2482.5, -3408.0, 12.5`. Pass if logged coords are within 5.0 m of **either** point. Record which source was right (`LeonidaPedia`, `GTAVIMap`, or `neither`). Candidate interiors: `0x64e1e720`, `0x8ff8b625`.
   - Weed Grow: LeonidaPedia centre `-1360.16, 7115.22, 32.24`; GTAVIMap point `-1383.7, 7131.3, 39.3`. Pass if logged coords are within 5.0 m of **either** point. Record which source was right. Candidate interior: `0x5283de9d`.
   A spot-checked row whose logged robbery-location or interior hash matches a candidate may become `verification: "verified"` after `python3 tools/import_survey_log.py ViceHook.log --apply`. The importer promotes live match keys only when a logged robbery-location or interior hash equals one of that row's candidates. A room key alone never promotes.
   **Bryan's decision (relayed Jan 1, 2027):** "If the spot-check passes, trust the other 39 locations in bulk." Only when **every** spot-checked place passes its numeric threshold, one explicit bulk step marks the remaining criminal rows `verified` for coordinates and bounds only: `python3 tools/import_survey_log.py ViceHook.log --bulk-verify-bounds --apply`. Candidate hashes stay candidates and are not copied into live `match` keys until the log actually sees them. The bulk flag refuses unless every spot-check row in the log passed. Dry-run stays the default.
   Bounds alone never grant immunity. They only narrow a match tied to an identified target. A bulk-verified row with no live hashes still cannot grant immunity by position alone.
   **If any spot-check fails:** no bulk accept at all. I record the place, logged coords, hashes, distance to each stored point, and which check failed. That row stays `unverified`. The remaining rows stay unverified. If `--apply` already wrote the file, I restore `locations.json` from the timestamped `.before-import-survey-log-*` backup, reload the mod, and confirm police are vanilla.
   After a passing M7 Compound or Weed Grow check, I tighten that row's grounds radius to 35 m.
   The loader ignores live match hashes and bounds unless `verification` is `verified`. `python3 tools/import_survey_log.py ViceHook.log` proposes updates and writes nothing unless `--apply` is given. A later load accepts the file; a bad file stays vanilla and is logged. Candidate keys never grant immunity.
8. I record relationship groups and factions of clerks, gang holders, on-duty cops, off-duty cops and shop guards → unknown roles stay vanilla until those hashes are known.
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
21. Position alone, with no identified target → vanilla. Standing inside a pre-filled or bulk-verified bound with no live match key, or at an unverified row → vanilla.

## Held stars, Q3, cops

22. I get 2 stars at a store, then fight a hideout → the 2 stars stay and the chase continues; the hideout fight adds none. If attribution fails, the mod stands down and still does not clear the 2 stars.
23. I wound a bystander inside a hideout without killing them → no stars. I kill a bystander there → vanilla for that kill. A later death from that wound → vanilla.
24. I shoot a cop beside a hideout → stars and response as vanilla.
25. I steal an unlisted civilian car inside a hideout → vanilla stars.

## Brawls

26. I punch a civilian on the street without killing them → no stars. I punch until they die → stars at the death.
27. I punch a civilian into traffic and they die → stars. A vanished body before the encounter ends → vanilla.
28. I knock a civilian down and steal their car, or mug them, including after the punches stop while suppression is still held → vanilla for the theft.
29. I punch a cop or an off-duty cop → vanilla. I punch a shop guard the engine does not mark as law → no stars. Unknown role → vanilla.
30. I hit a civilian with a bat or knife → vanilla.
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
41. Do `GET_INTERIOR_LOCATION_AND_NAMEHASH` values equal the joaat of the interior internal names stored as candidates?
