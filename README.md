# Corrupt Cops

A GTA VI offline story-mode `.asi` mod (ViceHook + Kerosene) where the police only patrol and respond for the people who pay them, and legit businesses pay the most.

## Phase 1 (first release)
- Robbing or attacking a **legit establishment** (stores, banks, other lawful businesses): police respond and wanted stars work as normal.
- Taking on a **criminal-owned location** (gang hideouts, drug fronts, other criminal establishments): police don't show up and you get **no wanted stars**.
- The master switch **Corrupt Cops enabled** starts **off**. Turn it on in F4 > Addons > Corrupt Cops.
- **Survey mode** starts off, works with the master switch off, and only reads coords and hashes into the log.
- `locations.json` belongs next to the `.asi` or in the addon's data folder. Until a survey fills hashes and bounds, every place stays vanilla.

## Later ideas
- Pay the cops a percentage of your take so they also stay away from a legit job.

## Built on
The [gta6-mod-team](https://github.com/vilaherba-design/gta6-mod-team) kit (ViceHook SDK, Kerosene addon interface, NativeDB, template, and offline fake-game tester), pinned to a specific commit. See `docs/project-plan.md` and `VENDORED.md`.

## Build and fake-game tests

Linux (MinGW-w64 + Wine) or Windows:

```
python tools/build.py corrupt-cops
```

That builds `corrupt-cops/build/Release/CorruptCops.asi` and runs the kit's fake-game tests. It does not install anything into the game. Agent rules: `AGENTS.md`. SDK verification: `docs/sdk-verification.md`. Phase 1 research: `docs/research-phase1.md`.

Offline story mode only. Not affiliated with Rockstar Games or Take-Two. Licensed GPL-3.0-or-later.
