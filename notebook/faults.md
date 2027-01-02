# Faults seen and their cause

| What you see | Cause | Fix |
|---|---|---|
| The mod's page registers but doesn't show in Kerosene | It was a ViceHook page (`menuPageAdd`) | Export `kerosene_addon_info` and `kerosene_addon_init` |
| One of the mod's keys triggers something else | F1 to F12 are taken on VODKA with Kerosene | A free letter, requested with `register_hotkey` |
| `console ...` answers "not run: no script ran it within 10 s" | The game is on the title screen or paused | `pad CONNECT` and `pad A`, and wait for the save to load |
| A character stands instead of sitting | The order was given in the frame it was created | Repeat every 250 ms, 3 s at most, checking |
| A character appears in the air | It was created before the ground loaded | Wait for the collision to load |
| The mod thinks a character was hit when nobody touched it | Its health dropped by itself about 7 s after creation | Look at who did the damage, not only at the health |
| A punch doesn't count | Another mod brings the damage to 0 | Don't require a drop in health |
| A street brawl still gives stars | Session 2: a Place entry at the player coords, faction `0x0`, robbery `0x0`, vetoed the brawl. The robber-component native reports that the component exists, not that a robbery is under way | Ignore that evidence-free Place entry only while a brawl is held. A theft with a robbery hash, a weapon, a death or a real ped target still forces vanilla |
| A Kingpin raid still gives stars | Session 4, s4.log: gang targets resolved to Kingpin, but the same tick had a Place entry with robbery `0xf30fd614` and interior `0xfc40d6ce`. The robbery hash was not a live key, so one Place was `target not identified`. Rooms other than `0xdbd872aa` also missed the interior match | Promote the Kingpin robbery hash. Non-front rows match a live interior without the room key. A Place whose live robbery or interior hits a criminal row stays identified |
| The immunity notice shows over and over | `showFeedback` called `clearNotice()`, and the next immune tick set `notice_` again because it only checked `if (!notice_)`. Session 4 brawl was immune on every debug tick from 16:06:35.707 to 16:07:02.262. The cleaned s4.log kept addon echo out, so the repeated `No units dispatched` lines are not in that file | Latch the notice for the encounter, and keep a 60 s cooldown per feedback kind. Do not change the immunity decision |
| A Kolt Stash House raid still gives stars | Session 5, s5.log: gang targets resolved, but labelled `match=june_warehouse` about 776 m away. The same tick had a Place with robbery `0x9df37065` and interior `0xa895cc2` that matched no live key, so one Place was `no data-file match` and another `target not identified` | Label the nearest same-faction row. If a Place's robbery and interior match no row and the Place is inside a verified non-front criminal row's grounds, resolve it to that row |
| Looting a knocked-out ped cannot be told from a corpse loot | s5.log and s6.log have no loot, search or knocked-out crime line. `_FIND_ENTITY_LOOTING_PED` is unnamed in gta6-native-db and listing-guess in the hash database; ViceHook types the return as Entity, native-db as VEC. `WAS_PED_KNOCKED_OUT` is unnamed there and untested in this project. | Bryan 18:02: if they cannot be told apart, or the state cannot be read, allow looting on a non-cop. A known corpse stays vanilla. Survey logs `knocked=` and `dead=` |
| The mod reacts to clicks in another window | `getMouseState` reads the mouse even when the game isn't in front | Check that the game has the focus |
| Test characters that won't go away | They are mission entities | Kerosene's clear-area option |
| Progress is lost when the mod is turned off halfway | The cleanup didn't save | Save inside the cleanup function |
| The weapon hangs loose in the hand | A gesture opened the fingers | No gestures with a weapon |
