# Shaman: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**One list for every spec.** Talent buttons sort themselves out (Lava Burst, Stormstrike, Lava Lash), and distance picks the filler: Lightning Bolt when out of melee reach. Earth Shock is only used by shamans who know Stormstrike.

## Shaman / any spec (damage on enemies, heals on friends)

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Shamanistic Rage (30823) | yourself | your health below `AutoCast.Defensive.ShamanisticRageHpBelowPct` (default 50)% | Shamanistic Rage when your health is low (Enhancement) |
| 2 | Shamanistic Rage (30823) | yourself | power below `AutoCast.Defensive.ShamanisticRageManaBelowPct` (default 20)% | Shamanistic Rage when your mana is low (Enhancement) |
| 3 | Lightning Bolt (49238) | selected target | the pull: nobody is in combat yet<br>you have NOT learned Stormstrike (17364)<br>the target is NOT within melee reach | OPENER (before the enemy reacts): Lightning Bolt from range; not for Enhancement, which runs in |
| 4 | Flame Shock (49233) | selected target | your Flame Shock (49233) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | keep Flame Shock up |
| 5 | Lava Burst (60043) | selected target | your Flame Shock (49233) on the target with at least 2s left | Lava Burst while Flame Shock is up (Elemental) |
| 6 | Lightning Bolt (49238) | selected target | Maelstrom Weapon (53817) on you at 5+ stacks | Lightning Bolt at 5 Maelstrom stacks (Enhancement) |
| 7 | Stormstrike (17364) | selected target | your Stormstrike (17364) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Stormstrike to apply its debuff (Enhancement) |
| 8 | Earth Shock (49231) | selected target | you have learned Stormstrike (17364) | Earth Shock (Enhancement) |
| 9 | Stormstrike (17364) | selected target | always (if the spell is ready and castable) | Stormstrike (Enhancement) |
| 10 | Lava Lash (60103) | selected target | always (if the spell is ready and castable) | Lava Lash (Enhancement) |
| 11 | Lightning Bolt (49238) | selected target | you have NOT learned Stormstrike (17364) | Lightning Bolt filler (without Stormstrike) |
| 12 | Lightning Bolt (49238) | selected target | the target is NOT within melee reach | Lightning Bolt filler when out of melee reach |

### Friendly player selected (healing: only the target you selected)

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Shamanistic Rage (30823) | yourself | your health below `AutoCast.Defensive.ShamanisticRageHpBelowPct` (default 50)% | Shamanistic Rage when your health is low (Enhancement) |
| 2 | Shamanistic Rage (30823) | yourself | power below `AutoCast.Defensive.ShamanisticRageManaBelowPct` (default 20)% | Shamanistic Rage when your mana is low (Enhancement) |
| 3 | Chain Heal (55459) | selected target | config `AutoCast.Heal.AoePulse` is ON | pulse Chain Heal (whatever the selected friend's health) |
| 4 | Lesser Healing Wave (49276) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.EmergencyPct` (default 40%) | Lesser Healing Wave: fast save |
| 5 | Healing Wave (49273) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.BigPct` (default 70%) | Healing Wave: big heal |
| 6 | Riptide (61301) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%) | Riptide (instant heal + HoT, own cooldown) |
| 7 | Earth Shield (49284) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%)<br>your Earth Shield (49284) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | Earth Shield |
| 8 | Lesser Healing Wave (49276) | selected target | config `AutoCast.Heal.SingleTarget` is ON<br>target health below `AutoCast.Heal.TopUpPct` (default 90%) | Lesser Healing Wave: small top-up |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Elemental Mastery | 16166 | 3 min | Elemental | offensive burst |
| Feral Spirit | 51533 | 3 min | Enhancement | offensive: summons two wolves |
| Bloodlust / Heroism | 2825 | 5 min | any | group buff: a group decision (Heroism for Alliance is 32182) |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Ghost Wolf | movement: the module never moves you |
| Hex | control: who to control, and when, is your decision (it can also break other crowd control) |
| Frost Shock | control: who to control, and when, is your decision (it can also break other crowd control) |
| Earthbind Totem | control: who to control, and when, is your decision (it can also break other crowd control) |
| Wind Shear | interrupt: depends on what the enemy is casting, your decision |
| Searing Totem | totem: dropped where you stand, your decision |
| Magma Totem | totem: dropped where you stand, your decision |
| Fire Elemental Totem | totem: dropped where you stand, your decision |
| Earth Elemental Totem | totem: dropped where you stand, your decision |
| Stoneskin Totem | totem: dropped where you stand, your decision |
| Strength of Earth Totem | totem: dropped where you stand, your decision |
| Windfury Totem | totem: dropped where you stand, your decision |
| Wrath of Air Totem | totem: dropped where you stand, your decision |
| Mana Spring Totem | totem: dropped where you stand, your decision |
| Healing Stream Totem | totem: dropped where you stand, your decision |
| Mana Tide Totem | totem: dropped where you stand, your decision |
| Tremor Totem | totem: dropped where you stand, your decision |
| Grounding Totem | totem: dropped where you stand, your decision |
| Lightning Shield | buff / seal / aura: set up before the fight, not part of a rotation |
| Water Shield | buff / seal / aura: set up before the fight, not part of a rotation |
| Flametongue Weapon | buff / seal / aura: set up before the fight, not part of a rotation |
| Windfury Weapon | buff / seal / aura: set up before the fight, not part of a rotation |
| Frostbrand Weapon | buff / seal / aura: set up before the fight, not part of a rotation |
| Rockbiter Weapon | buff / seal / aura: set up before the fight, not part of a rotation |
| Earthliving Weapon | buff / seal / aura: set up before the fight, not part of a rotation |
| Purge | utility (dispel, resurrection, travel ...): your decision |
| Cleanse Spirit | utility (dispel, resurrection, travel ...): your decision |
| Cure Toxins | utility (dispel, resurrection, travel ...): your decision |
| Water Walking | utility (dispel, resurrection, travel ...): your decision |
| Water Breathing | utility (dispel, resurrection, travel ...): your decision |
| Ancestral Spirit | utility (dispel, resurrection, travel ...): your decision |
| Astral Recall | utility (dispel, resurrection, travel ...): your decision |
| Totemic Recall | utility (dispel, resurrection, travel ...): your decision |
| Thunderstorm | utility (dispel, resurrection, travel ...): your decision |
| Fire Nova | not in the lists yet: a candidate to add (Fire Nova: Enhancement; Chain Lightning: Elemental) |
| Chain Lightning | not in the lists yet: a candidate to add (Fire Nova: Enhancement; Chain Lightning: Elemental) |
