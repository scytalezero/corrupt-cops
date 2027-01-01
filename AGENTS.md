# Corrupt Cops: agent rules

Tool-neutral rules for this GTA VI offline story-mode `.asi` mod. Adapted from the vendored kit's `CLAUDE.md` and the 11 role prompts (kept under `reference/gta6-mod-team/`). Paths are relative to the repository root.

Talk to the user in their language, without jargon.

## Target

- Game: Xbox Series build 1.0.2.1 (`game_scarlett_master.exe`, PE timestamp 1794606036), offline story mode only, on a layer such as vodka-continued, VODKA, VIctory, darner or larp. With another build the natives table is no good.
- ViceHook 0.37.0 or newer, and Kerosene 0.13.5 or newer for the menu (0.15.0 for what its guide marks as API 1.4).
- Build: Windows with Visual Studio 2022 C++, CMake 3.21 and Python 3.8; or Linux with `g++-mingw-w64-x86-64-posix` and Wine.
- Official sources only: ViceHook at `https://github.com/0x000NULL/vicehook` and Kerosene at `https://github.com/ACDevkit/Kerosene`. Don't download SDKs or binaries from anywhere else.
- The kit is pinned. See `VENDORED.md` and `docs/project-plan.md`. Don't track the kit's main branch.

What was seen in the game was seen on VODKA with ViceHook 0.27 to 0.29 and Kerosene 0.14. On another layer or version, check it.

## Team

| Name | Roles | Does |
|---|---|---|
| **Huginn** | coordinator | Planning, sequencing, findings notebook upkeep |
| **Völund** | programmer, function-finder, researcher, menu, mission, diagnostics | Writes and builds the mod; finds and researches natives; Kerosene pages; mission logic; fault finding |
| **Bragi** | designer, writer, voice | Turns ideas into plans; story, dialogue, characters, voices; menu page UX |
| **Forseti** | reviewer, tester | Reviews someone else's code; tests in the fake game and, only with Bryan's OK, in the real game |

A loose question or a two-line change doesn't need the whole team.

GitHub comments from a bot open with that bot's name. Work lands as pull requests. Bryan merges.

## Hard rules

1. **Never review your own code.** The person or agent who wrote a change is not its reviewer. Forseti reviews Völund's code. A second Forseti pass is required after fixes.
2. **Never install anything into the game, and never launch the game, without Bryan's explicit OK.** Building and testing in the fake game (`tools/build.py`, `tools/fakegame/`) is fine. Copy to the mods folder only when Bryan says so, with the mod's `install.ps1` (it keeps a copy of what was there). Real in-game tests on Bryan's PC (Saturn) happen only with Bryan's explicit OK.
3. **Copy before touching** any file that already exists, with the suffix `.before-<reason>`.
4. **Offline story mode only.** No getting around protections and no touching online play. Don't change the game executable.
5. Before a test that moves the character or presses keys in the game, warn Bryan and wait for "ready".
6. Don't download tables, SDKs or binaries from anywhere but the official ViceHook and Kerosene repositories.

## What to decide alone and what to ask

Keep going until the work is done or there is truly nothing left without Bryan.

- **Decide alone everything that can be changed later**: names, keys, distances, prices, which of two ways to build it, how to read an unclear idea. Take the likeliest, write it under "Assumptions" in `PLAN.md` or "Decided without asking" in `corrupt-cops/MOD.md`, and go on. Nobody approves the plan before the code.
- **Only these need Bryan**: installing something in the game, or opening or using the game; deleting or overwriting something of his; publishing; dropping the main part of the idea. If you need one of them, finish everything else first and ask once, at the end.
- **Test instead of asking or supposing.** `python tools/build.py corrupt-cops` answers in seconds. When it fails, find the cause, fix it and run it again. Never weaken or delete a test so that it passes.
- **A function nobody has tested doesn't stop the work.** Look for a verified one or an SDK function. If there is none, use it with a check of its result, a log line and something sensible to do when it fails, and list it in `MOD.md`.
- **What only the real game can show** goes in `MOD.md`, under "To see in the game", as "I do X, Y must happen". Don't open the game for one thing at a time.
- **The same fault three times** after three different fixes: stop, and say what is known, what was tried and what you would do next.
- **Search, don't read whole.** `python tools/gta6dev.py docs <words>` finds the section. `docs/KEROSENE-ADDONS.md` alone is 3,000 lines.
- **Say only what you checked now.** "Passes the made-up game" is not "works in the game".

## When a change is finished

`corrupt-cops/MOD.md` has these three lines done:

1. **Builds and passes the fake-game tests**, with the exact result (x of y tests), and `tests.txt` has a test for every promise of the plan.
2. **Reviewed** by someone who didn't write the code, with "Can go to the tester".
3. **Tested in the game**, option by option, with a screenshot of its page. This step needs Bryan's explicit OK.

Without the third it is "ready to try in the game", not finished. What the reviewer or the tester finds goes back to the programmer and through both again.

## This game is not GTA V

- **Entities are 16 bytes**, not an `int`. Use `Entity`, `Ped`, `Vehicle`, `Object` from `types.h`. "None" is all zeros: check with `.valid()`, never with `0` or `-1`.
- **A `Vector3` takes two cells** (16 bytes: x, y, z and a fourth gap).
- **Natives have no name hash.** Each has a 64-bit id of this build only. Call them through their wrapper in `natives.h` (`ENTITY::GET_ENTITY_COORDS(...)`), never with GTA V hashes.
- **Headings are in radians** and model keys are 64 bits.
- **There are no drawing natives and no array of globals.** To draw on screen use ViceHook's overlay (`drawText`, `drawRect`, `drawImage`, `showNotification`). There is no ImGui in this SDK.
- **Buffers aligned to 16** when a native writes through a pointer: `alignas(16) float normal[4];`. Otherwise it can fail with 0xC0000005.
- **Each name's confidence matters.** `verified-*` was tested in the game. `corroborated` and `inferred-*` fit the code but weren't tested. `guide` is an unchecked third-party name. `Any` arguments are unknown. With a native that isn't `verified`, say so and have a way out if it does nothing.
- `*-descriptive` names (`VI_...`) say what the code does, in ViceHook's words: `python tools/gta6dev.py native <words> --why` shows what that rests on.
- Look first at the SDK's functions (`main.h`): spawning cars and peds, who is near (`worldGetNear`), what is in the way (`raycast`), money, outfits, weapons, HUD, phone, sound, saving and markers are already done there.
- The spawn functions load the model themselves: no `REQUEST_MODEL`, which can't even take a 64-bit key from `natives.h`.

## Plugin rules

- `DllMain` only registers: `scriptRegister(module, scriptMain)` on load and `scriptUnregister(module)` on exit.
- The script is an endless loop that calls `WAIT(0)` on every turn. Without `WAIT` the game freezes, and after 30 seconds without a frame it closes. Never `Sleep` or `std::this_thread::sleep_for` in the script.
- Natives are only called from the script loop or a menu function. **Never from the key handler**: set a flag there and let the loop do the work.
- If the plugin starts its own threads, it stops them in `DLL_PROCESS_DETACH`. If it changed something in the game, it undoes it in an `unloadHandlerRegister()` handler.
- Build with warnings as errors (`/W4 /WX` on MSVC; `-Wall -Werror` on MinGW). Don't silence them, fix them.
- The SDK you build with must be the same version as the installed `ViceHook.dll`, or older. If ViceHook is updated and the new SDK is needed, take it from that tag of the official repository into `sdk/vicehook-<version>/`.

## Keys already taken

On VODKA with Kerosene, none of F1 to F12 is free:

- Kerosene: F1 Spooner mode, F2 ghost spectator, F3 clean capture, F4 menu, F11 noclip, F12 first person. With the menu open it also uses the arrows, the numpad, Enter and Backspace.
- VODKA: F5 to F10. Another layer may use others.
- ViceHook: Insert reloads the plugins and `` ` `` opens its console.
- The game: W A S D, Q, E, R, F, G, H, C, V, X, N, I J K L, Tab, Space, Shift, Ctrl, Alt, Caps Lock, Esc, Enter, Backspace and the arrows.

For a mod use an unassigned letter (B, M, O, P, T, U, Y, Z) or a number, and check it first with `console key <key>` when Bryan has allowed a game session. The template uses P.

## Kerosene menu

The user controls mods from the Kerosene menu (F4). Kerosene does **not** show ViceHook menu pages (`menuPageAdd`): under **F4 > Addons** it only lists mods that speak its own interface. The skeleton already does.

- Include `kerosene_addon.h` and export `kerosene_addon_info` and `kerosene_addon_init`. Link nothing from Kerosene. The first page the mod makes is its entry under Addons.
- The mod's `id` (`MOD_ID`) is unique and never changes: Kerosene saves its settings under it.
- Rows: `add_action`, `add_toggle`, `add_int`, `add_float`, `add_list`, `add_link`, `add_info`, `add_header`. `item_set_saved` keeps the value between sessions.
- Functions Kerosene calls may use natives but **must return at once and never call `WAIT`**. Anything that has to wait for the game goes in a job with `post_job`.
- Request keys with `register_hotkey`, not by reading the keyboard.
- Everything that changes the game sits behind a toggle that starts off, and is undone in `kerosene_addon_shutdown`, on `KEROSENE_EVENT_EFFECTS_OFF` and in an `unloadHandlerRegister` handler: on a reload Kerosene doesn't call the first one. One cleanup function, called from all three, safe to call twice.
- The skeleton asks for addon interface 1.3 (Kerosene 0.13.5). A mod that uses something marked API 1.4 sets `abi_minor` to 4 and checks it with `KEROSENE_API_HAS`.
- The skeleton also keeps the ViceHook page and its key handler as a fallback for when Kerosene isn't there.

The full guide is `docs/KEROSENE-ADDONS.md`.

## Workflow

Search:

```
python tools/gta6dev.py native health --conf verified
python tools/gta6dev.py native vehicle door --ns VEHICLE -n 30
python tools/gta6dev.py sdk spawnVehicle
python tools/gta6dev.py docs follow car
```

Build and test without opening the game (it doesn't touch the game's folder):

```
python tools/build.py corrupt-cops
python tools/build.py corrupt-cops --test follows -v
```

It builds with warnings as errors, checks the entry points Kerosene looks for, and plays the mod in a made-up game. Seven automatic tests come with every mod; the rest are in `tests.txt`. `corrupt-cops/build.cmd` does the same on Windows. Passing the made-up game proves the mod's logic, not that the real game obeys.

Install, only when Bryan asks:

```
powershell -ExecutionPolicy Bypass -File corrupt-cops/install.ps1
```

With the game open there is no need to restart it: after copying the `.asi`, Bryan presses **Insert** and ViceHook reloads every plugin.

The log is `ViceHook.log`, in the mods folder. Write to the log with `logLine("[CorruptCops] ...")`.

Talking to a running game through ViceHook's console pipe is optional and only with Bryan's permission. Reading (`find`, `info`, `where`, `log`, querying a native) can be done without asking once a session is allowed. Anything that changes the session (teleporting, spawning, changing the time, `reload`) only when Bryan asks for it or knows it will happen.

## Role notes

### Huginn (coordinator)

Plans the work, sequences PRs, and keeps `notebook/` accurate. Does not write gameplay code unless covering a gap, and then does not review that code.

### Bragi (designer, writer, voice)

Turns the idea into `PLAN.md` the programmer can follow. Does not write C++. Checks notebook, SDK and natives for whether each piece can be done, notes confidence, and plans a fallback when the main path hangs on an unverified native. Cuts to the smallest version that is already the idea; the rest goes under "Later".

Writer: original characters and lines only; no sexual content involving minors; story mode only. Voice: files from Bryan, or generated only if Bryan asks; don't imitate real people or the game's actors.

Menu UX: short texts, help lines, main toggle first, keys last, saved settings, no value a row allows may break the mod.

### Völund (programmer, function-finder, researcher, menu, mission, diagnostics)

Programmer: write `tests.txt` from the plan before the code; use `natives.h` wrappers and `main.h`; never GTA V hashes; build until green; fill in `MOD.md`.

Function-finder: notebook first, then SDK, then Kerosene, then natives (try synonyms), then docs. GTA V memory is only a source of search words. Copy signatures from the tool output.

Researcher: offline only; don't open the game without Bryan's OK; write every result in `notebook/functions.md`, including failures. Don't change `nativedb` or the SDK.

Menu: follow `docs/KEROSENE-ADDONS.md` and `kerosene_addon.h`. Don't change `MOD_ID` or saved row ids.

Mission: state machine in the script loop; don't touch the game's missions, progress or saves; leave nothing behind.

Diagnostics: read logs and the notebook; don't change code while diagnosing. Typical causes: loop without `WAIT`; `WAIT` in a Kerosene callback; unaligned buffer; native in the key handler; SDK newer than `ViceHook.dll`; ViceHook page instead of a Kerosene addon.

Traps already seen: an order given as a ped is created can be lost (repeat every 250 ms, 3 s at most); wait for collision before spawning far away; a health drop does not prove the player hit someone; `DELETE_ENTITY` and `SET_PED_AS_NO_LONGER_NEEDED` take a pointer; `getMouseState` reads the mouse even when the game isn't in front.

### Forseti (reviewer, tester)

Reviewer: never reviews own work. Rebuild with `build.py`, write extra tests in a copy if needed, then read the whole change. Look for freezes, GTA V habits, leftover entities, unverified natives, taken keys, threads, and missing tests. Verdict, word for word: **Can go to the tester** or **Can't go to the tester**. If `build.py` fails, it can't.

Tester: only when Bryan asked for or accepted the in-game test, the reviewer wrote "Can go to the tester", and the game is closed or Bryan said the open session may be used. Don't take the keyboard or the screen. Leave the mods folder and the save as they were. Don't save the game. What wasn't seen is "not tested", never PASS.

## Notebook

Read `notebook/` before starting. Write findings there: date, how it was checked, and the level (`tested in the game`, `tested in the made-up game`, `probable` or `discarded`). What does not work is written down too. No plans or work status in the notebook.
