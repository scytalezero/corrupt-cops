# Vendored kit

The ViceHook SDK, Kerosene addon header, NativeDB, fake-game tester, template-derived tools, documentation and findings notebook in this repository come from:

- Source repository: https://github.com/vilaherba-design/gta6-mod-team
- Commit: `2ea35dde45f88aab0d1d767cfc3107d326e5c5af` (short name `2ea35dd`)
- Path in that commit: `kit/ModDev/`

Those contents were copied into this repository root so the kit's relative paths still work (`sdk/`, `nativedb/`, `tools/`, `docs/`, `notebook/`). The original `template/` was renamed to `corrupt-cops/` and given this mod's names. `THIRD_PARTY.md` started as the kit repository's file; its path column now uses this vendored layout. Licence names and the rest of that file are unchanged.

Not vendored as active config:

- The Claude plugin manifest (`.claude-plugin/`)
- The 11 Claude agent prompt files as runnable agents

The original `kit/ModDev/CLAUDE.md` and `agents/*.md` are kept under `reference/gta6-mod-team/` for comparison. Day-to-day rules live in `AGENTS.md`.

SDK verification against the official ViceHook v0.37.0 release is in `docs/sdk-verification.md`.
