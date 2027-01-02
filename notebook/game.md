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
- 1 Jan 2027, seed `data/locations.json` plus the cited `places.csv` shop points (2D; that file has no z): no two criminal grounds spheres overlap. Legit and public seed rows have no centres. places.csv points that fall inside a criminal grounds radius are the four flagged fronts on their own shops, plus biker_hideout/The Thirsty Wolf (16.2 m), janjaks_garage/Chez Lovelie (22.0 m), southside_trap_house/Xero Car Wash (22.2 m), ocean_beach_lab/Gabriel Wexler (23.8 m), illegal_goods_store/ATM (33.1 m) and m7_compound/Maximo Grill (67.7 m, inside the kept 75 m). Those non-front hits sit inside the 25 m core or rest on integer map points, so the criminal radii were not tightened from that check. Level: probable.
- M7 Compound: LeonidaPedia centre to GTAVIMap is 36.65 m in 3D. Compound grounds are now 62 m from the junkyard trigger volume and cover that point. Weed Grow: 29.37 m in 3D; grounds are now 45 m from the weed-grow trigger volume and cover that point. Level: probable.
- s3.log, 1 Jan 2027, main a1cfb95, Brooks Boatworks raid 14:38-14:51: six survey-ped lines show faction `0x15ec0179` and rel `0xcc7d7358`. `0x15ec0179` is joaat `koltandassociates`. Closest Kolt crime reading is 9.7 m from centre `-6555.95, 4333.89`. Only one survey line was written, 63.8 m from the centre, so this is not a survey spot-check. The fight spilled to about 495 m. Level: tested in the game.
- After compound resizing, the only criminal grounds overlap in the seed is Brooks Boatworks and Stash House, both Kolt `0x15ec0179`, centres 197.4 m apart, radii 100 m. Same-faction overlap uses nearest centre. No two compounds with different factions overlap. Level: probable.
- Session 2: joaat-of-interior-name is not the interior hash the game returns. Other joaat interior candidates stay unconfirmed and suspect. Level: tested in the game.
- Session 4, s4.log, 1 Jan 2027, main 6046b34: Kingpin Bowling interior `0xfc40d6ce` used rooms `0xdbd872aa`, `0xd493c0c6`, `0x3793af26`, `0x4e12ae10`, `0x801717ce` and `0xb243d19e`. Robbery `0xf30fd614` logged at the 16:11 survey (line 813) and through the 16:13-16:15 raid. Level: tested in the game.
- Session 4: 42 debug lines from 16:06:35 to 16:07:02 logged `decision=immune reason=non-lethal brawl`. The cleaned log shows the first-enable notice at line 391 and does not show a later brawl notice. Level: tested in the game.
- Session 5, s5.log, 1 Jan 2027, main 548cbe2: Kolt Stash House raid. 712 CorruptCops debug lines with faction `0x15ec0179` and `target is criminal-owned`, all labelled `match=june_warehouse`. Tick 17:41:43.691 Place at `-6360.6,4325.7,13.0` is 4.5 m from stash_house centre `-6359.2,4321.4,13.3`. Robbery `0x9df37065` interior `0xa895cc2` rooms `0xb8e32e74`, `0xd565a9e0`, `0x83a08c59`, `0xe07309c7`. Interior `0x4b5c124f` room `0x59a64a27` logged 13 times; 7 of those at Janjak's Garage grounds, 6 at about `-6577,3905` outside every criminal bound. Log copy ends 17:50:38 at `-6576.6,3889.0`. No 17:53-17:54 ticks and no debug faction `0x2836dad` in this copy. Level: tested in the game.
- s5.log: `0x77fb9d19` is joaat `junkies`. Survey-ped lines show it as `rel=0x77fb9d19` with `faction=0x0`; crime debug then shows `faction=0x77fb9d19` because `pedFaction` falls back to the relationship group. `0x2173d1bc` is not in map_businesses.csv or the hash database. Those peds stood about 31 m from Cigar Import Front, whose listed faction is `0xef3446d8`. Neither hash looks like a gang missing from the union. Level: probable.
- Session 6, s6.log, 1 Jan 2027: covers the 17:53-17:54 street brawl. First `0x2836dad` brawl line is 17:52:24 at `-6637.0,3905.5`. 17:52 logged 15 immune and 20 vanilla civilian brawl lines. 17:53-17:54 logged 195 civilian `0x2836dad` `non-lethal brawl` lines, all stamped vanilla, with 0 immune ticks. Whole s6 has 355 civilian brawl lines (140 immune, 215 vanilla). Last 400 decision lines run 17:53:46 to 17:58:58 and do not match the earlier claimed 216 / 15 / 87 counts. Interior `0x4b5c124f` room `0x59a64a27` still appears 13 times, 6 of them at 17:49 near `-6577,3905`, none during 17:53-17:54. Level: tested in the game.
- `WEAPON::GET_WEAPONTYPE_GROUP` `0xAE6600DA1235EB35` is in ViceHook natives as corroborated and in the hash-database natives table. gta6-native-db lists the same id unnamed. Group hashes `GROUP_UNARMED` `0xa00fc1e4` and `GROUP_MELEE` `0xd49321d4` are joaat of community names. Not run in this game. Level: probable.
- s5.log and s6.log never show a loot, search or knocked-out crime line. `_FIND_ENTITY_LOOTING_PED` return type disagrees between ViceHook (Entity) and gta6-native-db (VEC). The logs cannot tell unconscious loot from corpse loot. Level: discarded as a proven loot signal.
- Bryan reported on 2 Jan 2027 that a star event at about `(-470, 1237)` interior `0xad6f1f3` was 390 m or more from any stored row. Level: probable. Not rechecked in this session.
- First in-game look, 1 Jan 2027, Corrupt Cops 0.2.0 on VODKA: the mod loaded (82 rows, all unverified). Debug overlay with the master switch off wrote no `[CorruptCops] debug` lines, because debug lines only fire for classified crimes and `Policy::tick` returns at once while the master switch is off. Idle cost was about 5.1 ms per frame. Level: tested in the game.
- Kerosene's Brian's Lockup teleport target was (-3256.8, -6557.1), 4.6 m from the stored centre (-3255.8, -6552.6). Ground z 5.5 was a roof; the player ended at street level (-3251.5, -6553.4, 2.5). Teleport targets may land on roofs. Level: tested in the game.
- Bryan's map-marker waypoint at Kingpin Bowling logged (-6388.3, 3216.2) against the stored centre (-6388.35, 3216.22). That confirms Kingpin's coordinates from the game's own blip. It does not mark the row verified. Level: tested in the game.
