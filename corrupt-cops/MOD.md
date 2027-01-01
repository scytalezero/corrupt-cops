# Corrupt Cops

| | |
|---|---|
| **What it does** | Phase 1 scaffold only: heals the character and shows its position. Gameplay (police only protect paying businesses) is not in this build |
| **Where it is in the game** | F4 > Addons > Corrupt Cops |
| **Options** | Heal me. Show position |
| **Keys** | P shows the position (can be changed on its page) |
| **What it changes in the game** | The character's health, only when "Heal me" is used |
| **Files it installs** | `CorruptCops.asi`, in the mods folder |
| **How to remove it** | Delete that file. Its settings, if any, are in `Kerosene\addons\corruptcops.main`, inside the mods folder |
| **Version** | 0.1.0 |
| **Unverified functions it uses** | None |

## Quality control

| Step | Who | Result | Date |
|---|---|---|---|
| Builds and passes `build.cmd` | Völund | 10 of 10 fake-game tests passed | 2027-01-01 |
| Code review | Forseti | pending | |
| In-game test | Forseti | pending | |

## Decided without asking

- Folder `corrupt-cops/`, output `CorruptCops.asi`, Kerosene id `corruptcops.main`.
- Kept the template's hello-world options so the fake-game tests still cover the plugin lifecycle.

## To see in the game

What the made-up game can't prove, as "I do X, Y must happen". All of it goes in one game session. Real in-game tests need Bryan's explicit OK.

- "Heal me" fills the health bar.

## Changes

- 0.1.0: scaffold from the kit template. No Phase 1 gameplay yet.
