# Corrupt Cops: in-game test plan (Phase 1)

Nothing here is run until Bryan says the game may be opened. Each step is "I do X → Y must happen". Passing the fake-game tests does not prove the real game obeys.

## Saves, install and rollback

1. Before any install, I back up the current saves and note the playthrough slot → Bryan's playthrough is not the test save.
2. I use a dedicated test save slot only, and I do not save over the playthrough → a bad session can be thrown away.
3. I install only after Bryan's OK, with `install.ps1` → an existing `CorruptCops.asi` and `locations.json` are each copied to a `.before-*` backup first.
4. To uninstall, I delete `CorruptCops.asi` and `locations.json`, restore the `.before-*` backups if they exist, and reload or restart → police and wanted stars behave as vanilla, with the mod gone.

## Setup and survey

5. I start offline story mode on the test save, and open F4 > Addons > Corrupt Cops → the master switch is off, and police behave as vanilla.
6. I turn on Debug overlay, walk to a convenience store, a hideout, a flagged front and a player garage → the log next to the usual ViceHook log records robbery-location hash, interior name hash, room key, coords, faction and the vanilla decision.
7. I stand in each surveyed place and write those hashes and a core/grounds volume into `locations.json` → a later load accepts the file; a bad file stays vanilla and is logged.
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
21. Position alone, with no identified target → vanilla.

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

35. Do robbery-location hashes exist for hideouts and fronts?
36. Does the wanted-block native stop stars and dispatch, and does a concurrent civilian or cop crime still form a record?
37. Can a star increase be attributed while already wanted?
38. Do death natives confirm a delayed or indirect kill after a wanted block?
39. Which faction or relationship hashes mark law, off-duty cops and holders?
40. How can a plugin see a scripted random event if mission events do not fire?
