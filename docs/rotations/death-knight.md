# Death Knight: rotation priorities

*Generated from `src/Profiles.cpp` by `docs/rotations/generate.py`: do not edit by hand, change the code and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**One list for every spec.** Obliterate, Scourge Strike, Heart Strike and Frost Strike are talents and skipped when not learned; Death Coil is the runic power spender for anyone without Frost Strike.

## Death Knight / any spec

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Icy Touch (59131) | selected target | your Frost Fever (55095) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | keep Frost Fever up |
| 2 | Plague Strike (49921) | selected target | your Blood Plague (55078) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | keep Blood Plague up |
| 3 | Pestilence (50842) | selected target | your Frost Fever (55095) on the target missing or under 4s<br>your Blood Plague (55078) on the target with at least 0.001s left | Pestilence: refresh the diseases |
| 4 | Pestilence (50842) | selected target | your Blood Plague (55078) on the target missing or under 4s<br>your Frost Fever (55095) on the target with at least 0.001s left | Pestilence: refresh the diseases |
| 5 | Unbreakable Armor (51271) | yourself | you do NOT have Unbreakable Armor (51271) | Unbreakable Armor on its 60 s cooldown (Frost) |
| 6 | Bone Shield (49222) | yourself | you do NOT have Bone Shield (49222) | Bone Shield (60 s cooldown) whenever it is down (Blood / Unholy) |
| 7 | Rune Tap (48982) | yourself | your health below `AutoCast.Defensive.DeathKnightBelowPct` (default 50)% | Rune Tap (60 s cooldown) when your health is low (Blood) |
| 8 | Vampiric Blood (55233) | yourself | your health below `AutoCast.Defensive.DeathKnightBelowPct` (default 50)% | Vampiric Blood (60 s cooldown) when your health is low (Blood) |
| 9 | Frost Strike (55268) | selected target | rage/energy/mana at least 100<br>your Frost Fever (55095) on the target with at least 3s left | Frost Strike: runic power dump at the cap (Frost) |
| 10 | Howling Blast (51411) | selected target | you have Freezing Fog (59052) | Howling Blast on Freezing Fog (Frost) |
| 11 | Obliterate (51425) | selected target | your Frost Fever (55095) on the target with at least 1.5s left | Obliterate (Frost) |
| 12 | Scourge Strike (55271) | selected target | always (if the spell is ready and castable) | Scourge Strike (Unholy) |
| 13 | Heart Strike (55262) | selected target | always (if the spell is ready and castable) | Heart Strike (Blood) |
| 14 | Death Strike (49924) | selected target | always (if the spell is ready and castable) | Death Strike |
| 15 | Blood Strike (49930) | selected target | always (if the spell is ready and castable) | Blood Strike |
| 16 | Frost Strike (55268) | selected target | your Frost Fever (55095) on the target with at least 3s left | Frost Strike filler (Frost) |
| 17 | Death Coil (49895) | selected target | you have NOT learned Frost Strike (55268)<br>rage/energy/mana at least 40 | Death Coil: runic power spender (anyone without Frost Strike) |
| 18 | Horn Of Winter (57623) | yourself | you do NOT have Horn Of Winter (57623) | keep Horn of Winter |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Dancing Rune Weapon | 49028 | 90 s | Blood | offensive / threat |
| Summon Gargoyle | 49206 | 3 min | Unholy | offensive burst |
| Icebound Fortitude | 48792 | 2 min | any | defensive: damage reduction |
| Lichborne | 49039 | 2 min | any | defensive: immunity to charm / fear / sleep |
| Army of the Dead | 42650 | 10 min | any | offensive: ghoul army |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Death Grip | movement: the module never moves you (it pulls the target to you) |
| Chains of Ice | control: who to control, and when, is your decision (it can also break other crowd control) |
| Strangulate | control: who to control, and when, is your decision (it can also break other crowd control) |
| Mind Freeze | interrupt: depends on what the enemy is casting, your decision |
| Dark Command | threat: forcing a target onto you is your decision |
| Blood Presence | form / stance / presence change: yours (the druid form options are off by default) |
| Frost Presence | form / stance / presence change: yours (the druid form options are off by default) |
| Unholy Presence | form / stance / presence change: yours (the druid form options are off by default) |
| Blood Boil | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Corpse Explosion | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Raise Dead | utility (dispel, resurrection, travel ...): your decision |
| Raise Ally | utility (dispel, resurrection, travel ...): your decision |
| Path of Frost | utility (dispel, resurrection, travel ...): your decision |
| Death Gate | utility (dispel, resurrection, travel ...): your decision |
| Death and Decay | not in the lists yet: a candidate to add (Death and Decay: Unholy AoE; Rune Strike: a tank spender) |
| Rune Strike | not in the lists yet: a candidate to add (Death and Decay: Unholy AoE; Rune Strike: a tank spender) |
