# Warlock: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**The talent tree is the tiebreaker for warlocks** (Shadow Bolt and Incinerate are known by everyone).

## Warlock / Affliction tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Life Tap (57946) | yourself | power below 27% | Life Tap when low on mana |
| 2 | Haunt (59164) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Haunt (talent) |
| 3 | Shadow Bolt (47809) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Shadow Bolt without Haunt |
| 4 | Haunt (59164) | selected target | your Haunt (59164) on the target missing or under 3s | Haunt |
| 5 | Corruption (47813) | selected target | your Corruption (47813) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Corruption |
| 6 | Unstable Affliction (47843) | selected target | your Unstable Affliction (47843) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Unstable Affliction |
| 7 | Drain Soul (47855) | selected target | target health below 25% | Drain Soul in the execute phase |
| 8 | Shadow Bolt (47809) | selected target | always (if the spell is ready and castable) | Shadow Bolt |

## Warlock / Demonology tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Life Tap (57946) | yourself | power below 20% | Life Tap when low on mana |
| 2 | Shadow Bolt (47809) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Shadow Bolt |
| 3 | Corruption (47813) | selected target | your Corruption (47813) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Corruption |
| 4 | Immolate (47811) | selected target | your Immolate (47811) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Immolate |
| 5 | Soul Fire (47825) | selected target | you have Decimation (63167) | Soul Fire on Decimation |
| 6 | Incinerate (47838) | selected target | you have Molten Core (71165) | Incinerate on Molten Core |
| 7 | Shadow Bolt (47809) | selected target | always (if the spell is ready and castable) | Shadow Bolt |

## Warlock / Destruction tree

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Life Tap (57946) | yourself | power below 20% | Life Tap when low on mana |
| 2 | Immolate (47811) | selected target | your Immolate (47811) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Immolate |
| 3 | Conflagrate (17962) | selected target | always (if the spell is ready and castable) | Conflagrate |
| 4 | Chaos Bolt (59172) | selected target | always (if the spell is ready and castable) | Chaos Bolt |
| 5 | Incinerate (47838) | selected target | always (if the spell is ready and castable) | Incinerate |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Metamorphosis | 47241 | 3 min | Demonology | offensive burst |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Demonic Circle: Summon | movement: the module never moves you |
| Fear | control: who to control, and when, is your decision (it can also break other crowd control) |
| Howl of Terror | control: who to control, and when, is your decision (it can also break other crowd control) |
| Banish | control: who to control, and when, is your decision (it can also break other crowd control) |
| Enslave Demon | control: who to control, and when, is your decision (it can also break other crowd control) |
| Death Coil | control: who to control, and when, is your decision (it can also break other crowd control) |
| Shadowfury | control: who to control, and when, is your decision (it can also break other crowd control) |
| Curse of Agony | curse: one curse per target, and which one is your choice |
| Curse of the Elements | curse: one curse per target, and which one is your choice |
| Curse of Tongues | curse: one curse per target, and which one is your choice |
| Curse of Weakness | curse: one curse per target, and which one is your choice |
| Curse of Doom | curse: one curse per target, and which one is your choice |
| Seed of Corruption | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Rain of Fire | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Hellfire | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Summon Imp | pet / summon: set up before the fight |
| Summon Voidwalker | pet / summon: set up before the fight |
| Summon Succubus | pet / summon: set up before the fight |
| Summon Felhunter | pet / summon: set up before the fight |
| Summon Felguard | pet / summon: set up before the fight |
| Ritual of Summoning | pet / summon: set up before the fight |
| Health Funnel | pet / summon: set up before the fight |
| Fel Armor | buff / seal / aura: set up before the fight, not part of a rotation |
| Demon Armor | buff / seal / aura: set up before the fight, not part of a rotation |
| Unending Breath | buff / seal / aura: set up before the fight, not part of a rotation |
| Soul Link | buff / seal / aura: set up before the fight, not part of a rotation |
| Create Soulstone | utility (dispel, resurrection, travel ...): your decision |
| Create Healthstone | utility (dispel, resurrection, travel ...): your decision |
| Drain Life | not in the lists yet: a candidate to add |
| Drain Mana | not in the lists yet: a candidate to add |
| Shadowburn | not in the lists yet: a candidate to add |
| Searing Pain | not in the lists yet: a candidate to add |
