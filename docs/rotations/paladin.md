# Paladin: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**One list for every spec** (damage on an enemy, healing on a friend). The melee swing starts only when the target is in melee reach.

## Paladin / any spec

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Hammer of Justice (10308) | selected target | the target is casting a spell with a cast timer right now | Hammer of Justice (60 s cooldown): stuns a target that is casting a spell |
| 2 | Exorcism (48801) | selected target | the pull: nobody is in combat yet<br>the target is NOT within melee reach | OPENER (before the enemy reacts): Exorcism from range; skipped while you are running in |
| 3 | Holy Shield (48952) | yourself | always (if the spell is ready and castable) | Holy Shield (Protection) |
| 4 | Shield of Righteousness (61411) | selected target | always (if the spell is ready and castable) | Shield of Righteousness (needs a shield) |
| 5 | Hammer of the Righteous (53595) | selected target | always (if the spell is ready and castable) | Hammer of the Righteous (Protection) |
| 6 | Hammer of Wrath (48806) | selected target | always (if the spell is ready and castable) | Hammer of Wrath (core limits it to <20% hp) |
| 7 | Judgement of Wisdom (53408) | selected target | always (if the spell is ready and castable) | Judgement (needs a seal up) |
| 8 | Crusader Strike (35395) | selected target | always (if the spell is ready and castable) | Crusader Strike (Retribution) |
| 9 | Divine Storm (53385) | selected target | always (if the spell is ready and castable) | Divine Storm (Retribution) |
| 10 | Exorcism (48801) | selected target | you have The Art of War (53489) | Exorcism on an Art of War proc (talent rank 1) |
| 11 | Exorcism (48801) | selected target | you have The Art of War (59578) | Exorcism on an Art of War proc (talent rank 2) |
| 12 | Holy Shock (48825) | selected target | always (if the spell is ready and castable) | Holy Shock (damages an enemy; Holy) |
| 13 | Consecration (48819) | yourself | the target is within melee reach | Consecration |

### Friendly player selected (healing: only the target you selected)

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Lay on Hands (48788) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below 15% | Lay on Hands: last resort (the core refuses it under Forbearance) |
| 2 | Holy Shock (48825) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Holy Shock: instant heal (own cooldown) |
| 3 | Flash of Light (48785) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.EmergencyPct` (default 40%) | Flash of Light: fast save |
| 4 | Holy Light (48782) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Holy Light: big heal |
| 5 | Beacon of Light (53563) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Beacon of Light (53563) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Beacon of Light on the one you are healing |
| 6 | Flash of Light (48785) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%) | Flash of Light: small top-up |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Avenging Wrath | 31884 | 3 min | any (mainly Retribution) | offensive burst |
| Divine Protection | 498 | 3 min | any | defensive: damage reduction |
| Divine Shield | 642 | 5 min | any | defensive: last resort, full immunity |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Repentance | control: who to control, and when, is your decision (it can also break other crowd control) |
| Turn Evil | control: who to control, and when, is your decision (it can also break other crowd control) |
| Hand of Reckoning | threat: forcing a target onto you is your decision |
| Righteous Defense | threat: forcing a target onto you is your decision |
| Seal of Righteousness | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Command | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Vengeance | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Wisdom | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Light | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Justice | seal: the choice of seal is yours; Judgement needs one up |
| Seal of Corruption | seal: the choice of seal is yours; Judgement needs one up |
| Blessing of Might | buff / seal / aura: set up before the fight, not part of a rotation |
| Blessing of Kings | buff / seal / aura: set up before the fight, not part of a rotation |
| Blessing of Wisdom | buff / seal / aura: set up before the fight, not part of a rotation |
| Blessing of Sanctuary | buff / seal / aura: set up before the fight, not part of a rotation |
| Greater Blessing of Kings | buff / seal / aura: set up before the fight, not part of a rotation |
| Devotion Aura | buff / seal / aura: set up before the fight, not part of a rotation |
| Retribution Aura | buff / seal / aura: set up before the fight, not part of a rotation |
| Crusader Aura | buff / seal / aura: set up before the fight, not part of a rotation |
| Concentration Aura | buff / seal / aura: set up before the fight, not part of a rotation |
| Righteous Fury | buff / seal / aura: set up before the fight, not part of a rotation |
| Sacred Shield | buff / seal / aura: set up before the fight, not part of a rotation |
| Cleanse | utility (dispel, resurrection, travel ...): your decision |
| Purify | utility (dispel, resurrection, travel ...): your decision |
| Redemption | utility (dispel, resurrection, travel ...): your decision |
| Hand of Freedom | utility (dispel, resurrection, travel ...): your decision |
| Hand of Protection | utility (dispel, resurrection, travel ...): your decision |
| Hand of Sacrifice | utility (dispel, resurrection, travel ...): your decision |
| Hand of Salvation | utility (dispel, resurrection, travel ...): your decision |
| Holy Wrath | only useful against undead and demons |
| Avenger's Shield | not in the lists yet: a candidate to add (a Protection pull / threat button) |
| Divine Plea | mana at a healing penalty: your decision |
| Judgement of Light | only Judgement of Wisdom is used |
| Judgement of Justice | only Judgement of Wisdom is used |
