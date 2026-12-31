# Priest: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**Chosen by FORM:** Shadowform gives the Shadow list; otherwise one list serves Discipline and Holy (damage on an enemy, healing on a friend). Penance and Circle of Healing only exist for the specs that have them.

## Priest / no form (damage on enemies, heals on friends)

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Power Word: Shield (48066) | yourself | your health below `AutoCast.Defensive.PowerWordShieldBelowPct` (default 65)%<br>you do NOT have Power Word: Shield (48066)<br>you do NOT have Weakened Soul (6788) | Power Word: Shield on yourself when your health is low (not while shielded or Weakened Soul) |
| 2 | Silence (15487) | selected target | the target is casting a spell with a cast timer right now | Silence (45 s cooldown, Shadow talent: skipped without it): stops a target that is casting |
| 3 | Holy Fire (48135) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Holy Fire, the hardest hit for its cast time |
| 4 | Smite (48123) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Smite, until Holy Fire is learned or while it is on cooldown |
| 5 | Shadow Word: Pain (48125) | selected target | your Shadow Word: Pain (48125) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Shadow Word: Pain |
| 6 | Holy Fire (48135) | selected target | your Holy Fire (48135) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Holy Fire |
| 7 | Penance (53007) | selected target | always (if the spell is ready and castable) | Penance (Discipline) |
| 8 | Mind Blast (48127) | selected target | always (if the spell is ready and castable) | Mind Blast |
| 9 | Smite (48123) | selected target | always (if the spell is ready and castable) | Smite filler |

### Friendly player selected (healing: only the target you selected)

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Circle of Healing (48089) | selected target | config `AutoCast.Heal.AoePulse` is ON | pulse Circle of Healing (Holy; on cooldown, whatever the selected friend's health) |
| 2 | Prayer of Healing (48072) | selected target | config `AutoCast.Heal.AoePulse` is ON | pulse Prayer of Healing (on cooldown / mana, whatever the selected friend's health) |
| 3 | Power Word: Shield (48066) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%)<br>Weakened Soul (6788) (from anyone) on the target missing or under 0.5s | Power Word: Shield (not while Weakened Soul) |
| 4 | Penance (53007) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Penance on a friend heals (Discipline) |
| 5 | Flash Heal (48071) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.EmergencyPct` (default 40%) | Flash Heal: fast save |
| 6 | Greater Heal (48063) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Greater Heal: big efficient heal |
| 7 | Prayer of Mending (48113) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%) | Prayer of Mending (own cooldown) |
| 8 | Renew (48068) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Renew (48068) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Renew |
| 9 | Flash Heal (48071) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%) | Flash Heal: small top-up |

## Priest / Shadowform

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Power Word: Shield (48066) | yourself | your health below `AutoCast.Defensive.PowerWordShieldBelowPct` (default 65)%<br>you do NOT have Power Word: Shield (48066)<br>you do NOT have Weakened Soul (6788) | Power Word: Shield on yourself when your health is low (not while shielded or Weakened Soul) |
| 2 | Silence (15487) | selected target | the target is casting a spell with a cast timer right now | Silence (45 s cooldown, Shadow talent: skipped without it): stops a target that is casting |
| 3 | Mind Blast (48127) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Mind Blast |
| 4 | Shadow Word: Pain (48125) | selected target | your Shadow Word: Pain (48125) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Shadow Word: Pain |
| 5 | Vampiric Touch (48160) | selected target | your Vampiric Touch (48160) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Vampiric Touch (refreshed before it drops, allowing for its cast time) |
| 6 | Devouring Plague (48300) | selected target | your Devouring Plague (48300) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Devouring Plague |
| 7 | Mind Blast (48127) | selected target | always (if the spell is ready and castable) | Mind Blast |
| 8 | Mind Flay (48156) | selected target | always (if the spell is ready and castable) | Mind Flay |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Dispersion | 47585 | 2 min | Shadow | defensive: damage reduction and mana |
| Power Infusion | 10060 | 2 min | Discipline | buff for yourself or an ally |
| Pain Suppression | 33206 | 3 min | Discipline | defensive: on an ally |
| Guardian Spirit | 47788 | 3 min | Holy | defensive: on an ally |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Psychic Scream | control: who to control, and when, is your decision (it can also break other crowd control) |
| Mind Control | control: who to control, and when, is your decision (it can also break other crowd control) |
| Shackle Undead | control: who to control, and when, is your decision (it can also break other crowd control) |
| Dispel Magic | utility (dispel, resurrection, travel ...): your decision |
| Cure Disease | utility (dispel, resurrection, travel ...): your decision |
| Abolish Disease | utility (dispel, resurrection, travel ...): your decision |
| Mass Dispel | utility (dispel, resurrection, travel ...): your decision |
| Levitate | utility (dispel, resurrection, travel ...): your decision |
| Mind Vision | utility (dispel, resurrection, travel ...): your decision |
| Resurrection | utility (dispel, resurrection, travel ...): your decision |
| Fade | threat reduction: your decision |
| Power Word: Fortitude | buff / seal / aura: set up before the fight, not part of a rotation |
| Prayer of Fortitude | buff / seal / aura: set up before the fight, not part of a rotation |
| Divine Spirit | buff / seal / aura: set up before the fight, not part of a rotation |
| Prayer of Spirit | buff / seal / aura: set up before the fight, not part of a rotation |
| Shadow Protection | buff / seal / aura: set up before the fight, not part of a rotation |
| Prayer of Shadow Protection | buff / seal / aura: set up before the fight, not part of a rotation |
| Inner Fire | buff / seal / aura: set up before the fight, not part of a rotation |
| Fear Ward | buff / seal / aura: set up before the fight, not part of a rotation |
| Mind Sear | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Holy Nova | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Lightwell | pet / summon: set up before the fight |
| Shadowform | form / stance / presence change: yours (the druid form options are off by default) |
| Vampiric Embrace | form / stance / presence change: yours (the druid form options are off by default) |
| Binding Heal | heals you and the target together: not in the single-target lists |
| Shadow Word: Death | not in the lists yet: a candidate to add (a mover filler for Shadow) |
| Shadowfiend | pet: your decision, 5 minute cooldown |
