# Corrupt Cops: Phase 1 design (legit vs criminal policing)

*Bragi (UX/design), revision 5, recording Bryan's answers and Forseti's round-3 notes. Nothing here is built or tested in the game.*

## What it does

In free roam, the police only protect the businesses that pay them. Rob a **legit** business and the police respond as usual. Hit a **criminal-owned** place, such as a gang hideout, and no police come and you get no wanted stars. Separately, non-lethal brawls with NPCs other than cops never give stars, anywhere (section 1a). The mod never adds stars, never clears stars you already have, and never touches a mission's wanted level.

This doc covers what the player sees, not the engine mechanism. Research below means Völund's `docs/research-phase1.md` (PR #2, `4440dfd`); section 5 cites it. It follows the kit at `vilaherba-design/gta6-mod-team` `2ea35dd`.

---

## 1. Phase 1 player experience

### The rule the player learns

> **The cops come for the people who pay them. Criminals don't pay.**

- **Who you hit decides, not where you stand.** A crime is judged by its target: the business robbed, the people shot at, the car stolen. Position can only narrow immunity (inside the location, or within spillover). Position alone never grants it. **Bryan's decision (Jan 1, 2027):** attacking a ped whose faction matches a row's listed gang faction, while inside that row's verified bounds (`verification: "verified"`, including `verified_for: "bounds"`), resolves to that row and grants immunity under the normal rules. **Bryan's later decision (Jan 1, 2027):** "Yes, attacking listed gang members is star-free anywhere." A ped whose faction is in the union of sourced factions on criminal rows is immune anywhere, lethal or not, any weapon, while **Gang members anywhere** is on. Off falls back to site-only gang+area.
- **When in doubt, vanilla, except Bryan's later fail-open rulings.** If the mod can't identify or classify the target, the game behaves as usual. A surprise police response is normal GTA; an unexplained missing one feels broken. **Bryan's decision (Jan 2, 2027, 18:02):** "let's have less stars rather than more. So if we can't tell, just allow it." Ambiguous loot, an unknown weapon group, and an unknown or keyless brawl target are immune. **Bryan's decision (Jan 2, 2027, 18:03):** "Unreadable cop status should fail open, no stars." A victim whose cop native cannot be read is treated as not a cop. A native that reads true, or a Cop or GuardLaw role, stays vanilla.
- **Bryan approved the inverted default on Jan 2, 2027 at 21:28.** With the master switch on, stars come only from a confirmed cop, a known legit or public key, or a mission or scripted event. Everything else is immune, including civilian kills. Unknown places, keyless targets, unknown roles and unlisted factions never veto immunity.
- **Clothes don't matter.** The player's disguise or uniform never changes the target's class.

### What counts as legit or criminal-owned

| Class | Meaning to the player | Examples (types, not confirmed locations) | Police |
|---|---|---|---|
| **Legit** | A business that looks lawful, with customers and a till | Convenience stores, gas stations, banks, jewelry stores, bars, gun shops, pawn shops, payday lenders, strip clubs, car dealers, Pay 'n' Spray | Vanilla |
| **Criminal-owned** | A place the game shows as run by criminals, or a flagged front (edge 4) | Gang hideouts, curated stash locations, drug labs, chop shops, gang-used warehouses and shipping sites, Kamar Devon Community Center, San4San studio, back-alley fences | None, no stars |
| **Public** | Not a business | Streets, beaches, parks, homes, police stations, player garages, safehouses and other player-owned property | Vanilla |
| **Unknown** | The mod can't classify it | Anything not in the data | Vanilla |

**Classification policy.** Research finds no reliable engine flag for ownership, so the curated data file (section 4) is the source of truth. Bryan approved a fixed list of criminal activity types as the alternative: `gang_hideout_raid`, `drug_or_stash` and `criminal_business`. This list is **compiled into the mod** and applied as policy to each entry's `activity_type`; the data file can't extend it. Bryan closed question 11: Phase 1 keeps these three types.

A place is immune only if its `class` is `criminal` **and** its `activity_type` is on that approved list. If the two disagree, or either is missing, it's vanilla.

**Other classification decisions (Bryan).** `drug_or_stash` covers curated stash locations only; loose drug caches are vanilla. A gang vehicle takes its home location's type and category, but only if it is a specific vehicle listed in that location's `vehicles` (edge 7). Attacking a back-alley fence counts as criminal (`criminal_business`) when that fence is a curated entry; fences operating through public-facing shops stay legit unless edge 4's override applies. Player garages and safehouses are vanilla.

**Lookup order**, from research, "Recommended approach and fallback order":

1. Mission / random-event gate: a story mission, a scripted random event, or unknown state → vanilla.
2. Identify the crime target. If it can't be identified → vanilla.
3. Data-file match by the target's robbery-location hash.
4. Data-file match by interior name hash. A non-front criminal row with `match.room_optional` true matches by interior alone. The four fronts still need their own room.
5. If the robbery-location hash or interior matches a legit or other non-criminal row, that wins and the crime is vanilla.
6. Data-file match by verified bounds, only when the target is an identified holder of that row's listed gang faction. Unknown or `0x0` faction never matches. Bounds still narrow a hash or interior match. Overlapping criminal bounds keep only rows whose faction list matches; if two still match, the nearest centre wins, or vanilla if the distances are equal.
7. Required holder / owner verification. A listed script hash may confirm the activity but never classifies alone.
8. Class and activity policy: immune only if both allow it.
9. Unknown → vanilla.

Research owns the detection mechanics. This design requires only that any miss falls through to vanilla, and that finding the location never grants immunity by itself: the crime's target must still be identified and criminal. The exception is non-lethal harm to civilians at a criminal location (edge 2).

### Decision table

| Target of the crime | Where | Result |
|---|---|---|
| Legit business | Anywhere | Vanilla |
| Criminal place, or the criminals holding it | Inside or on its grounds | **Immune** |
| Listed gang holder of a verified criminal row | Inside that row's verified bounds, with no legit hash or interior | **Immune** (Bryan, Jan 1, 2027) |
| Ped whose faction is in the sourced criminal union | Anywhere, any weapon, lethal or not, while Gang members anywhere is on | **Immune** (Bryan, Jan 1, 2027) |
| The same criminals, same fight | Just outside, within spillover | **Immune** |
| Target not identified | Anywhere | Vanilla |
| Non-lethal harm to civilians or bystanders | At an enabled criminal location | **Immune** (edge 2) |
| Unarmed fist fight or melee-weapon fight with a non-cop NPC who survives | Anywhere | **No stars** (section 1a) |
| Civilians killed | Anywhere | Vanilla |
| Civilian vehicles | Anywhere | Vanilla |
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
| 4 | **Legit front run by criminals** | By default, a business that looks legit is legit. A curated row overrides this only if all three hold: `class` is `criminal`, `activity_type` is on the approved list, and `illegal_operation` is `true`, with `reason` noting that the game itself lists the place as an **Illegal Operation**. The override covers the whole location, not a split. Bryan marked Exotic Animals Front, Cigar Import Front, Gas Station Meth Front and Backroom Weed Front this way. Killing a civilian and attacking cops still follow edges 2 and 10. | Players can't see secret ownership, but these places are marked by the game. | In-game: I rob an unflagged legit-looking front, police respond as vanilla. I attack any part of one of the four flagged fronts, no stars or police come for crimes against that location. With a test entry missing any one of the three conditions, robbing that front is still vanilla. |
| 5 | **Stars held on entering** | Kept. No new stars for crimes against the location, but a chase under way continues. This is the intended design. **Fallback:** if the engine can't reliably attribute a star increase to the immune crime while the player is already wanted, the mod stands down to vanilla, as research proposes for `stars_before > 0` (assumption 5). | Clearing stars would make hideouts a free escape. | In-game: I get 2 stars at a store, then fight a hideout, the stars stay and the chase continues. If attribution while already wanted is unavailable, I do the same and the mod stands down to vanilla without clearing the 2 stars. |
| 6 | **Stars on leaving** | Unchanged. Nothing is stored up: leaving never brings stars for earlier immune crimes. | Delayed stars would punish what the game said was fine. | In-game: I clear a hideout with no stars and walk away, no stars appear afterwards. |
| 7 | **Vehicle stolen near a hideout** | Immune only for a vehicle the data lists as owned by that location or its holders, and it takes that home location's type and category. `vehicles` lists specific vehicles (spawn points or placed instances), not models. Any unlisted vehicle is vanilla, wherever it's parked and whoever drives it, including a civilian car inside a hideout, one a gang member drives, or one of the same model as a listed vehicle. Carjacking a civilian is vanilla. | The owner decides, not the driver. | In-game: I steal a listed gang car inside, no stars; I steal a civilian car a gang member drives, stars as vanilla. I steal a civilian car parked inside a hideout, police respond and stars appear as vanilla. I steal a civilian car of the same model as a listed gang car, stars as vanilla. |
| 8 | **Mixed-use block** | Per location, never per block. | Blocks are too coarse. | In-game: I rob the store beside a hideout, police respond as vanilla. |
| 9 | **Mission-scripted wanted levels** | Never overridden. During a story mission or scripted random event the mod stands down; if it can't tell, it stands down. | Authored content can break if changed. | Fakegame: I enable the mod, `mission on`, `wanted 2`, `check wanted` shows 2. In-game: I play a mission that gives stars, they behave as vanilla. I commit a crime during a scripted random event at a hideout, police and stars behave as vanilla. |
| 10 | **Attacking police near a criminal location** | Vanilla. | Paid cops never ignore attacks on themselves. | In-game: I shoot a cop beside a hideout, stars and response as vanilla. |
| 11 | **Explosion damages a legit business next door** | Vanilla if a legit business is harmed, a civilian is killed, or a civilian outside the criminal location is harmed. Non-lethal harm to civilians at the criminal location, and damage limited to the criminal site, are immune. The criminal fight itself stays immune (edge 2). | Collateral harm to a paying customer is what cops are paid for. | In-game: I blow up a gang car inside a hideout, no stars; I blow up the store next door, stars as vanilla. I cause an explosion in a hideout that only wounds a civilian there, no stars or police come; an explosion there that kills a civilian, stars as vanilla. |
| 12 | **Death, arrest, character switch, reload, save/load** | Immunity ends and is recomputed. A running grace timer is discarded. Nothing carries over or goes into the save; menu settings persist. | Stateless. | Fakegame: I `die` and `revive` during immunity, then `reload`, nothing stays suppressed. In-game: I save and load mid-fight, immunity is recomputed and the grace timer is gone. |
| 13 | **Mod off, or *Turn Everything Off*** | Vanilla at once; held suppression is released. | The normal game is always recoverable. | Fakegame: I run `auto mod-off` and `auto effects-off`, nothing is left behind. |

---

## 1a. Global rule: brawls

Bryan decided that **non-lethal fights with NPCs never give stars, anywhere. Killing an NPC still gives stars.** This rule is separate from criminal-location immunity and doesn't depend on location classification. It only adds immunity: it doesn't remove immunity that section 1 already gives. The master switch and the "Brawls don't draw stars" toggle must both be on. Story missions and scripted random events still stand the mod down (edge 9).

- **Non-lethal means** unarmed fist-fighting, or a melee weapon such as a bat, brass knuckles or a knife, where the NPC survives. **Bryan's decision (Jan 2, 2027):** "If I brawl with a melee weapon like a baseball bat or brass knuckles, let's make sure that doesn't get stars." Firearms, throwables, explosives and vehicle hits stay vanilla, even if the victim survives, unless section 1 independently gives immunity. Classify by weapon group. Unarmed is its own group. **Bryan's decision (Jan 2, 2027, 18:02):** an unknown weapon or an unreadable group during a brawl-type attack is immune. Bryan accepted that an unknown firearm group could slip through under the same rule. A weapon that reads as a firearm, or as a throwable or explosive, stays vanilla.
- **Cops are excluded.** Attacking a cop always gets a response (question 5, edge 10). An on-duty cop is vanilla. An off-duty or undercover cop is vanilla for a fist fight only if the cop native reads true; if it reads false, record that and take it back to Bryan. Private security guards count as regular NPCs unless the engine classifies them as law enforcement, in which case they're vanilla (assumption 16).
- **Bryan's decision (Jan 1, 2027):** for this brawl rule only, every victim is eligible for no-stars except cops. If `_IS_PED_A_COP` (`0xCC532654BF7AE433`) reads true, vanilla. Any other victim, including unknown role or unknown relationship group such as `0x2836dad`, gets no stars for a non-lethal fist fight. **Bryan's decision (Jan 2, 2027, 18:03):** if the cop native cannot be read, treat the victim as not a cop, so no stars. A victim the native reads as a cop, or with the Cop or GuardLaw role, stays vanilla even if the native is unreadable.
- **Only the brawl's own stars are suppressed.** Mugging, pickpocketing, robbery, or stealing a knocked-down NPC's car is vanilla, as is any other crime against a legit business. If the mod can't separate those stars from the brawl's, the whole encounter is vanilla.
- **Tracking victims.** Track each brawl victim from the first punch until the encounter ends. Once the player is more than 50 m from every tracked victim, or is out of combat with all of them, start a **60-second** countdown; another punch cancels it. The encounter ends when the countdown expires. Sixty seconds is long enough to cover a victim who falls, drifts into traffic, drowns or bleeds out after the fight, and long enough that walking away doesn't hide the death, but short enough that an unrelated death much later isn't blamed on the player.
- **Deaths.** Any death of a tracked victim during that window counts as a brawl death and gets vanilla stars, whatever the immediate cause. If section 1 independently gives immunity for that NPC, that immunity remains. Lift brawl suppression immediately so the game responds as normal. If the mod can't tell whether the victim died (for example, the victim disappears before the encounter ends), or can't attribute the death, the whole brawl is vanilla. Suppression must not prevent the game from registering a later death or restoring vanilla stars.
- If the mod can't identify the kind of attack, or which action raised the stars, that action is vanilla. An unknown NPC role stays vanilla except for the non-lethal brawl rule. A cop native that reads true stays vanilla. An unreadable cop native is treated as not a cop (Bryan, Jan 2, 2027, 18:03).

| Brawl edge case | Behaviour | Check |
|---|---|---|
| **Brawl turns into a death** | No stars during the brawl; vanilla stars only when the NPC dies. | In-game: I punch a civilian on the street, no stars; I keep punching until the civilian dies, stars appear only at the death. |
| **Victim dies indirectly** | Any tracked victim's death before the encounter ends is vanilla. | In-game: I punch an NPC into traffic and a car kills them, stars appear. I knock an NPC down and they die some seconds later, stars appear. |
| **Theft during a brawl** | Theft with a robbery hash is vanilla; only the brawl's own stars are suppressed. | In-game: I knock down an NPC and steal their car, stars appear for the theft. I punch an NPC and mug or pickpocket them, stars as vanilla. |
| **Accepted gap: keyless vehicle during a brawl** | A keyless damaged car during a held outdoor brawl is ignored, the same way as a bump. Bryan accepted at 14:55 that a mugging or car theft during an outdoor brawl can go unpunished. That also fits the 18:02 fail-open rule, because the mod cannot tell a bump from a steal when the car has no robbery or interior key. | In-game: I punch a civilian, then damage a nearby car with no robbery key, no stars. |
| **Melee weapon** | No stars if the victim survives and is not a cop. A melee kill is vanilla. | In-game: I hit a civilian on the street with a bat or knife without killing them, no stars. I keep hitting until they die, stars appear. |
| **Player already has stars** | Existing stars are kept. The brawl adds none and lowers none. | In-game: I get 2 stars by robbing a store, then punch a civilian without killing them, I still have 2 stars. |
| **Witness calls the police** | No stars come from a witness's call about a brawl. | In-game: I punch a civilian, a witness calls the police, and the civilian survives; no stars or police come from the call. |
| **Brawl inside a legit shop** | No stars for the brawl. Robbing the shop or damaging the store still brings vanilla police. | In-game: I punch a customer in a legit shop without killing them, no stars; I then rob that shop, or in another run damage it, police respond as vanilla. |
| **Brawl with a cop** | An on-duty cop is vanilla. An off-duty cop is vanilla only if the cop native reads true; otherwise record the reading and take it back to Bryan. | In-game: I punch an on-duty cop without killing them, stars and police as vanilla. I punch an off-duty cop and record `copnative`; vanilla only if it reads 1. |
| **Unknown non-cop fist fight** | No stars if the cop native reads false or cannot be read. Bryan, Jan 2, 2027, 18:03. | In-game: I punch an NPC whose relationship is unknown and whose cop native reads false or cannot be read, no stars. |
| **Unknown weapon group** | No stars during a brawl-type attack. Bryan accepted the firearm-group slip-through. A known gun or throwable stays vanilla. | In-game: I hit a civilian with a weapon whose group cannot be read, no stars. I hit them with a gun, stars. |
| **Loot a downed non-cop** | If unconscious loot and corpse loot cannot be told apart, or the alive/dead state cannot be read, no stars on a non-cop. A known corpse stays vanilla. A cop stays vanilla. | In-game: I loot a knocked-out civilian, no stars. I loot a dead civilian, stars. I loot a cop, stars. |

Fallbacks are in assumptions 5 and 14–16. Existing-star fallbacks work as in assumption 5: if an increase can't be attributed while the player is already wanted, the mod stands down and leaves existing stars alone.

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
| Brawls don't draw stars | Toggle | On | On / Off | Yes | "Non-lethal fights and melee weapons give no stars. This toggle also covers looting a knocked-out non-cop." |
| Gang members anywhere | Toggle | On | On / Off | Yes | "Listed gang members are ignored anywhere. Off keeps gang fights site-only." |
| Spillover radius | Number | 40 m | 0–150 m, step 5 | Yes | "How far outside a criminal place the fight can spill and still be ignored." |
| Spillover grace time | Number | 10 s | 0–60 s, step 1 | Yes | "How long after the last attack on the gang the ignore still holds." |
| Strictness | List | Normal | Strict / Normal / Loose | Yes | "Strict: only the core, no spillover. Loose: also their grounds and owned vehicles." |
| Feedback | List | Notice | Off / Notice / Phone | Yes | "How the mod tells you the cops aren't coming." |
| Debug overlay | Toggle | Off | On / Off | Yes | "Show the current location, its class, the reason and immunity." |
| Presence log | Toggle | On | On / Off | Yes | "Read-only nearby-ped counts. Logs only while Debug overlay is on." |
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
| One business | 1 in-game day | 20% of `est_take` |
| One district | A few in-game hours | 35% of the highest covered `est_take` |
| Citywide | Under an hour | 50% of the highest covered `est_take` |

**Coverage.** One payoff covers the location for its whole paid window, including repeat robberies of the same place. Once it expires, the place needs a new payment. District and citywide payoffs work the same way within their scope. For a window covering several robberies, settle any surcharge on the combined take.

**Price estimate.** The price is the scope's percentage of the location's `est_take`, shown before the player pays. If the location has none, use the default for its activity type. District and citywide offers use the highest estimate among the covered businesses. If neither estimate exists, quote the percentage before the job and collect it from the actual take afterward.

**If the take differs.** No refund if the actual take is smaller, or if nothing is taken. Up to 150% of the estimate, accept the difference. Above 150%, the cops ask for their cut: a one-time surcharge of the same percentage on the amount above 150%. Show this rule before purchase. If the player can't pay the surcharge, it's recorded as a debt that blocks new payoffs until paid; protection isn't revoked afterward and no stars are added. Example: estimated take $1,000, prepaid 20% = $200; a take of $2,000 costs another 20% × $500 = $100.

**Failures:** not enough cash, refused and nothing taken; underpaying (if haggling exists), the cops take it and come anyway; a rare honest cop reports the deal; expiry mid-job, warned shortly before; a payoff never clears existing stars.

**Data model (Phase 1 lays the groundwork):**

- **Format:** one JSON file, `locations.json`, in the addon's data folder, with top-level `schema_version` (starting at 1). The approved activity-type list is compiled into the mod, not stored here.
- **Migration:** older versions are upgraded on load. A newer `schema_version` than the mod knows is ignored, and everything is vanilla.
- **Location ids** are stable curated slugs (e.g. `old_cannery`), never runtime interior indices, and never reused or renamed, because payoffs refer to them.
- **Canonical field names:** each entry holds `id`, `class`, `category` (`hideout` or `criminal_business`), `activity_type`, `reason`, `faction` (holder relationship groups), `bounds` (core and grounds, including the coordinate volume) and `vehicles` (specific vehicles owned by the location or its holders, identified by spawn point or placed instance, never by model, so a civilian car of the same model stays vanilla). These, plus `schema_version`, are canonical, and research at `4440dfd` uses them.
- **Front override:** an optional `illegal_operation` boolean (default `false`) marks a legit-looking location that the game itself lists as an Illegal Operation; `reason` must say so. It's used only with edge 4's other two conditions. The optional field keeps `schema_version` 1.
- **Matcher keys:** each entry also has `match.robbery_location_hash`, `match.interior_name_hash` and `match.room_key`, from research.
- **Take estimates:** Phase 2 adds optional `est_take` (whole dollars) to each location, and top-level `est_take_by_activity` defaults keyed by activity type, including legit types. Every payable legit location needs one of the two for an up-front price. Adding these optional fields keeps `schema_version` 1; Phase 1 ignores them.
- **Payoffs** are stored per save slot in their own file, not the addon's global `values.ini`, which would carry across saves. Each expires in game time and stores `quoted_est_take`, `percent`, `paid`, and any surcharge or debt. Keep a snapshot for each save, keyed by save slot and save identifier. Loading a save from before the payment means the place isn't paid; reloading the same save keeps the payoff and its remaining game time. If the mod can't match the loaded save to a snapshot, treat the place as unpaid.
- **Scopes:** a payoff is an override record with `scope` = `location` (+ location id), `district` (+ district id) or `citywide`, not a flag on single locations.

There is no separate Phase 2 `front` flag: Phase 1 already uses `illegal_operation` for the game-marked fronts in edge 4.

**Phase 1 decisions that keep this open:** immunity uses the target's **effective class** = base class + active overrides (none in Phase 1); feedback is one channel with a style setting; existing stars are never cleared.

---

## 5. Assumptions for Völund to confirm

Status cites research (PR #2, `4440dfd`), re-checked at that commit. Research ran nothing in the real game, so even answered items need an in-game check.

| # | The design assumes the mod can… | Fallback if not |
|---|---|---|
| 1 | Tell which location or interior a crime is at. **Answered on paper: research (a), (b), lookup order.** | Curated bounds in the data file; no match means vanilla. |
| 2 | Classify a location as legit, criminal or public. **Answered: research (b); no engine ownership flag, so use the curated file.** | Curated data file filtered by the compiled activity-type policy (section 1). Both `class` and `activity_type` must allow immunity; otherwise vanilla. |
| 3 | Identify the **target** of a crime, not just the player's position. **Partial: research (a) has incident and damage data; overlapping crimes remain open.** | If the target can't be identified, the crime is vanilla. Position alone never grants immunity. Bryan decided on Jan 1, 2027 that a listed gang holder inside verified bounds can resolve to that row. If the target is unidentified, edges 2, 7 and 10 stay vanilla. |
| 4 | Tell criminals from civilians and police, and tell a civilian kill from non-lethal harm. **Partial: research (b); relationship groups are untested.** | Treat every ped not listed as a holder as a civilian. If a civilian death can't be distinguished from a wound, that civilian harm is vanilla. |
| 5 | Stop wanted level rising for specific crimes without clearing held stars, including when the player already has stars. **Partial: research (c) proposes a script block; per-crime attribution is open. Völund to confirm or align: research at `4440dfd` stands down fully when `stars_before > 0`, whereas edge 5 is the design intent.** | Lower the level only when the increase is known to come from an immune crime, and never raise it. `KEROSENE_EVENT_WANTED_CHANGED` gives only `level` and `was`, so without another way to attribute the increase, that encounter is vanilla. Never reset to a remembered level. If the player is already wanted and the increase can't be reliably attributed to the immune crime, stand down fully for that encounter, as research does, leaving held stars unchanged. |
| 6 | Stop dispatch for those crimes. **Partial: research (c); dispatch natives are mostly unverified.** | If stars are suppressed but cops still arrive, record a known limitation: the README's "police don't show up" isn't fully met. If dispatch can only be stopped globally, hiding a legit crime too, that encounter is vanilla. |
| 7 | Stop a witness reporting a crime at a criminal location. **Partial: research (a) lists witness checks; research (c) clears reports.** | As 5: undo the increase only if known to come from the immune crime; otherwise vanilla for that encounter. |
| 8 | Know when a mission or scripted random event runs. **Answered on paper: research (a) and (b) gate both story missions and scripted random events.** | If unknown, stand down. |
| 9 | Tell whether a vehicle belongs to a criminal location. **Answered on paper: research (c), "Vehicle ownership"; runtime detection still needs testing.** | Only specific vehicles the data lists as owned count; matching only a model doesn't. Any unlisted vehicle is vanilla, wherever it's parked. |
| 10 | Show `KEROSENE_GAME_NOTICE` (Kerosene 0.15.0) and `hudTextCard` (ViceHook 0.33.0+). **Not in research; see Kerosene and kit docs in section 2.** | On Kerosene 0.13.5, corner `notify`; drop "Phone" if the card is missing. |
| 11 | Draw the debug overlay as a HUD widget (API 1.3). **Not in research; see section 3.** | Show the same fields as Status rows. |
| 12 | Release every change on disable, *Turn Everything Off* and unload. **Answered on paper: research (c), "Restoring normal behaviour".** | Required regardless; if unsure, don't hold suppression across frames. |
| 13 | Tell which save slot is loaded, for Phase 2 payoffs. **Open: research (c) covers saves only for releasing suppression.** | Keep payoffs for the session only. |
| 14 | Suppress stars for brawls (section 1a) without blocking other crimes that happen at the same time, and tell unarmed punches from melee weapons, gunfire and vehicle hits. **Open: Völund to confirm.** | If the mod can't attribute each increase, or can't separate brawl stars from theft or another crime, the whole encounter is vanilla. Never lower stars except for an increase known to come from a non-lethal brawl or another immune crime; never raise them. |
| 15 | Track every brawl victim until the encounter ends (section 1a) and detect their death, including delayed or indirect deaths, while brawl stars are suppressed. **Open: Völund to confirm.** Forseti's review lists `IS_PED_DEAD_OR_DYING`, `GET_PED_CAUSE_OF_DEATH` and `GET_PED_SOURCE_OF_DEATH` as corroborated, not behaviour-checked; research (c) warns that a wanted block may stop new law records. | The whole brawl is vanilla. Lift suppression so the game applies its normal stars for the death. |
| 16 | Tell on-duty, off-duty and undercover cops, and private security guards the engine classifies as law enforcement, from other NPCs. Völund to confirm how guards are classified. **Open.** | For a non-lethal fist fight, unknown role is eligible. Bryan decided on Jan 2, 2027 at 18:03 that an unreadable cop native is treated as not a cop. A native that reads true, or a Cop or GuardLaw role, stays vanilla. Other crimes stay vanilla when the role is unknown. |


**Still to align in research (`4440dfd`):** Völund needs to confirm or align held stars: edge 5 is the design intent, and research's stand-down when `stars_before > 0` is only the fallback. Research (b), lines 173 and 191, still treats non-lethal harm to civilians inside a criminal location as vanilla; Völund would need to align that with Bryan's Q3 decision (edge 2).

---

## 6. Decisions and open questions for Bryan

1. **Master switch default. Decided:** off, per the kit; say so in the README (section 3).
2. **Front businesses. Decided:** a legit-looking business is legit by default. A curated row can override this for the whole location only if `class` is `criminal`, `activity_type` is approved, and the row records that the game lists it as an Illegal Operation (edge 4).
3. **Civilians hurt at a criminal location. Decided:** only killing a civilian brings vanilla police; non-lethal harm there keeps immunity (edges 2 and 11).
4. **Existing stars. Decided:** keep them when entering a criminal location (edges 5–6).
5. **Attacking police. Decided:** always a response, even on criminal turf (edge 10).
6. **Spillover. Decided:** 40 m and 10 s as starting values, adjustable (edge 1).
7. **Feedback. Decided:** a short notice once per encounter by default, with Phone and Off options (section 2).
8. **Phone sender. Decided:** the fictional "Precinct (Do Not Save)" (section 2).
9. **Category toggles. Decided:** separate toggles: hideout raids under "Gang hideouts", drug or stash locations and criminal businesses under "Criminal businesses". If the data can't separate them, merge into "Criminal targets" (section 3).
10. **Phase 2 timing. Decided:** pay up front where possible, with the price scaled to the estimated possible take. The estimate and variance rules are in section 4.
11. **Activity-type list. Decided:** Phase 1 keeps the three compiled types, `gang_hideout_raid`, `drug_or_stash` and `criminal_business`. Bryan also classified the examples in section 1.
12. **Global brawls. Decided by Bryan:** non-lethal unarmed fist fights with NPCs never give stars, anywhere; cops and deaths are excluded (section 1a). **Bryan's later decision (Jan 2, 2027):** a non-lethal melee weapon also counts as a brawl.
13. **Listed gang inside a trusted area. Decided by Bryan (Jan 1, 2027):** "Yes, the listed gang inside a trusted area counts." A known faction on that row's list, inside verified bounds, counts as that row. Civilians, cops, missions, category toggles, front own-bounds, held stars and "uncertain → vanilla" stay as they are. A legit robbery hash or interior still wins.
14. **Room, zone and gang-anywhere. Decided by Bryan (Jan 1, 2027):** "Make sure we apply those same room and zone fixes to all criminal sites. When in doubt, go large on the radius - I'd rather we spill over a bit than to get stars because of a zone being too tight." Non-front criminal rows match a live interior without the room key. Fronts stay own-interior and own-room. Non-front criminal businesses use at least 75 m grounds. Compounds use max(plausible trigger volume, 150 m), cap 250 m. Fronts stay tight. Place crimes with no ped target still need the zone.
15. **Listed gang members anywhere. Decided by Bryan (Jan 1, 2027):** "Yes, attacking listed gang members is star-free anywhere." This replaces the Phase 1 default that gang members away from sites stay vanilla. The union is built once at load from sourced factions only. Cop checks run before faction. Faction `0x0` never matches. Toggle **Gang members anywhere**, default on.
