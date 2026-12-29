# Hunter: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**One list for every spec.** Distance decides: in melee reach it uses Mongoose Bite and Raptor Strike (and swings), out of reach Auto Shot and the shots. Unless you are Survival, Wing Clip comes first in melee and is kept on the target. Talent shots (Explosive, Chimera, Silencing, Black Arrow) are skipped when not learned.

## Hunter / any spec (melee reach and ranged)

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Aspect of the Viper (34074) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>power below `AutoCast.Hunter.ViperBelowPct` (default 20)%<br>you do NOT have Aspect of the Viper (34074) | low on mana: Viper (it halves your damage, so not for longer than needed) |
| 2 | Aspect of the Monkey (13163) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you have Aspect of the Viper (34074)<br>power at least `AutoCast.Hunter.ViperUntilPct` (default 60)%<br>your talents are mostly in tree 3<br>the target is within melee reach<br>you have NOT learned Aspect of the Dragonhawk (61847) | Survival in melee: Monkey, its dodges allow Mongoose Bite, once Viper has done its work |
| 3 | Aspect of the Dragonhawk (61847) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you have Aspect of the Viper (34074)<br>power at least `AutoCast.Hunter.ViperUntilPct` (default 60)% | Dragonhawk, once Viper has done its work |
| 4 | Aspect of the Hawk (27044) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you have Aspect of the Viper (34074)<br>power at least `AutoCast.Hunter.ViperUntilPct` (default 60)%<br>you have NOT learned Aspect of the Dragonhawk (61847) | Hawk, once Viper has done its work |
| 5 | Aspect of the Monkey (13163) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you do NOT have Aspect of the Viper (34074)<br>you do NOT have Aspect of the Monkey (13163)<br>you do NOT have Aspect of the Hawk (27044)<br>you do NOT have Aspect of the Dragonhawk (61847)<br>you do NOT have 49071 (49071)<br>you do NOT have 13161 (13161)<br>your talents are mostly in tree 3<br>the target is within melee reach<br>you have NOT learned Aspect of the Dragonhawk (61847) | Survival in melee: Monkey, its dodges allow Mongoose Bite when no aspect is on (one you chose yourself stays) |
| 6 | Aspect of the Dragonhawk (61847) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you do NOT have Aspect of the Viper (34074)<br>you do NOT have Aspect of the Monkey (13163)<br>you do NOT have Aspect of the Hawk (27044)<br>you do NOT have Aspect of the Dragonhawk (61847)<br>you do NOT have 49071 (49071)<br>you do NOT have 13161 (13161) | Dragonhawk when no aspect is on (one you chose yourself stays) |
| 7 | Aspect of the Hawk (27044) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you do NOT have Aspect of the Viper (34074)<br>you do NOT have Aspect of the Monkey (13163)<br>you do NOT have Aspect of the Hawk (27044)<br>you do NOT have Aspect of the Dragonhawk (61847)<br>you do NOT have 49071 (49071)<br>you do NOT have 13161 (13161)<br>you have NOT learned Aspect of the Dragonhawk (61847) | Hawk when no aspect is on (one you chose yourself stays) |
| 8 | Aspect of the Monkey (13163) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>you do NOT have Aspect of the Viper (34074)<br>you do NOT have Aspect of the Monkey (13163)<br>you do NOT have Aspect of the Hawk (27044)<br>you do NOT have Aspect of the Dragonhawk (61847)<br>you do NOT have 49071 (49071)<br>you do NOT have 13161 (13161)<br>you have NOT learned Aspect of the Hawk (27044) | Monkey while you have not learned Hawk yet (it is the only one before level 10) |
| 9 | Aspect of the Hawk (27044) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>the target is NOT within melee reach<br>you have Aspect of the Monkey (13163)<br>you have NOT learned Aspect of the Viper (34074) | a new hunter who has just learned Hawk: away from Monkey (once you know Viper, at level 20, a Monkey you chose stays) |
| 10 | Aspect of the Monkey (13163) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>your talents are mostly in tree 3<br>the target is within melee reach<br>you have NOT learned Aspect of the Dragonhawk (61847)<br>you have Aspect of the Hawk (27044) | Survival: from Hawk to Monkey when the fight gets into melee |
| 11 | Aspect of the Hawk (27044) | yourself | config `AutoCast.Hunter.Aspects` is ON<br>you have a ranged weapon equipped<br>your talents are mostly in tree 3<br>the target is NOT within melee reach<br>you have NOT learned Aspect of the Dragonhawk (61847)<br>you have Aspect of the Monkey (13163) | Survival: back to Hawk at range |
| 12 | Wing Clip (2974) | selected target | the target is within melee reach<br>your talents are not mostly in tree 3<br>your Wing Clip (2974) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Wing Clip first in melee, kept on the target so you can get away (not for Survival) |
| 13 | Auto Shot (75) | selected target | Auto Shot is not repeating<br>the target is NOT within melee reach | keep Auto Shot running (out of melee reach) |
| 14 | Hunter's Mark (53338) | selected target | the target is worth a debuff: not nearly dead, not trivial, see `AutoCast.Debuff.*`<br>Hunter's Mark (53338) (from anyone) on the target missing or under 1.5s | keep Hunter's Mark on the target (not on a nearly dead or trivial one) |
| 15 | Mongoose Bite (53339) | selected target | the target is within melee reach | Mongoose Bite (the core only allows it right after a dodge) |
| 16 | Raptor Strike (48996) | selected target | the target is within melee reach<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Raptor Strike (next swing) |
| 17 | Kill Shot (61006) | selected target | always (if the spell is ready and castable) | Kill Shot (core limits it to <20% hp) |
| 18 | Explosive Shot (60053) | selected target | your Explosive Shot (60053) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Explosive Shot when its DoT is down (Survival) |
| 19 | Serpent Sting (49001) | selected target | your Serpent Sting (49001) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Serpent Sting |
| 20 | Black Arrow (63672) | selected target | always (if the spell is ready and castable) | Black Arrow (Survival) |
| 21 | Chimera Shot (53209) | selected target | always (if the spell is ready and castable) | Chimera Shot (Marksmanship) |
| 22 | Silencing Shot (34490) | selected target | always (if the spell is ready and castable) | Silencing Shot (Marksmanship: the sim uses it on cooldown) |
| 23 | Aimed Shot (49050) | selected target | always (if the spell is ready and castable) | Aimed Shot |
| 24 | Multi-Shot (49048) | selected target | always (if the spell is ready and castable) | Multi-Shot |
| 25 | Arcane Shot (49045) | selected target | always (if the spell is ready and castable) | Arcane Shot |
| 26 | Steady Shot (49052) | selected target | always (if the spell is ready and castable) | Steady Shot |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Bestial Wrath | 19574 | 2 min | Beast Mastery | offensive: your pet |
| Rapid Fire | 3045 | 5 min | any | offensive burst |
| Deterrence | 19263 | 90 s | any | defensive: dodge and parry |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Disengage | movement: the module never moves you |
| Freezing Trap | trap: placed on the ground, your decision |
| Frost Trap | trap: placed on the ground, your decision |
| Snake Trap | trap: placed on the ground, your decision |
| Immolation Trap | trap: placed on the ground, your decision |
| Explosive Trap | trap: placed on the ground, your decision |
| Concussive Shot | control: who to control, and when, is your decision (it can also break other crowd control) |
| Scatter Shot | control: who to control, and when, is your decision (it can also break other crowd control) |
| Scare Beast | control: who to control, and when, is your decision (it can also break other crowd control) |
| Distracting Shot | threat: forcing a target onto you is your decision (or threat transfer) |
| Misdirection | threat: forcing a target onto you is your decision (or threat transfer) |
| Aspect of the Wild | buff / seal / aura: set up before the fight, not part of a rotation |
| Aspect of the Beast | buff / seal / aura: set up before the fight, not part of a rotation |
| Trueshot Aura | buff / seal / aura: set up before the fight, not part of a rotation |
| Aspect of the Cheetah | travel only: never cast, and cancelled as soon as you are in combat |
| Aspect of the Pack | travel only: never cast, and cancelled as soon as you are in combat |
| Mend Pet | pet / summon: set up before the fight |
| Call Pet | pet / summon: set up before the fight |
| Revive Pet | pet / summon: set up before the fight |
| Dismiss Pet | pet / summon: set up before the fight |
| Feign Death | utility (dispel, resurrection, travel ...): your decision |
| Tranquilizing Shot | utility (dispel, resurrection, travel ...): your decision |
| Flare | utility (dispel, resurrection, travel ...): your decision |
| Volley | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Kill Command | not in the lists yet: a candidate to add (a pet button) |
