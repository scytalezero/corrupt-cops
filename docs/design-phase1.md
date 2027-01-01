# Corrupt Cops: Phase 1 design (legit vs criminal policing)

*Bragi (UX/design), revision 4, recording Bryan's answers and Forseti's round-3 notes. Nothing here is built or tested in the game.*

## What it does

In free roam, the police only protect the businesses that pay them. Rob a **legit** business and the police respond as usual. Hit a **criminal-owned** place, such as a gang hideout, and no police come and you get no wanted stars. Separately, non-lethal brawls with NPCs other than cops never give stars, anywhere (section 1a). The mod never adds stars, never clears stars you already have, and never touches a mission's wanted level.

This doc covers what the player sees, not the engine mechanism. Research below means Völund's `docs/research-phase1.md` (PR #2, `37202c3`); section 5 cites it. It follows the kit at `vilaherba-design/gta6-mod-team` `2ea35dd`.

---

## 1. Phase 1 player experience

### The rule the player learns

> **The cops come for the people who pay them. Criminals don't pay.**

- **Who you hit decides, not where you stand.** A crime is judged by its target: the business robbed, the people shot at, the car stolen. Position can only narrow immunity (inside the location, or within spillover). It never grants it.
- **When in doubt, vanilla.** If the mod can't identify or classify the target, the game behaves as usual. A surprise police response is normal GTA; an unexplained missing one feels broken.
- **Clothes don't matter.** The player's disguise or uniform never changes the target's class.

### What counts as legit or criminal-owned

| Class | Meaning to the player | Examples (types, not confirmed locations) | Police |
|---|---|---|---|
| **Legit** | A lawful business with customers and a till | Convenience stores, gas stations, banks, jewelry stores, bars, gun shops | Vanilla |
| **Criminal-owned** | A place the game shows as run by criminals | Gang hideouts, stash houses, drug labs, chop shops, gang-held warehouses | None, no stars |
| **Public** | Not a business | Streets, beaches, parks, homes, police stations | Vanilla |
| **Unknown** | The mod can't classify it | Anything not in the data | Vanilla |

**Classification policy.** Research finds no reliable engine flag for ownership, so the curated data file (section 4) is the source of truth. Bryan approved a fixed list of criminal activity types as the alternative: `gang_hideout_raid`, `drug_or_stash` and `criminal_business`. This list is **compiled into the mod** and applied as policy to each entry's `activity_type`; the data file can't extend it. Phase 1 keeps these three types while Bryan reviews a first-pass classification (question 11, still open).

A place is immune only if its `class` is `criminal` **and** its `activity_type` is on that approved list. If the two disagree, or either is missing, it's vanilla.

**Lookup order**, from research, "Recommended approach and fallback order":

1. Mission gate: a story mission or scripted random event, or unknown state → vanilla.
2. Data-file match by robbery-location hash.
3. Data-file match by interior name hash (and room key if needed).
4. Data-file match by coordinate volume.
5. Optional confirmation by script or relationship; this never overrides a legit or unknown class.
6. Unknown → vanilla.

Research owns the detection mechanics. This design requires only that any miss falls through to vanilla, and that finding the location never grants immunity by itself: the crime's target must still be identified and criminal. The exception is non-lethal harm to civilians at a criminal location (edge 2).

### Decision table

| Target of the crime | Where | Result |
|---|---|---|
| Legit business | Anywhere | Vanilla |
| Criminal place, or the criminals holding it | Inside or on its grounds | **Immune** |
| The same criminals, same fight | Just outside, within spillover | **Immune** |
| Target not identified | Anywhere | Vanilla |
| Non-lethal harm to civilians or bystanders | At an enabled criminal location | **Immune** (edge 2) |
| Unarmed or melee brawl with a non-cop NPC who survives | Anywhere | **No stars** (section 1a) |
| Civilians killed; civilian vehicles | Anywhere | Vanilla, unless section 1 already gives immunity |
| Shooting civilians or hitting them with a vehicle | Outside an enabled criminal location | Vanilla |
| Police officers | Anywhere | Vanilla |
| A legit business caught in crossfire | Anywhere | Vanilla |
| Anything, during a mission or scripted random event | Anywhere | Vanilla |

### Edge cases

Checks are "I do X, Y must happen", marked **fakegame** or **in-game**. The fakegame has no locations, targets, witnesses, explosions, vehicle ownership, save/load or character switch, so most checks are in-game and need Bryan's OK.

| # | Edge case | Default | Why | Check |
|---|---|---|---|---|
| 1 | **Fight spills onto a public street** | Immunity follows the fight. It holds against the same criminals while the crime is within the **spillover radius**, measured from the outer edge of the location's bounds (default 40 m, menu 0–150 m), until the **grace time** passes after the player's last hostile act against them: shots, melee, ramming, fire or explosions (default 10 s, 0–60 s). Cops hit there, and any harm to civilians on the public street, are vanilla, except for a non-lethal brawl under section 1a; civilians at the criminal location follow edge 2. Strict turns spillover off. | Enemies running outside shouldn't cost immunity; limits stop a free-crime bubble. | In-game: I shoot gang members 20 m past a hideout's edge, no stars or police come; at 60 m, stars appear as vanilla. I attack the gang, wait over 10 s without attacking them again, then shoot a gang member 20 m outside, stars as vanilla. I set Strict and shoot a gang member 20 m outside right after fighting inside, stars as vanilla. |
| 2 | **Civilians hurt at a criminal location** | Only **killing** a civilian brings vanilla police. Non-lethal harm to a civilian at an enabled criminal location is immune. If a wounded civilian later dies from that harm, the death is vanilla; if the mod can't tell whether the civilian died, vanilla. **During an immune fight**, hitting a cop or legit business is vanilla for that crime, as is killing a civilian. Non-lethal harm to a civilian at the criminal location stays immune. The criminal fight itself stays immune. **Associates** are peds whose relationship group is listed as a holder of that location; anyone else is a civilian. | Stray bullets don't ruin a hideout fight, but killing a bystander still has consequences (Bryan's decision, question 3). | In-game: I wound a bystander inside a hideout without killing them, no stars or police come; I shoot a listed holder, no stars. I kill a bystander inside a hideout, police respond as vanilla for that kill, then I shoot another gang member there and get no further stars. I hit a cop, or in another run a legit business, during a hideout fight, police respond as vanilla for that crime; further attacks on the gang add no stars or dispatch for the fight itself. |
| 3 | **A cop witnesses the crime** | For an immune crime, no witness brings police: not a cop who sees it, not a civilian who calls it in. Witnesses join neither side. Cops already chasing keep chasing (edge 5). Attacking a cop is vanilla. | Cops paid to look away is the satire. | In-game: I attack a hideout beside a parked patrol car, the cop doesn't react and no stars appear. I attack a hideout while a civilian calls the police about it, no stars or police come. |
| 4 | **Legit front run by criminals** | In Phase 1, a legit-looking front is legit. Curators must record it as `class: legit`; no curated row may make it immune, and front entries must be checked before the data ships. Only places the game presents as criminal can be criminal-owned. | Players can't see secret ownership. | In-game: I rob a legit-looking front, police respond as vanilla. With a test entry that marks that front `legit` but gives it a criminal activity type, the result is still vanilla. |
| 5 | **Stars held on entering** | Kept. No new stars for crimes against the location, but a chase under way continues. This is the intended design. **Fallback:** if the engine can't reliably attribute a star increase to the immune crime while the player is already wanted, the mod stands down to vanilla, as research proposes for `stars_before > 0` (assumption 5). | Clearing stars would make hideouts a free escape. | In-game: I get 2 stars at a store, then fight a hideout, the stars stay and the chase continues. If attribution while already wanted is unavailable, I do the same and the mod stands down to vanilla without clearing the 2 stars. |
| 6 | **Stars on leaving** | Unchanged. Nothing is stored up: leaving never brings stars for earlier immune crimes. | Delayed stars would punish what the game said was fine. | In-game: I clear a hideout with no stars and walk away, no stars appear afterwards. |
| 7 | **Vehicle stolen near a hideout** | Immune only for a vehicle the data lists as owned by that location or its holders. `vehicles` lists specific vehicles (spawn points or placed instances), not models. Any unlisted vehicle is vanilla, wherever it's parked and whoever drives it, including a civilian car inside a hideout, one a gang member drives, or one of the same model as a listed vehicle. Carjacking a civilian is vanilla. | The owner decides, not the driver. | In-game: I steal a listed gang car inside, no stars; I steal a civilian car a gang member drives, stars as vanilla. I steal a civilian car parked inside a hideout, police respond and stars appear as vanilla. I steal a civilian car of the same model as a listed gang car, stars as vanilla. |
| 8 | **Mixed-use block** | Per location, never per block. | Blocks are too coarse. | In-game: I rob the store beside a hideout, police respond as vanilla. |
| 9 | **Mission-scripted wanted levels** | Never overridden. During a story mission or scripted random event the mod stands down; if it can't tell, it stands down. | Authored content can break if changed. | Fakegame: I enable the mod, `mission on`, `wanted 2`, `check wanted` shows 2. In-game: I play a mission that gives stars, they behave as vanilla. I commit a crime during a scripted random event at a hideout, police and stars behave as vanilla. |
| 10 | **Attacking police near a criminal location** | Vanilla. | Paid cops never ignore attacks on themselves. | In-game: I shoot a cop beside a hideout, stars and response as vanilla. |
| 11 | **Explosion damages a legit business next door** | Vanilla if a legit business is harmed, a civilian is killed, or a civilian outside the criminal location is harmed. Non-lethal harm to civilians at the criminal location, and damage limited to the criminal site, are immune. The criminal fight itself stays immune (edge 2). | Collateral harm to a paying customer is what cops are paid for. | In-game: I blow up a gang car inside a hideout, no stars; I blow up the store next door, stars as vanilla. I cause an explosion in a hideout that only wounds a civilian there, no stars or police come; an explosion there that kills a civilian, stars as vanilla. |
| 12 | **Death, arrest, character switch, reload, save/load** | Immunity ends and is recomputed. A running grace timer is discarded. Nothing carries over or goes into the save; menu settings persist. | Stateless. | Fakegame: I `die` and `revive` during immunity, then `reload`, nothing stays suppressed. In-game: I save and load mid-fight, immunity is recomputed and the grace timer is gone. |
| 13 | **Mod off, or *Turn Everything Off*** | Vanilla at once; held suppression is released. | The normal game is always recoverable. | Fakegame: I run `auto mod-off` and `auto effects-off`, nothing is left behind. |

---

## 1a. Global rule: brawls

Bryan decided that **non-lethal fights with NPCs never give stars, anywhere. Killing an NPC still gives stars.** This rule is separate from criminal-location immunity and doesn't depend on location classification. It only adds immunity: it doesn't remove immunity that section 1 already gives. The master switch and the "Brawls don't draw stars" toggle must both be on. Story missions and scripted random events still stand the mod down (edge 9).

- **Non-lethal means** unarmed or melee fighting that doesn't kill the NPC. Shooting someone or hitting them with a vehicle is vanilla, even if they survive, unless section 1 independently gives immunity.
- **Cops are excluded.** Attacking a cop always gets a response (question 5, edge 10).
- **Only the brawl itself** loses its stars. Robbery or any other crime against a legit business still brings police as normal.
- If the mod can't identify the NPC, the kind of attack, or which action raised the stars, that action is vanilla.

| Brawl edge case | Behaviour | Check |
|---|---|---|
| **Brawl turns into a death** | No stars during the brawl; vanilla stars only when the NPC dies. | In-game: I punch a civilian on the street, no stars; I keep punching until the civilian dies, stars appear only at the death. |
| **Player already has stars** | Existing stars are kept. The brawl adds none and lowers none. | In-game: I get 2 stars by robbing a store, then punch a civilian without killing them, I still have 2 stars. |
| **Witness calls the police** | No stars come from a witness's call about a brawl. | In-game: I punch a civilian, a witness calls the police, and the civilian survives; no stars or police come from the call. |
| **Brawl inside a legit shop** | No stars for the brawl. Robbing the shop or damaging the store still brings vanilla police. | In-game: I punch a customer in a legit shop without killing them, no stars; I then rob that shop, or in another run damage it, police respond as vanilla. |
| **Brawl with a cop** | Vanilla. | In-game: I punch a cop without killing them, stars and police as vanilla. |

Fallbacks are in assumptions 5 and 14. Existing-star fallbacks work as in assumption 5: if an increase can't be attributed while the player is already wanted, the mod stands down and leaves existing stars alone.

---

## 2. Feedback

Alternatives: nothing (silence could mean ignored, slow or broken), world cues (in-world but unreliable), a phone card (funny but easy to miss in a fight) and a debug overlay (for testing). A HUD notice is clear and looks native.

**Decided by Bryan: a HUD notice by default, the phone card optional, plus one line when first enabled.**

- **Notice (default):** one short game-style notice the first time immunity applies in an encounter. It uses `KEROSENE_GAME_NOTICE` (API 1.4, **Kerosene 0.15.0**). On the project's minimum, **Kerosene 0.13.5**, it falls back to Kerosene's corner `notify` (API 1.0) or ViceHook's `showNotification`.
- **When immunity ends, no stars arrive for earlier immune crimes** (edge 6). Stars appear only if the player then commits a vanilla crime, and those stars are their own feedback.
- **Phone:** the game's text-message card (`hudTextCard`) from a fictional contact. Display only; nothing is stored.
- **Off:** nothing, for players who want pure observation.
- **First enable:** *"Corrupt Cops: the cops only protect who pays them. Criminal turf doesn't pay."*

### Tone and flavor text

Deadpan, cynical, satirical, in GTA's voice: corruption run like a business, with paperwork and customer service. Cops are lazy professionals, not cartoon villains. One line, about 80 characters at most; imply the mechanic. No real brands, real people or game lines; two or three variants per moment. Punch at institutions and greed, never at real groups of people.

- **Notices:** "No units dispatched. This address isn't on the payroll." / "Local precinct has no record of this business. Or any interest."
- **Phone card, from "Precinct (Do Not Save)":** "Heard shots at the old stash house. Anyway, lunch." / "We only protect paying customers. You know how it is."
- **Dispatch chatter** (later extra): "Dispatch: disturbance at the gang house. Units, disregard. Again." / "Dispatch: silent alarm at the jewelry store. Everyone, and bring the good car."

---

## 3. Proposed Kerosene menu page for Phase 1

**Addons > Corrupt Cops.** Rows use `add_toggle`, `add_int`, `add_list`, `add_action`, `add_header` and `add_info` (`KEROSENE-ADDONS.md`, "Calls"). "Saved" means `item_set_saved`. The master switch starts **off**, as Bryan decided, per the kit rule that anything changing the game starts off. The README must say so.

| Row | Type | Default | Range / options | Saved | Help line |
|---|---|---|---|---|---|
| Corrupt Cops enabled | Toggle | Off | On / Off | Yes | "Police ignore crimes against criminal-owned places." |
| Gang hideouts | Toggle | On | On / Off | Yes | "Ignore crimes at gang hideouts and compounds." |
| Criminal businesses | Toggle | On | On / Off | Yes | "Ignore crimes at drug sites, stash houses and chop shops." |
| Brawls don't draw stars | Toggle | On | On / Off | Yes | "Non-lethal unarmed and melee fights give no stars anywhere, except with cops." |
| Spillover radius | Number | 40 m | 0–150 m, step 5 | Yes | "How far outside a criminal place the fight can spill and still be ignored." |
| Spillover grace time | Number | 10 s | 0–60 s, step 1 | Yes | "How long after the last attack on the gang the ignore still holds." |
| Strictness | List | Normal | Strict / Normal / Loose | Yes | "Strict: only the core, no spillover. Loose: also their grounds and owned vehicles." |
| Feedback | List | Notice | Off / Notice / Phone | Yes | "How the mod tells you the cops aren't coming." |
| Debug overlay | Toggle | Off | On / Off | Yes | "Show the current location, its class, the reason and immunity." |
| Reset to defaults | Button | – | – | – | "Put every Corrupt Cops setting back to its default." |
| Current location | Live text | – | – | – | e.g. "Old cannery: Criminal (gang hideout)" |
| Immunity | Live text | – | – | – | e.g. "Immune: target is criminal-owned" |

- **Brawls toggle:** "Brawls don't draw stars" is gated under the master switch. It has no effect while "Corrupt Cops enabled" is off, which is its default (question 1). When the master switch is on, the brawl toggle's default On applies Bryan's rule. Turning the brawl toggle off restores vanilla for brawls, without changing criminal-location immunity.
- **Category toggles:** "Gang hideouts" covers only `gang_hideout_raid`. "Criminal businesses" covers `drug_or_stash` and `criminal_business`. Turning a category off makes its places vanilla. An entry whose `category` doesn't match its activity type is vanilla. Keep the two toggles if the data can separate the categories. If it can't, merge them into one saved toggle, **"Criminal targets"** (default on); turning it off makes all criminal locations vanilla.
- **Strictness:** **Strict** counts only the core bounds, and **spillover is off** whatever the radius and grace time. **Normal** adds grounds and spillover as set. **Loose** also adds vehicles the data lists as owned by the location or its holders, just outside; civilian cars never count, whoever drives them. No setting makes cops immune. Civilians are immune only to non-lethal harm at an enabled criminal location (edge 2), within the bounds that Strictness allows.
- A radius of 0 means no spillover. Saved labels must be unique on the page and never renamed.
- The debug overlay is a HUD widget (API 1.3, Kerosene 0.13.5), movable and hidden in clean recording mode. It shows location id, class, activity type, reason, target class, immunity, spillover distance, grace timer and wanted level (`police.heat`, API 1.4 / Kerosene 0.15.0, or `GET_PLAYER_WANTED_LEVEL` on 0.13.5).
- Leave room for a Phase 2 "Payoffs" section.

```
┌─ Corrupt Cops ───────────────────────────┐
│ Corrupt Cops enabled              [OFF]  │
│ Gang hideouts                      [ON]  │
│ Criminal businesses                [ON]  │
│ Brawls don't draw stars            [ON]  │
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
```

---

## 4. Phase 2 sketch: the pay-off mechanic

Pay the cops a cut of a legit job and they treat that business like a criminal one.

**Flow:** before a legit job, the player opens "Arrange protection", picks a scope, sees the price, and pays up front where possible (Bryan's decision, question 10). While it lasts, crimes against the covered business count as criminal-owned: "All units: that one's been taken care of."

| Scope | Duration | Suggested price |
|---|---|---|
| One business | The job, or 1 in-game day | 20% of `est_take` |
| One district | A few in-game hours | 35% of the highest covered `est_take` |
| Citywide | Under an hour | 50% of the highest covered `est_take` |

**Price estimate.** The price is the scope's percentage of the location's `est_take`, shown before the player pays. If the location has none, use the default for its activity type. District and citywide offers use the highest estimate among the covered businesses. If neither estimate exists, quote the percentage before the job and collect it from the actual take afterward.

**If the take differs.** No refund if the actual take is smaller, or if nothing is taken. Up to 150% of the estimate, accept the difference. Above 150%, the cops ask for their cut: a one-time surcharge of the same percentage on the amount above 150%. Show this rule before purchase. If the player can't pay the surcharge, it's recorded as a debt that blocks new payoffs until paid; protection isn't revoked afterward and no stars are added. Example: estimated take $1,000, prepaid 20% = $200; a take of $2,000 costs another 20% × $500 = $100.

**Failures:** not enough cash, refused and nothing taken; underpaying (if haggling exists), the cops take it and come anyway; a rare honest cop reports the deal; expiry mid-job, warned shortly before; a payoff never clears existing stars.

**Data model (Phase 1 lays the groundwork):**

- **Format:** one JSON file, `locations.json`, in the addon's data folder, with top-level `schema_version` (starting at 1). The approved activity-type list is compiled into the mod, not stored here.
- **Migration:** older versions are upgraded on load. A newer `schema_version` than the mod knows is ignored, and everything is vanilla.
- **Location ids** are stable curated slugs (e.g. `old_cannery`), never runtime interior indices, and never reused or renamed, because payoffs refer to them.
- **Canonical field names:** each entry holds `id`, `class`, `category` (`hideout` or `criminal_business`), `activity_type`, `reason`, `faction` (holder relationship groups), `bounds` (core and grounds, including the coordinate volume) and `vehicles` (specific vehicles owned by the location or its holders, identified by spawn point or placed instance, never by model, so a civilian car of the same model stays vanilla). These, plus `schema_version`, are canonical and replace research's `schema`, `classification`, `match.volume` and `triggers.holder_relationship_groups`.
- **Matcher keys:** each entry also has `match.robbery_location_hash`, `match.interior_name_hash` and `match.room_key`, from research.
- **Take estimates:** Phase 2 adds optional `est_take` (whole dollars) to each location, and top-level `est_take_by_activity` defaults keyed by activity type, including legit types. Every payable legit location needs one of the two for an up-front price. Adding these optional fields keeps `schema_version` 1; Phase 1 ignores them.
- **Payoffs** are stored per save slot in their own file, not the addon's global `values.ini`, which would carry across saves. Each expires in game time and stores `quoted_est_take`, `percent`, `paid`, and any surcharge or debt.
- **Scopes:** a payoff is an override record with `scope` = `location` (+ location id), `district` (+ district id) or `citywide`, not a flag on single locations.

Phase 2 could also add a curated `front` flag to make listed fronts immune, but only if the game first tells the player which places are fronts.

**Phase 1 decisions that keep this open:** immunity uses the target's **effective class** = base class + active overrides (none in Phase 1); feedback is one channel with a style setting; existing stars are never cleared.

---

## 5. Assumptions for Völund to confirm

Status cites research (PR #2). Research ran nothing in the real game, so even answered items need an in-game check.

| # | The design assumes the mod can… | Fallback if not |
|---|---|---|
| 1 | Tell which location or interior a crime is at. **Answered on paper: research (a), (b), lookup order.** | Curated bounds in the data file; no match means vanilla. |
| 2 | Classify a location as legit, criminal or public. **Answered: research (b); no engine ownership flag, so use the curated file.** | Curated data file filtered by the compiled activity-type policy (section 1). Both `class` and `activity_type` must allow immunity; otherwise vanilla. |
| 3 | Identify the **target** of a crime, not just the player's position. **Partial: research (a) has incident and damage data; overlapping crimes remain open.** | If the target can't be identified, the crime is vanilla. Position may narrow immunity but never grants it. If the target is unidentified, edges 2, 7 and 10 stay vanilla. |
| 4 | Tell criminals from civilians and police, and tell a civilian kill from non-lethal harm. **Partial: research (b); relationship groups are untested.** | Treat every ped not listed as a holder as a civilian. If a civilian death can't be distinguished from a wound, that civilian harm is vanilla. |
| 5 | Stop wanted level rising for specific crimes without clearing held stars, including when the player already has stars. **Partial: research (c) proposes a script block; per-crime attribution is open. Völund to confirm or align: research at `4440dfd` stands down fully when `stars_before > 0`, whereas edge 5 is the design intent.** | Lower the level only when the increase is known to come from an immune crime, and never raise it. `KEROSENE_EVENT_WANTED_CHANGED` gives only `level` and `was`, so without another way to attribute the increase, that encounter is vanilla. Never reset to a remembered level. If the player is already wanted and the increase can't be reliably attributed to the immune crime, stand down fully for that encounter, as research does, leaving held stars unchanged. |
| 6 | Stop dispatch for those crimes. **Partial: research (c); dispatch natives are mostly unverified.** | If stars are suppressed but cops still arrive, record a known limitation: the README's "police don't show up" isn't fully met. If dispatch can only be stopped globally, hiding a legit crime too, that encounter is vanilla. |
| 7 | Stop a witness reporting a crime at a criminal location. **Partial: research (a) lists witness checks; research (c) clears reports.** | As 5: undo the increase only if known to come from the immune crime; otherwise vanilla for that encounter. |
| 8 | Know when a mission or scripted random event runs. **Partial: research (b) covers story missions, not scripted random events.** | If unknown, stand down. |
| 9 | Tell whether a vehicle belongs to a criminal location. **Open: research doesn't cover vehicle ownership.** | Only specific vehicles the data lists as owned count; matching only a model doesn't. Any unlisted vehicle is vanilla, wherever it's parked. |
| 10 | Show `KEROSENE_GAME_NOTICE` (Kerosene 0.15.0) and `hudTextCard` (ViceHook 0.33.0+). **Not in research; see Kerosene and kit docs in section 2.** | On Kerosene 0.13.5, corner `notify`; drop "Phone" if the card is missing. |
| 11 | Draw the debug overlay as a HUD widget (API 1.3). **Not in research; see section 3.** | Show the same fields as Status rows. |
| 12 | Release every change on disable, *Turn Everything Off* and unload. **Answered on paper: research (c), "Restoring normal behaviour".** | Required regardless; if unsure, don't hold suppression across frames. |
| 13 | Tell which save slot is loaded, for Phase 2 payoffs. **Open: research (c) covers saves only for releasing suppression.** | Keep payoffs for the session only. |
| 14 | Suppress stars for brawls (section 1a) without blocking other crimes that happen at the same time, and tell unarmed or melee hits from gunfire and vehicle hits. **Open: Völund to confirm.** | If the mod can't attribute each increase, that encounter is vanilla. Never lower stars except for an increase known to come from a non-lethal brawl or another immune crime; never raise them. |


**Still to align in research:** include scripted random events in the mission gate; use the canonical field names (section 4); add vehicle ownership; and say that research (a)'s use of the player's position, when incident coordinates fail, may narrow immunity but never grants it. Völund also needs to confirm or align held stars: edge 5 is the design intent, and research's stand-down when `stars_before > 0` (at `4440dfd`) is only the fallback.

---

## 6. Decisions and open questions for Bryan

1. **Master switch default. Decided:** off, per the kit; say so in the README (section 3).
2. **Front businesses. Decided:** a legit-looking criminal front is legit in Phase 1, with no curated exception (edge 4). A front flag could return in Phase 2.
3. **Civilians hurt at a criminal location. Decided:** only killing a civilian brings vanilla police; non-lethal harm there keeps immunity (edges 2 and 11).
4. **Existing stars. Decided:** keep them when entering a criminal location (edges 5–6).
5. **Attacking police. Decided:** always a response, even on criminal turf (edge 10).
6. **Spillover. Decided:** 40 m and 10 s as starting values, adjustable (edge 1).
7. **Feedback. Decided:** a short notice once per encounter by default, with Phone and Off options (section 2).
8. **Phone sender. Decided:** the fictional "Precinct (Do Not Save)" (section 2).
9. **Category toggles. Decided:** separate toggles: hideout raids under "Gang hideouts", drug or stash locations and criminal businesses under "Criminal businesses". If the data can't separate them, merge into "Criminal targets" (section 3).
10. **Phase 2 timing. Decided:** pay up front where possible, with the price scaled to the estimated possible take. The estimate and variance rules are in section 4.
11. **Activity-type list. Still open:** are `gang_hideout_raid`, `drug_or_stash` and `criminal_business` the full Phase 1 list, and which locations go under each? Phase 1 keeps these three compiled types while Bryan reviews a first-pass classification.
12. **Global brawls. Decided by Bryan:** non-lethal unarmed or melee fights with NPCs never give stars, anywhere; cops and deaths are excluded (section 1a).
