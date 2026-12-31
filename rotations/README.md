# Rotations: how to read and edit them

One JSON file per class (`warrior.json`, `druid.json`, ...). Each file holds that class's **priority lists**: the order in which AutoCast tries spells.
The server reads these files when it starts; **no compiling is needed to change a rotation**, only a server restart.

```
python3 rotations/validate.py       check every file (also what a pull request should pass)
python3 docs/rotations/generate.py  rewrite the readable per-class pages in docs/rotations/ from these files
```

Run both from the module folder before sending a change.

## The one rule

> Every ~tick the engine walks one list **top to bottom** and casts the **first rule that can be cast right now**. Then it waits for the next tick.

A rule is skipped silently when its `when` conditions are not all true, the player has not learned the spell, it is on cooldown or the global cooldown, or the game says
it cannot be cast right now (range, resource, position, ...). So **order is priority**: put the most important spell first. One list works for every spec, because
spells the player does not know are skipped (Mutilate only exists for Assassination, Stormstrike for Enhancement, ...).

## A file

```json
{
  "class": "WARRIOR",
  "spells": { "47486": "Mortal Strike", "72": "Shield Bash" },
  "profiles": [
    {
      "key": 0,
      "name": "Warrior / Battle Stance",
      "meleeAutoAttack": true,
      "rotation": [
        { "spell": 72, "name": "Shield Bash", "aim": "target", "when": ["TargetCasting"], "note": "interrupt a caster" },
        { "spell": 47486, "name": "Mortal Strike", "aim": "target", "note": "Mortal Strike" }
      ]
    }
  ]
}
```

| Key | Meaning |
|---|---|
| `class` | `WARRIOR`, `PALADIN`, `HUNTER`, `ROGUE`, `PRIEST`, `DEATH_KNIGHT`, `SHAMAN`, `MAGE`, `WARLOCK` or `DRUID`. The file name matches (`death-knight.json`). |
| `spells` | **A reference list for people editing**: every spell id used in the file with its name, so you can search for it. The game ignores it. (Add new spells here too; the validator warns when you forget.) |
| `profiles` | One list per game state (see "Which profile is used" below). |
| `_help` | Ignored. |

### A profile

| Key | Meaning |
|---|---|
| `key` | 0, 1 or 2. **What it means depends on the class**, see below. |
| `name` | Shown in the docs and the log. |
| `meleeAutoAttack` | `true` = while you are in the fight, AutoCast keeps your auto-attack on (like a `/startattack` macro). |
| `rotation` | The list used when the **selected target is an enemy**. Required. |
| `friendly` | The list used when the **selected target is a friendly player** (healing). Optional. |

### A rule

| Key | Meaning |
|---|---|
| `spell` | The spell id of the **top rank**. AutoCast casts the highest rank the player knows. Required. |
| `name` | The spell name, **only so humans can read the file**. The game never reads it. |
| `aim` | `"target"` (default): the selected unit, an enemy in `rotation` and a friend in `friendly`. `"self"`: the player. |
| `when` | A list of conditions that must **all** be true. Leave it out for "always" (when ready). |
| `note` | One sentence: why the rule is there. Shown in the docs. |
| `unshift` | `true` (druid only): leave the shapeshift form first. For spells that cannot be cast in a form. |

### A condition

A condition with no parameters is just its name: `"TargetCasting"`. One with parameters is an object:

```json
{ "if": "SelfAuraRemainingBelowMs", "id": 47436, "name": "Battle Shout", "value": 3000 }
{ "if": "PowerBelow", "config": "RAGE_STARVED" }
{ "if": "ConfigOn", "flag": "HEAL_SINGLE" }
```

| Parameter | Meaning |
|---|---|
| `id` | A spell or aura id (an aura is the buff / debuff; its id is often **not** the id of the spell that applies it: look the aura up). |
| `value` | A number. Percent, rage / energy / mana points, a stack count, milliseconds ("Ms" in the name) or an enemy count, as the condition says. |
| `config` | Instead of `value`: **the name of a number from `AutoCast.conf`**, so the server owner can tune it (list below). |
| `flag` | For `ConfigOn` / `ConfigOff`: the name of an on/off switch from `AutoCast.conf` (list below). |
| `name` | Ignored; for readers. |

### Groups

Rules that share conditions can be grouped, so you do not repeat the condition on every line. A group's `when` is put in front of each rule's own `when`:

```json
{ "when": ["InCatForm"], "rows": [ { "spell": 50213, "name": "Tiger's Fury", "aim": "self" }, { "spell": 48572, "name": "Shred" } ] }
```

Groups can be nested.

## Conditions

"Mine" = cast by the player. "Ms" = milliseconds (1000 = 1 second). "Target" = the unit the rule aims at.

| Condition | Parameters | True when |
|---|---|---|
| `TargetHpBelowPct` / `TargetHpAtLeastPct` | value | the target's health % is below / at least this |
| `SelfHpBelowPct` | value | the player's health % is below this |
| `PowerAtLeast` / `PowerBelow` | value | the main power (rage, energy, mana, runic power) is at least / below this many points. Rage and runic power are shown /10 in game: 45 means 45 as the bar shows it. |
| `PowerPctAtLeast` / `PowerPctBelow` | value | the main power is at least / below this % of its maximum |
| `SelfAuraMissing` / `SelfAuraPresent` | id | the player does not have / has this aura |
| `SelfAuraStacksAtLeast` / `SelfAuraStacksBelow` | id, value | the aura on the player has at least / fewer than this many stacks (missing counts as 0 for "Below") |
| `SelfAuraRemainingBelowMs` | id, value | the aura on the player is **missing or** has less than this long left ("refresh it") |
| `SelfAuraRemainingAtLeastMs` | id, value | the aura is on the player with at least this long left (false when missing) |
| `TargetAuraMissingMine` | id | the player's aura is not on the target, or is about to expire (`AutoCast.RefreshMs` plus the spell's cast time): "keep it up" |
| `TargetAuraRemainingBelowMs` | id, value | the player's aura on the target is missing or has less than this long left |
| `TargetAuraRemainingAtLeastMineMs` | id, value | the player's aura is on the target with at least this long left (false when missing) |
| `TargetAuraRemainingBelowAnyMs` | id, value | the aura **from anyone** on the target is missing or below this (for shared debuffs such as Mangle, Faerie Fire) |
| `TargetAuraStacksAtLeastMine` / `TargetAuraStacksBelowMine` | id, value | the player's aura on the target has at least / fewer than this many stacks |
| `ComboPointsAtLeast` / `ComboPointsBelow` | value | combo points |
| `EnemiesNearTargetAtLeast` / `EnemiesNearTargetBelow` | value | at least / fewer than this many enemies are in combat in front of the player within `AutoCast.Aoe.Range`. Counts 0 if any of them has a crowd control that damage would break. |
| `InCatForm` / `InBearForm` / `NoForm` | | druid shapeshift state |
| `FormHeldAtLeastMs` | value | the current form has been kept this long |
| `EnergyAtMost` / `RageAtMost` | value | raw energy / displayed rage, whatever form the player is in |
| `ConfigOn` / `ConfigOff` | flag | that on/off switch of `AutoCast.conf` is on / off |
| `AutoShotIdle` | | hunter: Auto Shot is not currently repeating |
| `TargetCasting` | | the target is casting or channeling a spell with a cast timer right now; Auto Shot, wands and instant spells do not count (use it for interrupts and stuns) |
| `InMeleeRange` / `OutOfMeleeRange` | | the selected target is / is not within melee reach |
| `NoMeleeSpellQueued` | | no "next melee swing" ability (Heroic Strike, Cleave, Maul, Raptor Strike) is already waiting. Put it on those abilities so they are not queued twice. |
| `ManaPctAtLeast` | value | mana (not the form's power) is at least this % of its maximum |
| `TargetAttackingOther` | | the target is attacking someone other than you (the taunt condition) |
| `NotInBattleground` | | you are not in a battleground or arena |
| `DebuffWorthIt` | | an area weakening debuff (Demoralizing Roar / Shout, Thunder Clap) is worth its rage on this target: false for a caster (mage / priest / warlock class), a target below `AutoCast.Debuff.MinTargetHpPct`, or one `AutoCast.Debuff.TrivialLevels` or more levels below you; always true with `AutoCast.Debuff.EnemiesAlways` or more enemies near. See `AutoCast.conf.dist`. |
| `TargetWorthIt` | | a debuff that helps against any target (Hunter's Mark) is worth its cast: false for a target below `AutoCast.Debuff.MinTargetHpPct`, or one `AutoCast.Debuff.TrivialLevels` or more below you |
| `SpecIs` / `SpecIsNot` | value | most of the player's talents are / are not in this tree: 0, 1 or 2, in the order of the talent window (hunter: 0 Beast Mastery, 1 Marksmanship, 2 Survival). Without talents: in none. |
| `HasRangedWeapon` | | the player has a bow, gun, crossbow or other ranged weapon equipped, and it is not broken |
| `Opening` | | the pull: neither you nor the target is in combat yet, and AutoCast has not just cast at it. Put a cast-time spell behind it: that one cast is free. Off with `AutoCast.Opener.Enable = 0`. |
| `SpellKnown` / `SpellUnknown` | id | the player has / has not learned any rank of this spell (separates talent-only buttons in a shared list) |

### Config numbers (`"config": "NAME"`)

| Name | `AutoCast.conf` key | What it is |
|---|---|---|
| `BEAR_ENTER_ENERGY` | `AutoCast.Druid.Bearweave.EnterEnergy` | cat -> bear when energy <= this |
| `BEAR_LEAVE_RAGE` | `AutoCast.Druid.Bearweave.LeaveRage` | bear -> cat when rage <= this |
| `FORM_MIN_MS` | `AutoCast.Druid.Bearweave.MinFormMs` | never leave a form sooner than this (prevents flip-flop) |
| `PRED_HEAL_BELOW_PCT` | `AutoCast.Druid.PredatoryHeal.BelowPct` | only self-heal below this health % |
| `AOE_MIN_ENEMIES` | `AutoCast.Aoe.MinEnemies` | switch to the AoE button when at least this many enemies are in front of you |
| `HEAL_EMERGENCY_PCT` | `AutoCast.Heal.EmergencyPct` | target below this % health: fastest big heals, shields, cooldown heals |
| `HEAL_BIG_PCT` | `AutoCast.Heal.BigPct` | target below this %: the large efficient heals |
| `HEAL_TOPUP_PCT` | `AutoCast.Heal.TopUpPct` | target below this %: HoTs and small heals; at or above it, nothing is cast |
| `RAGE_DUMP` | `AutoCast.Rage.DumpAbove` | WARRIOR: Heroic Strike only above this much rage ("a ton"): rage is kept for the reactive / proc attacks |
| `RAGE_DUMP_BEAR` | `AutoCast.Rage.BearDumpAbove` | BEAR: Maul and filler Swipe only above this much rage |
| `RAGE_STARVED` | `AutoCast.Rage.StarvedBelow` | rage generators (Bloodrage) when rage is below this |
| `BARKSKIN_PCT` | `AutoCast.Defensive.BarkskinBelowPct` | druid: Barkskin below this % of your health |
| `PRIEST_SHIELD_PCT` | `AutoCast.Defensive.PowerWordShieldBelowPct` | priest: Power Word: Shield on yourself below this % of your health |
| `VIPER_BELOW_PCT` | `AutoCast.Hunter.ViperBelowPct` | hunter: Aspect of the Viper below this % of your mana (0 = never) |
| `VIPER_UNTIL_PCT` | `AutoCast.Hunter.ViperUntilPct` | hunter: back from Viper to the normal aspect at this % |
| `SHAMAN_RAGE_HP_PCT` | `AutoCast.Defensive.ShamanisticRageHpBelowPct` | shaman: Shamanistic Rage below this % of your health |
| `SHAMAN_RAGE_MANA_PCT` | `AutoCast.Defensive.ShamanisticRageManaBelowPct` | ... or below this % of your mana |
| `DK_DEF_PCT` | `AutoCast.Defensive.DeathKnightBelowPct` | death knight: Rune Tap / Vampiric Blood below this % of your health |
| `SHIFT_MIN_MANA_PCT` | `AutoCast.Druid.ShiftMinManaPct` | druid: SnareShift and bearweave stop below this % of your mana (AutoShift has no mana floor) |
| `WEAVE_WAIT_MS` | `AutoCast.Druid.Bearweave.WaitMs` | bearweave only: wait this long in a form before shifting out of it (time for the Bear to build rage) |

### Config switches (`"flag": "NAME"`)

| Name | `AutoCast.conf` key | What it is |
|---|---|---|
| `DRUID_AUTOSHIFT` | `AutoCast.Druid.AutoShift` | enter Cat/Bear Form when a feral druid has a target but no form |
| `DRUID_PREFER_BEAR` | `AutoCast.Druid.PreferBear` | which form AutoShift enters |
| `DRUID_BEARWEAVE` | `AutoCast.Druid.Bearweave` | cat <-> bear weaving by energy/rage thresholds |
| `DRUID_PREDATORY_HEAL` | `AutoCast.Druid.PredatoryHeal` | leave form to self-heal on a Predatory Swiftness proc |
| `HEAL_AOE_PULSE` | `AutoCast.Heal.AoePulse` | healers pulse their AoE heal on a selected friendly target |
| `HUNTER_ASPECTS` | `AutoCast.Hunter.Aspects` | AutoCast looks after a hunter's aspect in a fight |
| `HEAL_SINGLE` | `AutoCast.Heal.SingleTarget` | healers heal the selected friendly target, sized to what it needs |
| `DRUID_SNARESHIFT` | `AutoCast.Druid.SnareShift` | when snared / rooted, leave the current form and enter the SAME form again (breaks the snare) |

## Which profile is used (`key`)

AutoCast picks the profile by the player's **state**, not by talent spec. For the classes with one list the key is 0.

| Class | key 0 | key 1 | key 2 |
|---|---|---|---|
| Warrior | Battle Stance | Berserker Stance | Defensive Stance |
| Druid | Moonkin, or no form with an **enemy** selected | Cat Form and Bear Form (one profile; the rules are grouped by `InCatForm` / `InBearForm`) | Tree of Life, or no form with a **friend** selected |
| Priest | no form (damage on enemies, healing on friends) | not used | Shadowform |
| Mage, Warlock | first talent tree (Arcane / Affliction) | second (Fire / Demonology) | third (Frost / Destruction) |
| Hunter, Rogue, Paladin, Shaman, Death Knight | the only list | not used | not used |

## What is NOT in these files

The files hold the **spell priorities**. Things that are logic rather than a list are in the C++ engine (`src/Engine.cpp`) and cannot be written here: druid
shape-shifting (bearweave, SnareShift, AutoShift), the healer AoE pulse, starting auto-attack and Auto Shot, disengage, pausing for the player's own key presses,
and the rule that AutoCast never moves, turns or targets for you (so no Charge, Blink, ...).

Also left out on purpose: cooldowns of a minute or more, trinkets, potions, buffs and seals, totems, curses, pets (see `docs/DESIGN.md`).

## Adding or changing a rule

1. Find the spell id (Wowhead, or the game's `Spell.dbc`). Use the **top rank** id. For a condition on a buff / debuff use the **aura's** id.
2. Add the rule at the place in the list that matches its priority, and add the id + name to the file's `"spells"` list.
3. `python3 rotations/validate.py` must print `0 error(s)`.
4. `python3 docs/rotations/generate.py` to refresh the readable pages, and send both the JSON and the pages.
5. Test in game: the server logs `AutoCast: loaded N rotation profile(s)` at start-up and an `ERROR` naming the file and rule if something is wrong. A file with an error gives that
   class **no rotation** until it is fixed; the other classes are not affected.

Where the files are read from: `AutoCast.Rotations.Path` in `AutoCast.conf`; when empty, the `rotations/` folder of the module the server was compiled from.

## Hunter pets

`pet/hunter.json` holds the rules for the abilities of a hunter's pet. They have their own, shorter format (explained in the file's `_help`) and their own conditions
(listed at the top of `src/PetRotation.cpp`). `validate.py` checks this file too.
