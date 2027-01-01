# Corrupt Cops

| | |
|---|---|
| **What it does** | In free roam, police ignore crimes against criminal-owned places, and non-lethal fist fights with NPCs other than cops. The master switch starts off |
| **Where it is in the game** | F4 > Addons > Corrupt Cops |
| **Options** | Corrupt Cops enabled (off). Gang hideouts (on). Criminal businesses (on). Brawls don't draw stars (on). Spillover radius 40 m. Spillover grace time 10 s. Strictness Normal. Feedback Notice. Debug overlay (off). Reset to defaults. Status rows |
| **Keys** | None |
| **What it changes in the game** | Wanted-level script block and incident dispatch, only while an immune crime is active and the master switch is on. Released on disable, Turn Everything Off, death and reload |
| **Files it installs** | `CorruptCops.asi` and `locations.json`, in the mods folder |
| **How to remove it** | Delete those files. Settings are in `Kerosene\addons\corruptcops.main` |
| **Version** | 0.2.0 |
| **Unverified functions it uses** | Robbery-location, interior, wanted-incident, wanted-block, faction, guard, death and robber-component natives listed in `docs/research-phase1.md`. Each miss falls back to vanilla |

## Quality control

| Step | Who | Result | Date |
|---|---|---|---|
| Builds and passes `build.cmd` | Völund | 37 of 37 fake-game tests passed | 2027-01-01 |
| Code review | Forseti | pending | |
| In-game test | Forseti | pending | |

## Decided without asking

- Folder `corrupt-cops/`, output `CorruptCops.asi`, Kerosene id `corruptcops.main`.
- Until law-faction hashes are surveyed, an NPC whose role cannot be read is vanilla.
- Scripted random events are detected by cutscene and by a surveyed script hash; the fake game uses `0xC0FFEE00`.
- Debug logging follows the Debug overlay toggle and writes through `logLine` to `ViceHook.log`.

## To see in the game

What the made-up game can't prove. All of it goes in one game session. Real in-game tests need Bryan's explicit OK. Full steps: `docs/ingame-test-plan.md`.

- Debug overlay on: hashes and bounds are written to the log.
- Hideout fight: no stars. Store robbery: stars as vanilla.
- Held stars stay. Killing a civilian is vanilla. Punching a cop is vanilla.

## Changes

- 0.2.0: Phase 1 gameplay, runtime locations loader, Kerosene page, debug survey log.
- 0.1.0: scaffold from the kit template.
