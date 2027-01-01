# Corrupt Cops: Phase 1 design (legit vs criminal policing)

*Bragi (UX/design), draft for review. Nothing here is built or tested in the game.*

## What it does

In free roam, the police only protect the businesses that pay them. Rob a **legit** business and the police respond as usual. Hit a **criminal-owned** place, such as a gang hideout, and no police come and you get no wanted stars. The mod never adds stars, never clears stars you already have, and never touches a mission's wanted level.

This doc covers what the player sees. It doesn't pick the engine mechanism; section 5 lists what it assumes the engine can do, for Völund's `docs/research-phase1.md`. It follows the kit at `vilaherba-design/gta6-mod-team` `2ea35dd`: `agents/mod-designer.md` and `kit/ModDev/docs/KEROSENE-ADDONS.md`.

---

## 1. Phase 1 player experience

### The rule the player learns

> **The cops come for the people who pay them. Criminals don't pay.**

- **Who you hit decides, not where you stand.** A crime is judged by its target: the business robbed, the people shot at, the car stolen. Position only matters for spillover (edge case 1).
- **When in doubt, vanilla.** If the mod can't tell who the target is, the game behaves as usual. A surprise police response is normal GTA; a missing one the player can't explain feels broken.

### What counts as legit or criminal-owned

| Class | Meaning to the player | Examples (types, not confirmed locations) | Police |
|---|---|---|---|
| **Legit** | A lawful business with customers and a till | Convenience stores, gas stations, banks, jewelry stores, bars, gun shops, dealerships | Vanilla |
| **Criminal-owned** | A place the game shows as run by criminals | Gang hideouts and compounds, stash houses, drug labs, chop shops, gang-held warehouses | None, no stars |
| **Public** | Not a business | Streets, beaches, parks, homes, police stations | Vanilla |
| **Unknown** | The mod can't classify it | Anything not yet in the data | Vanilla |

### Decision table

| Target of the crime | Where | Result |
|---|---|---|
| Legit business | Anywhere | Vanilla |
| Criminal place, or the criminals holding it | Inside or on its grounds | **Immune** |
| The same criminals, same fight | Just outside, within spillover | **Immune** |
| Civilians, bystanders, passing traffic | Anywhere | Vanilla |
| Police officers | Anywhere | Vanilla |
| A legit business caught in crossfire | Anywhere | Vanilla |
| Anything, during a mission | Anywhere | Vanilla |

### Edge cases

| # | Edge case | Default | Why |
|---|---|---|---|
| 1 | **Fight spills from a hideout onto a public street** | Immunity follows the fight, not the doorway: it holds against the same criminals within a **spillover radius** outside (default 40 m, menu 0–150 m) and for a **grace time** after the last shot at them (default 10 s, 0–60 s). Civilians or cops hit on that street are vanilla. | Losing immunity because an enemy ran outside feels broken. Limiting by target, distance and time stops a free-crime bubble. |
| 2 | **Civilians hurt or killed at a criminal location** | Vanilla. Gang members and associates aren't civilians. | "Don't shoot bystanders" is a rule players know. See question 3 on stray bullets. |
| 3 | **A cop witnesses the crime** | At a criminal location the cop does nothing and raises no stars, and joins neither side. Attacking the cop is vanilla. | The satire is cops paid to look away. If witnesses cancelled immunity, it would fail at random by patrol route. |
| 4 | **Legit front run by criminals** | Judged by its face: if it works as a normal business, it's legit. It's criminal only if the game presents it as a criminal site or the data file says so. | Players can't see secret ownership; a hidden rule looks like a bug. |
| 5 | **Stars already held on entering** | Kept. No new stars for crimes against the location, but a chase under way continues. The hideout is no refuge. | Clearing stars would make every hideout a free escape. |
| 6 | **Stars on leaving** | Unchanged. Nothing is stored up to apply later. | Delayed stars would punish what the game said was fine. |
| 7 | **Vehicle stolen near a hideout** | A car parked inside, or one the gang drives, is theirs: immune. A civilian car on the street is vanilla, even next door. Carjacking a civilian is vanilla. | The target's owner decides. |
| 8 | **Mixed-use block** | Classified per location, never per block. The store stays legit, the gang house criminal, the street public. | Blocks are too coarse. |
| 9 | **Mission-scripted wanted levels** | Never overridden. During a story mission the mod stands down completely. | Missions are authored; changing them can break objectives. |
| 10 | **Attacking police near a criminal location** | Vanilla. | It's the one thing paid cops never ignore, and it keeps police shootouts meaningful. |
| 11 | **Explosion damages a legit business next door** | Vanilla if a legit business or civilians are harmed; immune if damage stays on the criminal site. | Collateral harm to a paying customer is what cops are paid for. |
| 12 | **Death, arrest, character switch, reload** | Immunity is recomputed. Nothing carries over or goes into the save. Menu settings persist. | Stateless, so it can't leave a strange state behind. |
| 13 | **Mod off, or *Turn Everything Off*** | Vanilla at once; any held suppression is released. | The player can always get the normal game back. |

### States

| State | Behaviour |
|---|---|
| Mod disabled (default) | Vanilla |
| Target legit, public or unknown | Vanilla |
| Target criminal-owned, inside or within spillover | Immune: no stars, no dispatch for crimes against that target |
| Immune, then a civilian, cop or legit business is hit | Vanilla for that crime; the criminal fight stays immune |
| Mission running | Mod stands down |
| Player dies or is arrested | Immunity ends; wanted level as the game leaves it |

---

## 2. Feedback

| Option | Pros | Cons |
|---|---|---|
| **A. Nothing** | Immersive | Silence is ambiguous: cops don't care, cops are slow, or mod broken? |
| **B. Subtle world cues** (a patrol car drives on) | In-world | Hard to read and stage; fails when no cops are near |
| **C. HUD notice** | Clear, instant, native look | Can feel systemic; repetitive |
| **D. Phone text card** | In-world, funny | Easy to miss mid-fight; needs ViceHook 0.33.0+ `hudTextCard` |
| **E. Debug overlay** | Complete | For testing, not play |

**Recommendation: C by default, D optional, plus one line when first enabled.**

- **Notice (default):** the first time immunity applies in an encounter, one short game-style notice, e.g. Kerosene `KEROSENE_GAME_NOTICE` (API 1.4). Once per encounter, not per shot. When immunity ends, the arriving stars are the feedback.
- **Phone:** the same moment shows the game's text-message card (`hudTextCard`) from a fictional contact. Display only; nothing is stored in the phone or save.
- **Off:** pure option A.
- **First enable:** *"Corrupt Cops: the cops only protect who pays them. Criminal turf doesn't pay."*
- **Fallback:** Kerosene's corner `notify`. The debug overlay is separate and off by default.

### Tone and flavor text

Deadpan, cynical, satirical, in GTA's voice: corruption run like a business, with paperwork and customer service. The cops are lazy professionals, not cartoon villains.

- One line, about 80 characters at most.
- Imply the mechanic; don't explain it twice.
- No real brands, real people, or lines from the game. Two or three variants per moment.
- Punch at institutions and greed, never at real groups of people.

**Notices**
- "No units dispatched. This address isn't on the payroll."
- "Police response: declined. Nobody here pays their dues."
- "Local precinct has no record of this business. Or any interest."

**Phone card, from "Precinct (Do Not Save)"**
- "Heard shots at the old stash house. Anyway, lunch."
- "We only protect paying customers. You know how it is."
- "Tell the gang we said hi. Tell them nothing else."

**Dispatch chatter** (later extra, only if scanner audio can be supplemented)
- "Dispatch: disturbance at the gang house. Units, disregard. Again."
- "Dispatch: silent alarm at the jewelry store. Everyone, and bring the good car."

---

## 3. Proposed Kerosene menu page for Phase 1

**Addons > Corrupt Cops.** Rows use `add_toggle`, `add_int`, `add_list`, `add_action`, `add_header` and `add_info` (`KEROSENE-ADDONS.md`, "Calls"). "Saved" means `item_set_saved`, kept in the addon's `values.ini` unless *Save Addon Values* is off. The master switch starts **off**, per the kit rule that anything changing the game starts off.

| Row | Type | Default | Range / options | Saved | Help line |
|---|---|---|---|---|---|
| Corrupt Cops enabled | Toggle | Off | On / Off | Yes | "Police ignore crimes against criminal-owned places." |
| Gang hideouts | Toggle | On | On / Off | Yes | "Ignore crimes at gang hideouts and compounds." |
| Criminal businesses | Toggle | On | On / Off | Yes | "Ignore crimes at drug fronts, stash houses and chop shops." |
| Spillover radius | Number | 40 m | 0–150 m, step 5 | Yes | "How far outside a criminal place the fight can spill and still be ignored." |
| Spillover grace time | Number | 10 s | 0–60 s, step 1 | Yes | "How long after the last shot at the gang the ignore still holds." |
| Strictness | List | Normal | Strict / Normal / Loose | Yes | "Strict: only places clearly run by criminals. Loose: also their grounds and vehicles." |
| Feedback | List | Notice | Off / Notice / Phone | Yes | "How the mod tells you the cops aren't coming." |
| Debug overlay | Toggle | Off | On / Off | Yes | "Show the current location, its class, the reason and immunity." |
| Reset to defaults | Button | – | – | – | "Put every Corrupt Cops setting back to its default." |
| Current location | Live text | – | – | – | e.g. "Old cannery: Criminal (gang hideout)" |
| Immunity | Live text | – | – | – | e.g. "Immune: target is criminal-owned" |

- **Strictness:** Strict counts only the core of known criminal places; Normal adds their grounds; Loose adds the gang's vehicles just outside. It never makes civilians or cops immune.
- If the game can't separate hideouts from criminal businesses, the two category toggles merge into one.
- A radius of 0 means no spillover, whatever the grace time, so the two numbers never conflict.
- Saved labels must be unique on the page and never renamed (`KEROSENE-ADDONS.md`, "Saved values").
- The debug overlay is a HUD widget (API 1.3): movable, hidden in clean recording mode. It shows location id, class, reason, target class, immunity, spillover distance, grace timer and wanted level (`police.heat`, API 1.4).
- Leave room below Status for a Phase 2 "Payoffs" section.

```
┌─ Corrupt Cops ───────────────────────────┐
│ Corrupt Cops enabled              [OFF]  │
│ Gang hideouts                      [ON]  │
│ Criminal businesses                [ON]  │
│ Spillover radius                  40 m   │
│ Spillover grace time              10 s   │
│ Strictness                    < Normal > │
│ Feedback                      < Notice > │
│ Debug overlay                    [OFF]   │
│ Reset to defaults                        │
│ ── Status ──                             │
│ Current location   Old cannery: Criminal │
│ Immunity           Immune: target is     │
│                    criminal-owned        │
└──────────────────────────────────────────┘

Debug overlay:                  CORRUPT COPS
                                Location : old_cannery
                                Class    : CRIMINAL (gang hideout)
                                Reason   : data file entry
                                Target   : gang member
                                Immunity : ON  spill 12/40 m
                                Wanted   : 0
```

---

## 4. Phase 2 sketch: the pay-off mechanic

Pay the cops a cut of a legit job and they treat that business like a criminal one.

**Flow:** before a legit job, the player opens "Arrange protection" (phone app or menu row), picks a scope, sees the price, and pays up front from cash on hand. While it lasts, crimes against the covered business count as criminal-owned, with a line like "All units: that one's been taken care of."

| Scope | Duration | Suggested price |
|---|---|---|
| One business | The job, or 1 in-game day | 20% of the take |
| One district | A few in-game hours | 35% |
| Citywide | Under an hour | 50% |

**Failures:** not enough cash, refused with a deadpan line and nothing taken; underpaying (if haggling exists), the cops take it and come anyway; a rare honest cop reports the deal and brings a heavier response, kept rare so it reads as a joke; protection expiring mid-job, warned shortly before; a payoff never clears existing stars.

**Phase 1 decisions that keep this open:**
- Classification is **data-driven and per location**, in a file of id, class and reason, so a "paid" flag can layer onto a legit entry.
- Immunity is decided per crime from the target's **effective class** = base class + active overrides. Phase 1 has no overrides.
- Feedback is one channel with a style setting, reused by Phase 2 lines.
- The menu leaves room for Payoffs; money handling stays out of Phase 1.
- Existing stars are never cleared, so payoffs can't become a chase escape.

---

## 5. Assumptions for Völund to confirm

| # | The design assumes the mod can… | Fallback if not |
|---|---|---|
| 1 | Tell which location or interior a crime is at (zone, interior id, or position). | Curated positions and radii in the data file. |
| 2 | Classify a location as legit, criminal or public from game data. | Curated data file only; unknown means vanilla. |
| 3 | Identify the **target** of a crime, not just the player's position. | Player position plus nearest classified location; edge cases 2, 7 and 10 weaken, so note it in the README. |
| 4 | Tell criminals from civilians and police. | Treat every non-gang ped as a civilian: safe but stricter. |
| 5 | Stop wanted level rising for specific crimes without clearing held stars. | Watch `KEROSENE_EVENT_WANTED_CHANGED` / `police.heat` and reset to the level at immunity start, only while immune. Risk: visible star flicker. |
| 6 | Stop dispatch for those crimes. | If stars are suppressed but cops still react without raising them, accept and note it. |
| 7 | Stop a witnessing cop reporting a crime at a criminal location. | As 5: undo the resulting increase while immune. |
| 8 | Know when a mission runs (`KEROSENE_EVENT_MISSION_STARTED` / `_ENDED`; the kit warns of a periodic script-memory search cost). | If mission state is unknown, stand down. |
| 9 | Tell whether a vehicle belongs to a criminal location. | Only vehicles parked inside its bounds count. |
| 10 | Show `KEROSENE_GAME_NOTICE` (API 1.4) and `hudTextCard` (ViceHook 0.33.0+). | Corner `notify`; drop "Phone" if the card is missing. |
| 11 | Draw the debug overlay as a HUD widget (API 1.3). | Show the same fields as Status live-text rows. |
| 12 | Release every change on disable, *Turn Everything Off* and unload. | Required regardless; if unsure, don't hold suppression across frames. |

---

## 6. Open questions for Bryan

1. **Master switch default:** off, per the kit, so the mod does nothing until enabled in Addons > Corrupt Cops? **Recommend:** yes, and say so in the README.
2. **Front businesses:** treat a legit-looking criminal front as legit? **Recommend:** yes (edge case 4).
3. **Civilians hurt at a criminal location:** police come? **Recommend:** yes. Alternative if stray bullets feel unfair: ignore civilian harm only inside the location.
4. **Existing stars:** keep them when entering a criminal location? **Recommend:** yes (edge cases 5–6).
5. **Attacking police:** always a response, even on criminal turf? **Recommend:** yes (edge case 10).
6. **Spillover:** 40 m and 10 s as starting values? **Recommend:** yes, adjustable in the menu.
7. **Feedback:** short notice once per encounter by default, with Phone and Off options? **Recommend:** yes.
8. **Phone sender:** fictional "Precinct (Do Not Save)"? **Recommend:** yes, or name another voice, such as a fixer.
9. **Category toggles:** separate hideout and criminal-business toggles? **Recommend:** yes if the data allows, else one.
10. **Phase 2 timing:** pay up front for timed protection, or a cut afterwards? **Recommend:** up front, since the take isn't known until the end. Phase 1 only keeps both possible.
