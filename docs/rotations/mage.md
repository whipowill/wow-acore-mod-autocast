# Mage: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**The talent tree is the tiebreaker for mages** (every mage knows Fireball, Frostbolt and Arcane Blast, so the spec is what picks the nuke). Evocation (a 4 minute cooldown) is not cast.

## Mage / Arcane tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Counterspell (2139) | selected target | the target is casting a spell with a cast timer right now | Counterspell (24 s cooldown): interrupts a target that is casting |
| 2 | Arcane Blast (42897) | selected target | Arcane Blast (36032) on you below 4 stacks | build Arcane Blast stacks |
| 3 | Arcane Missiles (42846) | selected target | you have Missile Barrage (44401) | Missiles on Missile Barrage |
| 4 | Arcane Blast (42897) | selected target | power at least 26% | Arcane Blast while mana lasts |
| 5 | Arcane Missiles (42846) | selected target | always (if the spell is ready and castable) | Missiles when low on mana |

## Mage / Fire tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Counterspell (2139) | selected target | the target is casting a spell with a cast timer right now | Counterspell (24 s cooldown): interrupts a target that is casting |
| 2 | Pyroblast (42891) | selected target | you have Hot Streak (48108) | Pyroblast on Hot Streak |
| 3 | Pyroblast (42891) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Pyroblast by hand (talent), the only time its long cast costs nothing |
| 4 | Fireball (42833) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Fireball without the talent |
| 5 | Scorch (42859) | selected target | you have learned Improved Scorch (11095)<br>Improved Scorch (22959) (from anyone) on the target missing or under 5s | Scorch: Improved Scorch debuff missing or about to run out (only with the talent) |
| 6 | Scorch (42859) | selected target | you have learned Improved Scorch (11095)<br>your Improved Scorch (22959) on the target with at least 0.001s left<br>your Improved Scorch (22959) on the target below 5 stacks | Scorch: build my Improved Scorch to 5 stacks (only with the talent) |
| 7 | Living Bomb (55360) | selected target | your Living Bomb (55360) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Living Bomb |
| 8 | Fire Blast (42873) | selected target | always (if the spell is ready and castable) | Fire Blast (8 s cooldown, instant) whenever it is ready |
| 9 | Fireball (42833) | selected target | always (if the spell is ready and castable) | Fireball |

## Mage / Frost tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Counterspell (2139) | selected target | the target is casting a spell with a cast timer right now | Counterspell (24 s cooldown): interrupts a target that is casting |
| 2 | Deep Freeze (44572) | selected target | you have Fingers of Frost (44544) | Deep Freeze on Fingers of Frost |
| 3 | Frostfire Bolt (47610) | selected target | you have Fireball! (57761) | Frostfire Bolt on Brain Freeze |
| 4 | Frostbolt (42842) | selected target | always (if the spell is ready and castable) | Frostbolt |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Arcane Power | 12042 | 2 min | Arcane | offensive burst |
| Combustion | 11129 | 2 min | Fire | offensive burst |
| Icy Veins | 12472 | 3 min | Frost | offensive burst |
| Ice Block | 45438 | 5 min | any | defensive: last resort, full immunity |
| Evocation | 12051 | 4 min | any | mana: refills your mana |
| Mirror Image | 55342 | 3 min | any | offensive: decoys that deal damage |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Blink | movement: the module never moves you |
| Polymorph | control: who to control, and when, is your decision (it can also break other crowd control) |
| Frost Nova | control: who to control, and when, is your decision (it can also break other crowd control) |
| Cone of Cold | control: who to control, and when, is your decision (it can also break other crowd control) |
| Arcane Intellect | buff / seal / aura: set up before the fight, not part of a rotation |
| Arcane Brilliance | buff / seal / aura: set up before the fight, not part of a rotation |
| Dalaran Brilliance | buff / seal / aura: set up before the fight, not part of a rotation |
| Frost Armor | buff / seal / aura: set up before the fight, not part of a rotation |
| Mage Armor | buff / seal / aura: set up before the fight, not part of a rotation |
| Molten Armor | buff / seal / aura: set up before the fight, not part of a rotation |
| Ice Barrier | buff / seal / aura: set up before the fight, not part of a rotation |
| Mana Shield | buff / seal / aura: set up before the fight, not part of a rotation |
| Remove Curse | utility (dispel, resurrection, travel ...): your decision |
| Spellsteal | utility (dispel, resurrection, travel ...): your decision |
| Slow Fall | utility (dispel, resurrection, travel ...): your decision |
| Conjure Refreshment | utility (dispel, resurrection, travel ...): your decision |
| Ritual of Refreshment | utility (dispel, resurrection, travel ...): your decision |
| Arcane Explosion | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Blizzard | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Flamestrike | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Ice Lance | not in the lists yet: a candidate to add (filler or mover buttons that guides use in special cases) |
| Arcane Barrage | not in the lists yet: a candidate to add (filler or mover buttons that guides use in special cases) |
