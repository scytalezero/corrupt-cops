# Facts about the game and the environment

Tested in the game on VODKA, December 2026, unless noted.

- Before a save has loaded, scripts don't run: the console only answers `pad` and `key`.
- `console key` reaches the plugins (Kerosene included) but not the game. `console pad` reaches both.
- Each `pad` command replaces the whole pad. 5000 ms at most per command.
- `console pad LY=1 4000` walks about 5.5 m. `console pad RX=1 900` turns the camera about 150 degrees.
- Punching through the console: `pad LY=1 600` and right away `pad RT 100`. Standing still it doesn't punch. `pad LT` aims and can draw the weapon.
- The console's `$n` results are kept between calls.
- Spawned characters disappear when the game is closed without saving. Those made with `console spawn` don't go away with
  distance: remove them with Kerosene's clear-area option in its World page.
- If the player dies, they reappear a few seconds later somewhere else.
- The game autosaves about once a minute.
- A model's key is MurmurHash3 x64_128 (seed 0, low 64 bits) of its lower-case name: `tools/model_key.py <name>`.
- Holding aim next to a pedestrian shows the greet and antagonize prompts; after a punch nearby they change to calm and
  provoke.
- Kerosene remembers the page and row where it was closed. The order of the addons can change after a `reload`.
- Through the console some fast menu presses get lost: leave 0.6 s between them.
- `console frameshot` doesn't work on VODKA. `overlayshot` captures menus and notices, not the subtitles or the game. For
  the whole game use `tools/capture_game.ps1`, which brings the game to the front.
- An installed fighting mod can bring the damage of the first punches down to 0.
- On a 5.1 output the game sends dialogue to the centre speaker, and `audioPlayAt` doesn't: a voice of your own sounds
  closer than the game's.
- A new character's health can also drop in the very frame it is created (150 to 129 was seen), not only after 7 s.
- Online game-file maps (LeonidaPedia map layers and GTAVIMap native data, build 1.0.2.1) publish world x/y/z metres for the 45 criminal places in `data/locations.json`. LeonidaPedia and GTAVIMap agree on 36 of 40 compound and front rows; they disagree on M7 Compound (36.5 m), Weed Grow (28.5 m), Ocean Beach Lab (9.8 m) and Hog Stars Garage (5.5 m). Interior joaat values and the three front robbery hashes are candidates only.
- Session 2, 1 Jan 2027, main a1cfb95: Brian's Lockup logged coords `-3255.8,-6552.4,2.9` against centre `-3255.8,-6552.6,3.2` (0.36 m in 3D). Kingpin Bowling logged `-6388.4,3216.4,5.1` against `-6388.35,3216.22,5.6` (0.53 m in 3D). Both pass the 5.0 m rule. Level: tested in the game.
- Session 2: joaat-of-interior-name is not the interior hash the game returns. Other joaat interior candidates stay unconfirmed and suspect. Level: tested in the game.
- First in-game look, 1 Jan 2027, Corrupt Cops 0.2.0 on VODKA: the mod loaded (82 rows, all unverified). Debug overlay with the master switch off wrote no `[CorruptCops] debug` lines, because debug lines only fire for classified crimes and `Policy::tick` returns at once while the master switch is off. Idle cost was about 5.1 ms per frame. Level: tested in the game.
- Kerosene's Brian's Lockup teleport target was (-3256.8, -6557.1), 4.6 m from the stored centre (-3255.8, -6552.6). Ground z 5.5 was a roof; the player ended at street level (-3251.5, -6553.4, 2.5). Teleport targets may land on roofs. Level: tested in the game.
- Bryan's map-marker waypoint at Kingpin Bowling logged (-6388.3, 3216.2) against the stored centre (-6388.35, 3216.22). That confirms Kingpin's coordinates from the game's own blip. It does not mark the row verified. Level: tested in the game.
