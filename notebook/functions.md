# Tested functions

`me` is the player's character in the console. G = tested in the game. P = probable. X = discarded.

## Player and entities
| Function | What was checked | Level |
|---|---|---|
| `PLAYER::PLAYER_PED_ID()` | The character the player controls | G |
| `ENTITY::GET_ENTITY_COORDS(ped, FALSE)` | Position | G |
| `ENTITY::SET_ENTITY_COORDS(ped, x y z, false, false, false, false, 0)` | Takes it to the point. The fall can cost health. A ped sitting in a scenario loses the scenario | G |
| `ENTITY::GET_ENTITY_HEADING` / `SET_ENTITY_HEADING(ped, heading)` | In radians. The camera doesn't follow. Forward is (-sin h, cos h) | G |
| `ENTITY::GET_ENTITY_HEALTH(ped)`, `GET_ENTITY_MAX_HEALTH(ped, FALSE)` | Not GTA V's scale: 130 at most for the player, 150 for a pedestrian | G |
| `ENTITY::SET_ENTITY_HEALTH(ped, health, Entity{}, FALSE, FALSE)` | Sets the health | G |
| `ENTITY::DOES_ENTITY_EXIST`, `IS_ENTITY_VISIBLE`, `GET_ENTITY_MODEL` | What the name says | G |
| `ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&ped))` | Takes a **pointer**. Don't call it from the console | P |
| `ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&ped)` | Also a pointer. Releases it without a fault | P |
| `ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY` | Better than watching for a drop in health, which can happen by itself. Clear with `CLEAR_ENTITY_LAST_DAMAGE_ENTITY` | P |
| `HAS_COLLISION_LOADED_AROUND_POSITION(pos)` | Wait until it is true for 1 s before creating someone far away: otherwise they stay in the air | G |

## Spawning (SDK)
| Function | What was checked | Level |
|---|---|---|
| `spawnPed(key, ...)` | Creates the character in about 0.2 s | G |
| `spawnObject(key, pos, &obj)` | Waits a few frames: only from the script loop. A cup `0x0694ACCDBCE5DD69` placed at ground level stays upright | G |
| `giveWeapon(ped, 0x98E79C22)` + `SET_CURRENT_PED_WEAPON(ped, key, TRUE, 0, FALSE, FALSE, 0)` | Kitchen knife in the hand. Fists: `0x5595784F` | G |
| `worldGetAll(VH_WORLD_PEDS, list, cap)` | Every character. Filter by distance yourself | G |
| `PED::GET_PED_NEARBY_PEDS` | Gave nothing useful | X |
| `worldGetNear(VH_WORLD_PEDS, &pos, radius, list, cap)` | The nearest first. In the SDK since 0.32; the filter by distance is done for you | P |

## Orders to characters
| Function | What was checked | Level |
|---|---|---|
| `TASK::TASK_WANDER_STANDARD(ped, 10.0, 10)` | Walks around by itself | G |
| `TASK::TASK_GO_TO_ENTITY(ped, target, -1, 2.0, 1.0)` | Walks there and stops 2 m away. Duration, distance, speed | G |
| `TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(ped, who, 0,-2,0, 1.0, -1, 2.0, TRUE, FALSE, FALSE, FALSE, FALSE)` | Follows 2 m behind | G |
| `TASK::TASK_TURN_PED_TO_FACE_ENTITY(ped, other, -1, 0.0, 0.0, 0.0)` | Faces the other with the whole body and keeps turning as it moves | G |
| `TASK::TASK_COMBAT_PED(ped, target, 0, 0, 0, 0)` | Attacks. With a knife it takes 35 per hit: kills the player in about 6 s | G |
| `PED::IS_PED_IN_COMBAT(ped, target)`, `IS_PED_IN_MELEE_COMBAT(ped)` | True during the fight | G |
| `TASK::CLEAR_PED_TASKS(ped, TRUE, TRUE)` | Stops whatever it is doing. On a sitting ped, followed by `TASK_GO_TO_ENTITY`, it stands up with its animation | G |
| `TASK::TASK_START_SCENARIO_IN_PLACE_HASH(ped, 0x007211B5, -1, TRUE, 0, heading, FALSE)` | Sits with the back against the wall. Right after creation it is sometimes not accepted: repeat until `PED_HAS_USE_SCENARIO_TASK(ped)` is true | G |
| `PED::IS_PED_USING_ANY_SCENARIO` | False even when sitting. Use `IS_PED_USING_SCENARIO_HASH` | X |
| `TASK::_0x794E332BFAC1C285` to look with the head only | Twists the body | X |
| `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE)` | Doesn't react by itself, but the game's greet and antagonize prompts turn grey | G |

## Face, gestures and camera
| Function | What was checked | Level |
|---|---|---|
| Clips in `gameplay@gestures@amb@male@common@standing` | Seen on other characters. Not with a weapon in the hand | G |
| `PED::PLAY_FACIAL_ANIM(ped, joaat(clip), joaat(dict))` | Dictionary `face@face_human@gen_male@moods@layering`; `gm_talking_02_m` moves the mouth. Order: clip, dictionary | G |
| `CAM::GET_GAMEPLAY_CAM_ROT(2)`, `GET_GAMEPLAY_CAM_COORD()` | Radians (pitch, 0, heading) and position | G |
| `CREATE_CAMERA_WITH_PARAMS`, `POINT_CAM_AT_ENTITY`, `SET_CAM_ACTIVE`, `RENDER_SCRIPT_CAMS` | Your own camera. Remove it with `RENDER_SCRIPT_CAMS` set to false and `DESTROY_CAM` | G |

## Screen, sound and pad
| Function | What was checked | Level |
|---|---|---|
| `showNotification(text)` and Kerosene's `notify` | Notice in the corner | G |
| `hudSubtitle(text, ms)` / `hudSubtitleClear` | The game's subtitle, accents included | G |
| `drawRect` + `drawText` | Your own drawing. A wide text spills over its background: measure it | G |
| `hudPromptFor` | Returns an id, but isn't visible while the game shows its greet and antagonize prompts | X |
| `textLabelSet` / `textLabelClear` | Changes the game's texts. Greet `0x914B67CF`, antagonize `0x395900D7`. Always give them back | G |
| `audioPlayAt(L"path.wav", pos, range, volume, FALSE)` | Fades with distance. Doesn't split left and right, and on 5.1 doesn't use the centre speaker | G |
| `audioPlaying(id)` | 1 while it sounds: good for chaining lines | G |
| `getPadState` | Reads the pad, including the console's `pad` | G |

## Police
| Function | What was checked | Level |
|---|---|---|
| `PLAYER::GET_PLAYER_WANTED_LEVEL(ped)`, `CLEAR_PLAYER_WANTED_LEVEL(ped)` | They take the character, not a player number | G |
| `PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(ped, 1)` | Raises the wanted level at once | G |

## Tables only (1 Jan 2027, not run in the game)
| Function | What was checked | Level |
|---|---|---|
| `PATHFIND::VI_GET_PROPERTY_OWNERS(property)` | NativeDB/`native-names.json`: character name hashes of a property's owners, or 0 if the property is not in the owned-property table. Scripts compare with `VI_GET_PLAYER_CHARACTER_HASH`. Not a gang/legit flag. | P |
| `PED::IS_PED_DEAD_OR_DYING`, `GET_PED_SOURCE_OF_DEATH`, `GET_PED_CAUSE_OF_DEATH` | Named in NativeDB as `corroborated`. Not run in this project. | P |
| `GET_PED_TYPE` / `PED_TYPE_COP` / `IS_PED_A_COP` | No named native in this build's table. | P |
| `_0xCC532654BF7AE433` | 1 Jan 2027, session 2 on VODKA: survey-ped lines 717-720 and 733-736 read `copnative=1` on nearby cops, with `rel=0xa49e591c` (= joaat `COP`) and `faction=0x64fe886e`. A true answer is law. Off-duty cop and shop guard were not identified in that log. | tested in the game |
| `VI_DOES_PED_HAVE_ROBBER_COMPONENT` | NativeDB: true when the ped has the robber component; it does not say the component is switched on. Session 2: with the master switch on, every enabled tick added a Place crime at the player coords with robbery `0x0` (log lines 1032 and 1038-1039). That matches this native returning true while `VI_GET_ROBBERY_LOCATION_OF_PED(..., TRUE)` returned 0. | tested in the game |
| `VI_GET_ROBBERY_LOCATION_DATA` | Session 2: reading the first three floats as a position gave `dist=7316.7` at Brian's Lockup (the origin distance) and `dist=9640.4` at Kingpin Bowling (not the origin distance). NativeDB says the native copies position, id and state, but not the field order. Layout discarded until a later session logs the raw struct. | discarded |
| `GET_INTERIOR_LOCATION_AND_NAMEHASH` | Session 2: Brian's Lockup interior `0x0a404c49`, room `0xe6bf3105`. Kingpin Bowling interior `0xfc40d6ce`, room `0xdbd872aa`. These are not the joaat of the candidate interior names. Session 4: the same Kingpin interior also logged rooms `0xd493c0c6`, `0x3793af26`, `0x4e12ae10`, `0x801717ce` and `0xb243d19e`. | tested in the game |
| `PED::VI_GET_GUARD_PED_STATE`, `VI_GET_GUARD_PED_BEHAVIOUR` | Guard component state/behaviour. A default behaviour comes back when the ped has no guard data. Not a law flag. | P |
| Phase 1 loader and policy | 1 Jan 2027, fake-game: missing/bad `locations.json` stays vanilla; a null matcher never matches; malformed `illegal_operation` counts as false; `true` without a reason is rejected. | tested in the made-up game |
| Unknown Place inside criminal bounds | 2 Jan 2027, fake-game: a Place whose robbery and interior match no row, inside a verified non-front criminal row, is immune and logs `learned ...` once. Outside those bounds, or at a front covered by a neighbour, it stays vanilla. A known legit key still wins. | tested in the made-up game |
| Weapon group for brawls | 2 Jan 2027, fake-game: `GET_WEAPONTYPE_GROUP` maps fists to unarmed, bat/knife to melee, pistol to gun, throwable to other, unknown group to immune under Bryan's 18:02 fail-open. Melee non-lethal civilian hits are immune; melee kills, cops, throwables and known guns stay vanilla. Bryan accepted that an unknown firearm group could slip through. Not run in the real game. | tested in the made-up game |
| Body loot | 2 Jan 2027: s5.log and s6.log never show a loot or search crime. `_FIND_ENTITY_LOOTING_PED` `0x3197B0F710D26128` is unnamed; return type disagrees between ViceHook (Entity) and gta6-native-db (VEC). `WAS_PED_KNOCKED_OUT` `0x153112DE9E89808C` is in the SDK and unnamed in native-db. Not enough to tell unconscious loot from corpse loot. Bryan 18:02: if they cannot be told apart, or the state cannot be read, allow looting on a non-cop. Fake-game: knocked-out loot immune, known corpse vanilla, unreadable state immune, cop vanilla. | tested in the made-up game |
| Unreadable cop native | 2 Jan 2027: Bryan 18:03, unreadable cop status fails open. Fake-game: `unreadcop` brawl is immune. `unreadlaw` keeps the Cop role and stays vanilla. A native that reads true stays vanilla. | tested in the made-up game |
| Wanted block in the fake game | 1 Jan 2027: `VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT` is simulated so a blocked crime does not raise stars. Not run in the real game. | tested in the made-up game |
| Survey reads | 1 Jan 2027, fake-game: survey mode with the master switch off writes `debug robbery=... reason=survey` and does not call wanted-block or clear-wanted natives. `VI_GET_ROBBERY_LOCATION_NEAR_COORDS` and `VI_GET_ROBBERY_LOCATION_DATA` are inferred names; the fake game returns the placed robbery hash and the player coords as the location position. | tested in the made-up game |
| Survey ground probe | 1 Jan 2027, fake-game: a high probe can hit a roof at z 5.5 while a lower probe hits street z 2.5; survey teleport keeps the street hit. Not run in the real game. | tested in the made-up game |
| Presence probe reads | 2 Jan 2027, fake-game: the probe classifies with `_IS_PED_A_COP`, Cop/GuardLaw law hashes, faction union, `0x2836dad`/`0x0` as civ, and other nonzero factions as otherfaction. `pedFaction` still falls back to the relationship group. Dead peds stay in `worldGetNear` in the fake game and keep their faction. `WAS_PED_KNOCKED_OUT` is corroborated in ViceHook and untested here. Combat cadence uses wanted, melee/combat, and relationship 4/5. Wanted changes, body age lines, relationship counts, and robbery/alarm events are logged read-only. Robbery hooks: `VI_GET_ROBBERY_LOCATION_OF_PED` and `VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE`. Not run in the real game. | tested in the made-up game |
| All-zero learned keys | 2 Jan 2027: a learned line with robbery `0x0` and interior `0x0` is not written and is not a sighting. Room-only is treated the same, matching the existing rule that a room key alone does not promote. Fake-game and importer tests cover it. | tested in the made-up game |
| `PED::IS_PED_HUMAN` `0x566D8862467FF9E2` | ViceHook natives table and `nativedb/natives-1794606036.json`: corroborated, args entity, returns bool. gta6-native-db in the research pack has no `IS_PED_HUMAN` row. Not run in this game. Fake-game: birds and animals return false and are left out of presence and lock counts. If the native is wrong in the real game, animal relationship groups still exclude known animal rels. | probable |
| Animal relationship groups | Hash database: `0x76694550` rel_wild_animal_bird, `0xd23f79cc` rel_wild_animal, `0xc503406a` rel_wild_animal_predator, `0x9ba3f8c6` rel_domesticated_animal, `0xb0bf2ed0` rel_hen_animal, `0xecf48fb5` rel_boar, `0x3505519e` rel_alligator. s7.log counted `0x76694550` as otherfaction. | probable |
| `0xe884f9b9` | Hash database: joaat `civ`. s7.log treated it as otherfaction and as `NPC role unknown`. | tested in the game |
| Wanted logging in s7 | s7.log has presence and debug lines, and cops arrived (`cop=` rose to 12 at 21:09), but no `wanted from=` line. The probe was on, so the gate was open. Wanted was polled after `applyDecision`, which can clear a rise on an immune tick. After 21:05:56 the tick was vanilla, so a later cop arrival should still have changed `GET_PLAYER_WANTED_LEVEL` if that native moved. The log never shows a change, so either the native stayed 0 while cops spawned, or the rise was cleared before the poll. Logging now runs every tick, after the presence death lines, and is not gated on Debug overlay or Presence log. | tested in the game |
| s7 stale learned key | 21:04:15 s7.log: after leaving Hog Stars, robbery `0xd09591b7` was still live at San4San coords and was learned for `san4san_studio`. | tested in the game |
