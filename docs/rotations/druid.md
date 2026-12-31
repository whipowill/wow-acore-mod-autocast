# Druid: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**Chosen by FORM and TARGET, not by talent spec:** Cat or Bear Form gives the Feral list; Moonkin Form the first (Balance) list; Tree of Life the last (Restoration) list. In no form (or another form) an **enemy** selected gives the Balance list and a **friendly player** selected gives the Restoration list. With `AutoCast.Druid.AutoShift` on, a feral-spec druid out of form keeps the Feral list so its first rows can put you into Cat / Bear Form.
**Bear Form:** with enough enemies in front of you (`AutoCast.Aoe.MinEnemies`, default 4) it is ONLY Swipe, Swipe, Swipe (plus Demoralizing Roar when it has run out, and Maul first, which has no global cooldown): Lacerate, Mangle and the rest wait until fewer enemies are close, then the single-target list takes over. Bear has no reactive attacks, so rage is spent as it comes in (`AutoCast.Rage.BearDumpAbove`, default 0): Mangle, Lacerate and Faerie Fire first, then Swipe and Maul. **Movement is yours:** AutoCast never casts Feral Charge - Bear (16979) or Feral Charge - Cat (49376) (nor any other charge, leap or jump).

## Cat Form

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Tiger's Fury (50213) | yourself | energy below 40 | Tiger's Fury when energy is low |
| 2 | Faerie Fire (Feral) (16857) | selected target | the debuff is worth its rage: target is not a caster, not nearly dead, not trivial (or several enemies are near), see `AutoCast.Debuff.*`<br>Faerie Fire (Feral) (16857) (from anyone) on the target missing or under 0s<br>Faerie Fire (770) (from anyone) on the target missing or under 0s | Faerie Fire (Feral) ONLY when the target has neither Faerie Fire |
| 3 | Savage Roar (52610) | yourself | 1+ combo points<br>Savage Roar (52610) on you missing or under 2s | keep Savage Roar |
| 4 | Swipe (Cat) (62078) | yourself | the target is within melee reach<br>at least `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control) | AoE: Swipe (Cat) when enough enemies are in front of you |
| 5 | Rip (49800) | selected target | 5+ combo points<br>your Rip (49800) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Rip at 5 CP |
| 6 | Ferocious Bite (48577) | selected target | 5+ combo points<br>energy below 67<br>your Rip (49800) on the target with at least 4s left<br>Savage Roar (52610) on you with at least 4s left | Bite when Rip and Roar are safe |
| 7 | Mangle (Cat) (48566) | selected target | Mangle (Cat) (48566) (from anyone) on the target missing or under 1s | keep the Mangle debuff |
| 8 | Rake (48574) | selected target | your Rake (48574) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Rake |
| 9 | Shred (48572) | selected target | always (if the spell is ready and castable) | Shred (core rejects it when not behind) |
| 10 | Mangle (Cat) (48566) | selected target | always (if the spell is ready and castable) | Mangle when Shred is not possible |

## Bear Form

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Growl (6795) | selected target | the target is attacking someone other than you<br>you are not in a battleground or arena | Growl (taunt, 10 s cooldown, no global cooldown) when the target is on someone else; never in a battleground or arena |
| 2 | Bash (8983) | selected target | the target is casting a spell with a cast timer right now | Bash (60 s cooldown, 30 s with the Brutal Impact talent): only on a target that is casting a spell with a cast timer |
| 3 | Maul (48480) | selected target | rage at least `AutoCast.Rage.BearDumpAbove` (default 0: spent as it comes in)<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Maul first (also in Swipe mode): it is a next-swing ability with no global cooldown, and once it is queued this row is skipped and Swipe goes out on the next tick |
| 4 | Enrage (5229) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Enrage: the bear's Bloodrage, when rage is almost empty (also in Swipe mode) |
| 5 | Demoralizing Roar (48560) | yourself | the target is within melee reach<br>the debuff is worth its rage: target is not a caster, not nearly dead, not trivial (or several enemies are near), see `AutoCast.Debuff.*`<br>Demoralizing Roar (48560) (from anyone) on the target missing or under 1.5s | Demoralizing Roar upkeep (also in Swipe mode) |
| 6 | Swipe (Bear) (48562) | yourself | the target is within melee reach<br>at least `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control) | AoE: Swipe, Swipe, Swipe while enough enemies are in front of you |
| 7 | Faerie Fire (Feral) (16857) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>the debuff is worth its rage: target is not a caster, not nearly dead, not trivial (or several enemies are near), see `AutoCast.Debuff.*`<br>Faerie Fire (Feral) (16857) (from anyone) on the target missing or under 0s<br>Faerie Fire (770) (from anyone) on the target missing or under 0s | Faerie Fire (Feral) ONLY when the target has neither Faerie Fire |
| 8 | Lacerate (48568) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>your Lacerate (48568) on the target at 5+ stacks<br>your Lacerate (48568) on the target missing or under 3s | keep 5-stack Lacerate up (refresh before it falls off) |
| 9 | Mangle (Bear) (48564) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode) | Mangle (Bear) |
| 10 | Lacerate (48568) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>your Lacerate (48568) on the target below 5 stacks | build Lacerate stacks |
| 11 | Lacerate (48568) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>your Lacerate (48568) on the target missing or under 3s | keep Lacerate up at any stack count |
| 12 | Swipe (Bear) (48562) | yourself | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>the target is within melee reach<br>rage at least `AutoCast.Rage.BearDumpAbove` (default 0: spent as it comes in) | Swipe: filler, spends the rage as it comes in |
| 13 | Maul (48480) | selected target | fewer than `AutoCast.Aoe.MinEnemies` enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)<br>rage at least `AutoCast.Rage.BearDumpAbove` (default 0: spent as it comes in)<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Maul: spends the rage as it comes in |

## Moonkin Form (or no form with an enemy selected)

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Barkskin (22812) | yourself | your health below `AutoCast.Defensive.BarkskinBelowPct` (default 65)% | Barkskin when your health is low (works in any form) |
| 2 | Nature's Grasp (53312) | yourself | you do NOT have Nature's Grasp (53312) | Nature's Grasp on yourself whenever it is missing (works in any form) |
| 3 | Starfire (48465) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Starfire |
| 4 | Wrath (48461) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Wrath, until Starfire is learned |
| 5 | Faerie Fire (770) | selected target | Faerie Fire (770) (from anyone) on the target missing or under 0s<br>Faerie Fire (Feral) (16857) (from anyone) on the target missing or under 0s | Faerie Fire ONLY when the target has neither Faerie Fire |
| 6 | Insect Swarm (48468) | selected target | your Insect Swarm (48468) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Insect Swarm |
| 7 | Moonfire (48463) | selected target | you have NOT learned Starfire (48465)<br>your Moonfire (48463) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Moonfire (low level: before Starfire is learned) |
| 8 | Starfire (48465) | selected target | you have Eclipse (Lunar) (48518) | Starfire in Lunar Eclipse |
| 9 | Wrath (48461) | selected target | you have Eclipse (Solar) (48517) | Wrath in Solar Eclipse |
| 10 | Wrath (48461) | selected target | always (if the spell is ready and castable) | Wrath filler |

## Tree of Life (or no form with a friend selected)

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Barkskin (22812) | yourself | your health below `AutoCast.Defensive.BarkskinBelowPct` (default 65)% | Barkskin when your health is low (works in any form) |
| 2 | Nature's Grasp (53312) | yourself | you do NOT have Nature's Grasp (53312) | Nature's Grasp on yourself whenever it is missing (works in any form) |
| 3 | Wrath (48461) | selected target | the pull: nobody is in combat yet | OPENER (before the enemy reacts): Wrath |
| 4 | Faerie Fire (770) | selected target | Faerie Fire (770) (from anyone) on the target missing or under 0s<br>Faerie Fire (Feral) (16857) (from anyone) on the target missing or under 0s | Faerie Fire ONLY when the target has neither Faerie Fire |
| 5 | Moonfire (48463) | selected target | your Moonfire (48463) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Moonfire |
| 6 | Insect Swarm (48468) | selected target | your Insect Swarm (48468) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Insect Swarm |
| 7 | Wrath (48461) | selected target | always (if the spell is ready and castable) | Wrath filler |

### Friendly player selected (healing: only the target you selected)

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Barkskin (22812) | yourself | your health below `AutoCast.Defensive.BarkskinBelowPct` (default 65)% | Barkskin when your health is low (works in any form) |
| 2 | Nature's Grasp (53312) | yourself | you do NOT have Nature's Grasp (53312) | Nature's Grasp on yourself whenever it is missing (works in any form) |
| 3 | Wild Growth (53251) | selected target | config `AutoCast.Heal.AoePulse` is ON | pulse Wild Growth (on cooldown, whatever the selected friend's health) |
| 4 | Swiftmend (18562) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.EmergencyPct` (default 40%) | Swiftmend (needs a Rejuvenation / Regrowth on them) |
| 5 | Regrowth (48443) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.EmergencyPct` (default 40%)<br>your Regrowth (48443) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Regrowth: fast heal + HoT |
| 6 | Healing Touch (48378) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Healing Touch: big heal |
| 7 | Nourish (50464) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Rejuvenation (48441) on the target with at least 0.001s left | Nourish (boosted by your Rejuvenation) |
| 8 | Lifebloom (48451) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Lifebloom (48451) on the target below 3 stacks | Lifebloom: build to 3 stacks |
| 9 | Lifebloom (48451) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Lifebloom (48451) on the target missing or under 1.5s | Lifebloom: refresh before it blooms |
| 10 | Rejuvenation (48441) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Rejuvenation (48441) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Rejuvenation |

## Form changes (all OFF by default: AutoCast.Druid.AutoShift, Bearweave, PredatoryHeal)

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Barkskin (22812) | yourself | your health below `AutoCast.Defensive.BarkskinBelowPct` (default 65)% | Barkskin when your health is low (works in any form) |
| 2 | Nature's Grasp (53312) | yourself | you do NOT have Nature's Grasp (53312) | Nature's Grasp on yourself whenever it is missing (works in any form) |
| 3 | Healing Touch (48378) | yourself | config `AutoCast.Druid.PredatoryHeal` is ON<br>you have Predator's Swiftness (69369)<br>your health below `AutoCast.Druid.PredatoryHeal.BelowPct`% | Predatory Swiftness self-heal *(leaves the druid form first)* |
| 4 | Cat Form (768) | yourself | config `AutoCast.Druid.AutoShift` is ON<br>in no form<br>config `AutoCast.Druid.PreferBear` is OFF | enter Cat Form |
| 5 | Dire Bear Form (9634) | yourself | config `AutoCast.Druid.AutoShift` is ON<br>in no form<br>config `AutoCast.Druid.PreferBear` is ON | enter Bear Form |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Berserk | 50334 | 3 min | Feral | offensive: Cat / Bear burst |
| Survival Instincts | 61336 | 3 min | Feral | defensive: big health buffer (Cat / Bear Form) |
| Frenzied Regeneration | 22842 | 3 min | Feral | defensive: self-heal (Bear Form) |
| Innervate | 29166 | 3 min | any | utility: mana for you or an ally |
| Nature's Swiftness | 17116 | 3 min | Restoration | healing: instant big heal |
| Force of Nature | 33831 | 3 min | Balance | offensive: summons treants |
| Starfall | 53201 | 90 s | Balance | offensive: AoE burst |
| Rebirth | 48477 | 10 min | any | utility: combat resurrection |
| Dash | 33357 | 3 min | Cat Form | movement: speed burst |
| Challenging Roar | 5209 | 3 min | Bear Form | threat: forces nearby enemies onto you |
| Tranquility | 48447 | 8 min | Restoration | healing: a channelled group heal |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Feral Charge - Bear | movement: the module never moves you |
| Feral Charge - Cat | movement: the module never moves you |
| Cyclone | control: who to control, and when, is your decision (it can also break other crowd control) |
| Entangling Roots | control: who to control, and when, is your decision (it can also break other crowd control) |
| Hibernate | control: who to control, and when, is your decision (it can also break other crowd control) |
| Soothe Animal | control: who to control, and when, is your decision (it can also break other crowd control) |
| Maim | control: who to control, and when, is your decision (it can also break other crowd control) |
| Growl | threat: forcing a target onto you is your decision |
| Cower | threat reduction: your decision |
| Remove Curse | utility (dispel, resurrection, travel ...): your decision |
| Abolish Poison | utility (dispel, resurrection, travel ...): your decision |
| Cure Poison | utility (dispel, resurrection, travel ...): your decision |
| Revive | utility (dispel, resurrection, travel ...): your decision |
| Mark of the Wild | buff / seal / aura: set up before the fight, not part of a rotation |
| Gift of the Wild | buff / seal / aura: set up before the fight, not part of a rotation |
| Thorns | buff / seal / aura: set up before the fight, not part of a rotation |
| Prowl | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Pounce | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Ravage | stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight |
| Hurricane | AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far) |
| Typhoon | knockback: displaces enemies, your decision |
| Nature's Grasp | 1 minute cooldown, reactive: roots whoever hits you, your decision |
| Travel Form | form / stance / presence change: yours (the druid form options are off by default) |
| Aquatic Form | form / stance / presence change: yours (the druid form options are off by default) |
| Moonkin Form | form / stance / presence change: yours (the druid form options are off by default) |
| Tree of Life | form / stance / presence change: yours (the druid form options are off by default) |
| Cat Form | form change: yours, except the optional AutoShift / Bearweave rows (listed under Form changes), which are OFF by default |
| Dire Bear Form | form change: yours, except the optional AutoShift / Bearweave rows (listed under Form changes), which are OFF by default |
