# Warrior: rotation priorities

*Generated from `rotations/*.json` by `docs/rotations/generate.py`: do not edit by hand, change the JSON and run the script.*

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

**Chosen by STANCE, not by talent spec:** Battle Stance gives the first list, Berserker Stance the second, Defensive Stance the third (AutoCast never changes your stance). Spells you have not learned are skipped, so any spec can use any list. **Movement is yours:** AutoCast never casts Charge (11578) or Intercept (20252) (nor any other charge, leap or jump).
**Rage:** rage is saved for the *reactive* and proc attacks, which come first: Victory Rush (right after a kill), Overpower (right after the target dodges), Revenge (right after you dodge, parry or block), Execute on Sudden Death. Heroic Strike is only a dump: it fires above `AutoCast.Rage.DumpAbove` (default 80, "a ton" of rage) and never while another next-swing ability is already waiting. Bloodrage only when rage is almost empty (`AutoCast.Rage.StarvedBelow`, default 15). **Slam is in the lists (it follows the simulator) but is BLOCKED by default** in the config (`AutoCast.Blocklist = "Slam"`): it is not worth its cast time and rage. Take it out of the blocklist to use it.

## Warrior / Battle Stance

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Shield Bash (72) | selected target | the target is casting a spell with a cast timer right now | Shield Bash (12 s cooldown): interrupts a target that is casting (needs a shield: skipped without one) |
| 2 | Spell Reflection (23920) | yourself | the target is casting a spell with a cast timer right now | Spell Reflection (10 s cooldown) while the target is casting and the interrupt is not ready (needs a shield) |
| 3 | Victory Rush (34428) | selected target | always (if the spell is ready and castable) | Victory Rush (reactive: only right after you killed something) |
| 4 | Bloodrage (2687) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Bloodrage when rage is almost empty |
| 5 | Berserker Rage (18499) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready (skipped where the stance does not allow it) |
| 6 | Battle Shout (47436) | yourself | Battle Shout (47436) on you missing or under 3s | keep Battle Shout up |
| 7 | Sweeping Strikes (12328) | yourself | at least 2 enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control) | Sweeping Strikes (30 s cooldown) when 2 or more enemies are in front of you |
| 8 | Sunder Armor (47467) | selected target | your Sunder Armor (58567) on the target below 5 stacks | Sunder Armor: build to 5 stacks |
| 9 | Sunder Armor (47467) | selected target | your Sunder Armor (58567) on the target missing or under 4s | Sunder Armor: refresh before the stacks fall off |
| 10 | Overpower (7384) | selected target | always (if the spell is ready and castable) | Overpower (reactive: only right after the target dodged) |
| 11 | Execute (47471) | selected target | you have Sudden Death (52437) | Execute on a Sudden Death proc (works above 20% health) |
| 12 | Rend (47465) | selected target | your Rend (47465) is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time) | keep Rend up |
| 13 | Mortal Strike (47486) | selected target | always (if the spell is ready and castable) | Mortal Strike |
| 14 | Execute (47471) | selected target | target health below 20% | Execute (target under 20% health) |
| 15 | Slam (47475) | selected target | rage/energy/mana at least 45 | Slam, only with rage to spare (45 = Mortal Strike 30 + Slam 15) **(BLOCKED by default: AutoCast.Blocklist)** |
| 16 | Cleave (47520) | selected target | at least 2 enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control)<br>rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Cleave instead of Heroic Strike: 2 or more enemies in front of you, only with a ton of rage |
| 17 | Heroic Strike (47450) | selected target | rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Heroic Strike: only with a ton of rage |

## Warrior / Berserker Stance

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Pummel (6552) | selected target | the target is casting a spell with a cast timer right now | Pummel (10 s cooldown): interrupts a target that is casting |
| 2 | Victory Rush (34428) | selected target | always (if the spell is ready and castable) | Victory Rush (reactive: only right after you killed something) |
| 3 | Bloodrage (2687) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Bloodrage when rage is almost empty |
| 4 | Berserker Rage (18499) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready |
| 5 | Battle Shout (47436) | yourself | Battle Shout (47436) on you missing or under 3s | keep Battle Shout up |
| 6 | Sunder Armor (47467) | selected target | your Sunder Armor (58567) on the target below 5 stacks | Sunder Armor: build to 5 stacks |
| 7 | Sunder Armor (47467) | selected target | your Sunder Armor (58567) on the target missing or under 4s | Sunder Armor: refresh before the stacks fall off |
| 8 | Bloodthirst (23881) | selected target | always (if the spell is ready and castable) | Bloodthirst |
| 9 | Whirlwind (1680) | selected target | the target is within melee reach | Whirlwind |
| 10 | Slam (47475) | selected target | you have Slam! (46916) | Slam on a Bloodsurge proc **(BLOCKED by default: AutoCast.Blocklist)** |
| 11 | Execute (47471) | selected target | target health below 20% | Execute (target under 20% health) |
| 12 | Cleave (47520) | selected target | at least 2 enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control)<br>rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Cleave instead of Heroic Strike: 2 or more enemies in front of you, only with a ton of rage |
| 13 | Heroic Strike (47450) | selected target | rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Heroic Strike: only with a ton of rage |

## Warrior / Defensive Stance

While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.

### Enemy selected

| # | Spell | Target | Only when | Why / note |
|---|---|---|---|---|
| 1 | Shield Bash (72) | selected target | the target is casting a spell with a cast timer right now | Shield Bash (12 s cooldown): interrupts a target that is casting |
| 2 | Spell Reflection (23920) | yourself | the target is casting a spell with a cast timer right now | Spell Reflection (10 s cooldown) while the target is casting and the interrupt is not ready |
| 3 | Victory Rush (34428) | selected target | always (if the spell is ready and castable) | Victory Rush (reactive: only right after you killed something) |
| 4 | Bloodrage (2687) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Bloodrage when rage is almost empty (threat needs rage) |
| 5 | Berserker Rage (18499) | yourself | rage below `AutoCast.Rage.StarvedBelow` (default 15) | Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready (skipped where the stance does not allow it) |
| 6 | Revenge (57823) | selected target | always (if the spell is ready and castable) | Revenge (reactive: only right after you dodged / parried / blocked) |
| 7 | Shield Slam (47488) | selected target | always (if the spell is ready and castable) | Shield Slam |
| 8 | Thunder Clap (47502) | selected target | the target is within melee reach<br>the debuff is worth its rage: target is not a caster, not nearly dead, not trivial (or several enemies are near), see `AutoCast.Debuff.*`<br>your Thunder Clap (47502) on the target missing or under 2s | keep Thunder Clap up |
| 9 | Demoralizing Shout (25203) | selected target | the target is within melee reach<br>the debuff is worth its rage: target is not a caster, not nearly dead, not trivial (or several enemies are near), see `AutoCast.Debuff.*`<br>Demoralizing Shout (47437) (from anyone) on the target missing or under 2s | keep Demoralizing Shout up |
| 10 | Commanding Shout (47440) | yourself | Commanding Shout (47440) on you missing or under 3s | keep Commanding Shout up |
| 11 | Shield Block (2565) | yourself | always (if the spell is ready and castable) | Shield Block on its 60 s cooldown (more blocks: Revenge and block damage) |
| 12 | Heroic Throw (57755) | selected target | the target is NOT within melee reach | Heroic Throw (60 s cooldown) at a target out of melee reach |
| 13 | Devastate (47498) | selected target | always (if the spell is ready and castable) | Devastate (talent: also builds Sunder Armor) |
| 14 | Sunder Armor (47467) | selected target | you have NOT learned Devastate (47498)<br>your Sunder Armor (58567) on the target below 5 stacks | Sunder Armor to 5 stacks (only without Devastate) |
| 15 | Cleave (47520) | selected target | at least 2 enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control)<br>rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Cleave instead of Heroic Strike: 2 or more enemies in front of you, threat dump, only with a ton of rage |
| 16 | Heroic Strike (47450) | selected target | rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved<br>no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting | Heroic Strike: threat dump, only with a ton of rage |

## Never cast, category 1: big cooldowns (longer than a minute)

Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. (Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)
| Spell | Id | Cooldown | Talent tree | What it is for |
|---|---|---|---|---|
| Recklessness | 1719 | 5 min | Arms / Fury | offensive: crits (needs Berserker Stance) |
| Death Wish | 12292 | 3 min | Fury | offensive: damage burst |
| Bladestorm | 46924 | 90 s | Arms | offensive: whirlwind burst |
| Shield Wall | 871 | 5 min | Protection | defensive: large damage reduction (needs Defensive Stance) |
| Last Stand | 12975 | 3 min | Protection | defensive: health buffer |
| Mocking Blow | 47504 | 2 min | Battle Stance | threat: forces one target onto you |
| Intimidating Shout | 5246 | 2 min | any | control: fears nearby enemies |
| Challenging Shout | 1161 | 3 min | any | threat: forces nearby enemies onto you |
| Shattering Throw | 64382 | 5 min | any | utility: removes an enemy's immunity |

## Never cast, category 2: spells that are simply not in the rotation

These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), or because they are not in the lists yet. The reason is in the right-hand column.

| Spell | Why it is not in the rotation |
|---|---|
| Charge | movement: the module never moves you |
| Intercept | movement: the module never moves you |
| Heroic Leap | movement: the module never moves you |
| Intervene | movement: the module never moves you |
| Hamstring | control: who to control, and when, is your decision (it can also break other crowd control) |
| Piercing Howl | control: who to control, and when, is your decision (it can also break other crowd control) |
| Taunt | threat: forcing a target onto you is your decision |
| Disarm | 1 minute cooldown but situational: only works on enemies that fight with weapons, so it stays yours |
