# AutoCast rotation priorities

One file per class: the order in which AutoCast tries each spell, and when. Generated from the code, so it is always what the server really does.

| Class | File |
|---|---|
| Warrior | [warrior.md](warrior.md) |
| Paladin | [paladin.md](paladin.md) |
| Hunter | [hunter.md](hunter.md) |
| Rogue | [rogue.md](rogue.md) |
| Priest | [priest.md](priest.md) |
| Death Knight | [death-knight.md](death-knight.md) |
| Shaman | [shaman.md](shaman.md) |
| Mage | [mage.md](mage.md) |
| Warlock | [warlock.md](warlock.md) |
| Druid | [druid.md](druid.md) |

## How to read them

Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.

## How the list for you is chosen

By **state**, not by talent spec: class + stance or form (+ friend or enemy selected for druids). Distance to the target is a *condition* inside the lists (`the target is within melee reach` / `is NOT within melee reach`). Spells you have not learned are skipped, so one list serves every spec of a class. Only mages and warlocks still use the talent tree, because every mage knows Fireball, Frostbolt and Arcane Blast. Each class file starts with its own rule.

**Rage users:** a warrior saves rage for the reactive / proc attacks (Victory Rush, Overpower, Revenge, Execute on Sudden Death) and dumps Heroic Strike only with a ton of rage (`AutoCast.Rage.DumpAbove`, default 80). A bear spends its rage as it comes in (`AutoCast.Rage.BearDumpAbove`, default 0), and in Swipe mode (3+ enemies) does nothing but Swipe. Neither dumps while another next-swing ability is waiting; Bloodrage only when rage is almost empty (`AutoCast.Rage.StarvedBelow`).

## What is NOT in the priorities (on purpose)

Big cooldowns (1 minute and longer: listed at the end of each class file, but never cast), trinkets, potions, Heroism / Bloodlust, stance and form dancing (except the druid options), totems, curses, pets, buffs and seals, swing-timer logic. See `docs/DESIGN.md` section 5b.

**Movement abilities are always yours:** Charge, Intercept, Feral Charge (Bear and Cat), Heroic Leap and every other charge, leap or jump spell are never cast by AutoCast, even if a profile listed one (a rule in the engine, not just in the lists).

## Sources

Most lists are ported from the wowsims WotLK simulator (priorities only), merged by hand across the specs of a class. Subtlety, Holy Paladin, Discipline and the healing / enemy-damage lists of healers are hand-written standard builds. Every spell id was checked against the game's own Spell.dbc (name and rank).

*21 profiles. Regenerate with `python3 docs/rotations/generate.py` from the module folder.*
