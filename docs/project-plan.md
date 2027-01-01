# Corrupt Cops: project plan

## Target stack
- GTA VI Xbox Series build 1.0.2.1 (`game_scarlett_master.exe`, PE timestamp 1794606036) on PC via a compatibility layer (VODKA family); offline story mode only.
- ViceHook >= 0.37.0 and Kerosene >= 0.13.5 (Bryan's installed versions exceed both).
- Kit source: `vilaherba-design/gta6-mod-team` at commit `2ea35dd` (pin; don't track its main). Verify the bundled `ViceHook.lib` and SDK against the official ViceHook release (https://github.com/0x000NULL/vicehook) before use. Only download SDKs/binaries from the official ViceHook and Kerosene repos.

## Team roles (adapted from the kit's 11 agents)
- Huginn (coordinator): planning, sequencing, findings notebook upkeep.
- Völund (dev): mod-programmer, function-finder, researcher, kerosene-menu, mission-programmer, diagnostics.
- Bragi (UX): mod-designer, writer, characters/voice, menu page UX.
- Forseti (QA): mod-reviewer (never reviews own code) and mod-tester. Real in-game tests on Bryan's PC (Saturn) happen only with Bryan's explicit OK.

## Workflow rules
- PRs only; Bryan merges. Bot comments on GitHub open with the bot's name.
- Every mod change is built and passes the kit's fake-game tests (Linux MinGW + Wine is fine) before review.
- Nothing is installed into the game's mods folder or the game launched without Bryan's OK.

## Phase 1 scope
Police and wanted level respond only to crimes against legit establishments. Crimes at criminal-owned locations (gang hideouts etc.) produce no police dispatch and no wanted stars. Key open question: how the game identifies an establishment/location as legit vs criminal-owned (zones, interiors, ped relationship groups, mission/script state, or a curated list).

## Phase 2 ideas
Pay-off mechanic: give the cops a percentage of a job's take so they skip a legit establishment too. Kerosene menu page for settings.
