# Rogue: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**One list for every spec.** Mutilate needs two daggers, Backstab a dagger and a position behind the target, Envenom and Hemorrhage are talents: what you cannot cast is skipped.

## Rogue / any spec

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Slice and Dice (6774) | yourself | 1+ combo points<br>Slice and Dice (6774) on you missing or under 1s | keep Slice and Dice up |
| 2 | Envenom (57993) | selected target | 4+ combo points<br>you do NOT have Envenom (57993) | Envenom, buff down (Assassination) |
| 3 | Envenom (57993) | selected target | 4+ combo points<br>rage/energy/mana at least 85 | Envenom, energy capped (Assassination) |
| 4 | Rupture (48672) | selected target | 5+ combo points<br>your Rupture (48672) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time)<br>Slice and Dice (6774) on you with at least 4s left | keep Rupture up at 5 points |
| 5 | Eviscerate (48668) | selected target | 5+ combo points<br>Slice and Dice (6774) on you with at least 4s left | Eviscerate at 5 points |
| 6 | Mutilate (48666) | selected target | fewer than 4 combo points | Mutilate (Assassination, two daggers) |
| 7 | Backstab (48657) | selected target | fewer than 5 combo points | Backstab (dagger, from behind) |
| 8 | Hemorrhage (48660) | selected target | fewer than 5 combo points | Hemorrhage (Subtlety, from the front) |
| 9 | Sinister Strike (48638) | selected target | fewer than 5 combo points | Sinister Strike |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Adrenaline Rush | 13750 | 3 min | Combat | offensive: energy burst |
| Killing Spree | 51690 | 2 min | Combat | offensive burst |
| Blade Flurry | 13877 | 2 min | Combat | offensive / cleave |
| Shadow Dance | 51713 | 1 min | Subtlety | offensive: opener abilities without stealth |
| Evasion | 5277 | 3 min | any | defensive: dodge |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Sprint | movement: the module never moves you |
| Shadowstep | movement: the module never moves you |
| Gouge | control: who to control, and when, is your decision (it can also break other crowd control) |
| Blind | control: who to control, and when, is your decision (it can also break other crowd control) |
| Sap | control: who to control, and when, is your decision (it can also break other crowd control) |
| Cheap Shot | control: who to control, and when, is your decision (it can also break other crowd control) |
| Kidney Shot | control: who to control, and when, is your decision (it can also break other crowd control) |
| Kick | interrupt: depends on what the enemy is casting, your decision |
| Stealth | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Distract | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Garrote | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Ambush | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Premeditation | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Shadow Dance | 1 minute cooldown, but it only helps with Ambush / Garrote / Cheap Shot rows, which the lists do not have yet |
| Fan of Knives | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Feint | threat reduction: your decision |
| Deadly Poison | buff / seal / aura: set up before the fight, not part of a rotation (poisons are applied outside the fight) |
| Instant Poison | buff / seal / aura: set up before the fight, not part of a rotation (poisons are applied outside the fight) |
| Wound Poison | buff / seal / aura: set up before the fight, not part of a rotation (poisons are applied outside the fight) |
| Crippling Poison | buff / seal / aura: set up before the fight, not part of a rotation (poisons are applied outside the fight) |
| Disarm Trap | utility (dispel, resurrection, travel ...): your decision |
| Pick Pocket | utility (dispel, resurrection, travel ...): your decision |
| Pick Lock | utility (dispel, resurrection, travel ...): your decision |
| Tricks of the Trade | utility (dispel, resurrection, travel ...): your decision |
| Shiv | not in the lists yet: a candidate to add |
| Expose Armor | not in the lists yet: a candidate to add |
| Deadly Throw | not in the lists yet: a candidate to add |
