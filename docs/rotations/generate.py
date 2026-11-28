#!/usr/bin/env python3
"""Writes one markdown file per class in this folder from src/Profiles.cpp, so the documented priorities can never drift from the code.

    python3 docs/rotations/generate.py          (run from the module folder; rewrites docs/rotations/*.md)

It reads the C++ source as text (no compiler needed): the spell constants, the named action lists (feral druid) and every
P.push_back({ CLASS_X, tree, "name", melee, <hostile actions>, <friendly actions> }) profile.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "..", "src", "Profiles.cpp")
text = open(SRC, encoding="utf-8").read()

CLASS_FILES = {
    "WARRIOR": "warrior", "PALADIN": "paladin", "HUNTER": "hunter", "ROGUE": "rogue", "PRIEST": "priest",
    "DEATH_KNIGHT": "death-knight", "SHAMAN": "shaman", "MAGE": "mage", "WARLOCK": "warlock", "DRUID": "druid",
}
CLASS_TITLES = {k: k.replace("_", " ").title() for k in CLASS_FILES}
TREE_NAMES = {
    "WARRIOR": ["Arms", "Fury", "Protection"], "PALADIN": ["Holy", "Protection", "Retribution"], "HUNTER": ["Beast Mastery", "Marksmanship", "Survival"],
    "ROGUE": ["Assassination", "Combat", "Subtlety"], "PRIEST": ["Discipline", "Holy", "Shadow"], "DEATH_KNIGHT": ["Blood", "Frost", "Unholy"],
    "SHAMAN": ["Elemental", "Enhancement", "Restoration"], "MAGE": ["Arcane", "Fire", "Frost"], "WARLOCK": ["Affliction", "Demonology", "Destruction"],
    "DRUID": ["Balance", "Feral Combat", "Restoration"],
}

# ------------------------------------------------------------------ helpers
def strip_comments(s):
    """remove // comments (not inside strings); keep /*[mem]*/ style tags out of the way of the parser"""
    out = []
    for line in s.split("\n"):
        in_str = False
        i = 0
        while i < len(line):
            c = line[i]
            if c == '"' and (i == 0 or line[i - 1] != "\\"):
                in_str = not in_str
            elif not in_str and line.startswith("//", i):
                line = line[:i]
                break
            i += 1
        out.append(line)
    return "\n".join(out)

def match_close(s, i, open_c, close_c):
    """index of the bracket closing the one at s[i] (string aware)"""
    depth = 0
    in_str = False
    while i < len(s):
        c = s[i]
        if c == '"' and s[i - 1] != "\\":
            in_str = not in_str
        elif not in_str:
            if c == open_c:
                depth += 1
            elif c == close_c:
                depth -= 1
                if depth == 0:
                    return i
        i += 1
    raise ValueError("unbalanced")

def split_top(s):
    """split on commas that are not inside (), {} or strings"""
    parts, depth, cur, in_str = [], 0, [], False
    for i, c in enumerate(s):
        if c == '"' and (i == 0 or s[i - 1] != "\\"):
            in_str = not in_str
        if not in_str:
            if c in "({":
                depth += 1
            elif c in ")}":
                depth -= 1
            elif c == "," and depth == 0:
                parts.append("".join(cur).strip())
                cur = []
                continue
        cur.append(c)
    tail = "".join(cur).strip()
    if tail:
        parts.append(tail)
    return parts

src = strip_comments(text)

# ------------------------------------------------------------------ spell constants (value + whether the source marks them as unverified)
consts = {}
for m in re.finditer(r"constexpr uint32\s+(.*?);", text, re.S):
    body = m.group(1)
    for cm in re.finditer(r"([A-Z][A-Z0-9_]*)\s*=\s*(\d+)\s*(/\*(.*?)\*/)?", body):
        consts[cm.group(1)] = (int(cm.group(2)), (cm.group(4) or "").strip())

def pretty(name):
    base = name.split("_", 1)[1] if "_" in name else name
    return " ".join(w.capitalize() for w in base.split("_"))

def spell(name):
    if name in consts:
        v, tag = consts[name]
        unv = " ⚠ unverified" if ("mem" in tag) else ""
        return f"{pretty(name)} ({v}){unv}"
    return name

# ------------------------------------------------------------------ conditions in words
CFG_FLAGS = {
    "CF_DRUID_AUTOSHIFT": "config `AutoCast.Druid.AutoShift`", "CF_DRUID_PREFER_BEAR": "config `AutoCast.Druid.PreferBear`",
    "CF_DRUID_BEARWEAVE": "config `AutoCast.Druid.Bearweave`", "CF_DRUID_PREDATORY_HEAL": "config `AutoCast.Druid.PredatoryHeal`",
    "CF_HEAL_AOE_PULSE": "config `AutoCast.Heal.AoePulse`", "CF_HEAL_SINGLE": "config `AutoCast.Heal.SingleTarget`",
}
CFG_NUMS = {
    "CN_BEAR_ENTER_ENERGY": "`AutoCast.Druid.Bearweave.EnterEnergy`", "CN_BEAR_LEAVE_RAGE": "`AutoCast.Druid.Bearweave.LeaveRage`",
    "CN_FORM_MIN_MS": "`AutoCast.Druid.Bearweave.MinFormMs`", "CN_PRED_HEAL_BELOW_PCT": "`AutoCast.Druid.PredatoryHeal.BelowPct`",
    "CN_AOE_MIN_ENEMIES": "`AutoCast.Aoe.MinEnemies`", "CN_DK_DEF_PCT": "`AutoCast.Defensive.DeathKnightBelowPct` (default 50)", "CN_BARKSKIN_PCT": "`AutoCast.Defensive.BarkskinBelowPct` (default 65)", "CN_SHAMAN_RAGE_HP_PCT": "`AutoCast.Defensive.ShamanisticRageHpBelowPct` (default 50)", "CN_SHAMAN_RAGE_MANA_PCT": "`AutoCast.Defensive.ShamanisticRageManaBelowPct` (default 20)", "CN_HEAL_EMERGENCY_PCT": "`AutoCast.Heal.EmergencyPct`", "CN_HEAL_BIG_PCT": "`AutoCast.Heal.BigPct`", "CN_HEAL_TOPUP_PCT": "`AutoCast.Heal.TopUpPct`",
}

def secs(ms):
    return f"{int(ms) / 1000:g}s"

def cond_text(call):
    call = call.strip()
    bands = {"emergency": "target health below `AutoCast.Heal.EmergencyPct` (default 40%)", "big": "target health below `AutoCast.Heal.BigPct` (default 70%)",
             "topUp": "target health below `AutoCast.Heal.TopUpPct` (default 90%)",
             "rageDump": "rage at least `AutoCast.Rage.DumpAbove` (default 80): a ton of rage, so reactive attacks are never starved", "rageDumpBear": "rage at least `AutoCast.Rage.BearDumpAbove` (default 0: spent as it comes in)",
             "rageStarved": "rage below `AutoCast.Rage.StarvedBelow` (default 15)",
             "noQueued": "no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting"}
    if call in bands:
        return bands[call]
    m = re.match(r"(on|off)\((\w+)\)$", call)
    if m:
        word = "is ON" if m.group(1) == "on" else "is OFF"
        return f"{CFG_FLAGS.get(m.group(2), m.group(2))} {word}"
    m = re.match(r"(cond|cfgc)\(C::(\w+)\s*(?:,\s*(.*))?\)$", call, re.S)
    if not m:
        return call
    kind, t, rest = m.group(1), m.group(2), m.group(3)
    args = [a.strip() for a in split_top(rest)] if rest else []
    if kind == "cfgc":
        v = CFG_NUMS.get(args[0], args[0])
        idv = ""
    else:
        idv = args[0] if args else "0"
        v = args[1] if len(args) > 1 else "0"
    aura = spell(idv) if idv not in ("0", "") else ""
    table = {
        "TargetHpBelowPct": f"target health below {v}%", "TargetHpAtLeastPct": f"target health at least {v}%", "SelfHpBelowPct": f"your health below {v}%",
        "PowerAtLeast": f"rage/energy/mana at least {v}", "PowerBelow": f"rage/energy/mana below {v}",
        "PowerPctAtLeast": f"power at least {v}%", "PowerPctBelow": f"power below {v}%",
        "SelfAuraMissing": f"you do NOT have {aura}", "SelfAuraPresent": f"you have {aura}",
        "SelfAuraStacksAtLeast": f"{aura} on you at {v}+ stacks", "SelfAuraStacksBelow": f"{aura} on you below {v} stacks",
        "SelfAuraRemainingBelowMs": f"{aura} on you missing or under {secs(v) if v.lstrip('-').isdigit() else v}",
        "SelfAuraRemainingAtLeastMs": f"{aura} on you with at least {secs(v) if v.lstrip('-').isdigit() else v} left",
        "TargetAuraMissingMine": f"your {aura} is NOT on the target, or about to run out (`AutoCast.RefreshMs` + its cast time)",
        "TargetAuraRemainingBelowMs": f"your {aura} on the target missing or under {secs(v) if v.lstrip('-').isdigit() else v}",
        "TargetAuraRemainingAtLeastMineMs": f"your {aura} on the target with at least {secs(v) if v.lstrip('-').isdigit() else v} left",
        "TargetAuraRemainingBelowAnyMs": f"{aura} (from anyone) on the target missing or under {secs(v) if v.lstrip('-').isdigit() else v}",
        "TargetAuraStacksAtLeastMine": f"your {aura} on the target at {v}+ stacks", "TargetAuraStacksBelowMine": f"your {aura} on the target below {v} stacks",
        "ComboPointsAtLeast": f"{v}+ combo points", "ComboPointsBelow": f"fewer than {v} combo points",
        "EnemiesNearTargetBelow": f"fewer than {v} enemies in combat in front of you within `AutoCast.Aoe.Range` (single-target mode)", "EnemiesNearTargetAtLeast": f"at least {v} enemies in combat in front of you within `AutoCast.Aoe.Range` (never when one of them has a breakable crowd control)",
        "InCatForm": "in Cat Form", "InBearForm": "in Bear Form", "NoForm": "in no form",
        "FormHeldAtLeastMs": f"current form held at least {v}", "EnergyAtMost": f"energy at most {v}", "RageAtMost": f"rage at most {v}",
        "AutoShotIdle": "Auto Shot is not repeating",
        "TargetCasting": "the target is casting a spell right now", "InMeleeRange": "the target is within melee reach", "OutOfMeleeRange": "the target is NOT within melee reach",
        "NoMeleeSpellQueued": "no other next-swing ability (Heroic Strike, Maul, Raptor Strike) is already waiting",
        "SpellKnown": f"you have learned {aura}", "SpellUnknown": f"you have NOT learned {aura}",
    }
    out = table.get(t, f"{t}({', '.join(args)})")
    return out

# ------------------------------------------------------------------ actions
ACTION_RE = re.compile(r"\{\s*([A-Z][A-Z0-9_]*)\s*,\s*Aim::(\w+)\s*,\s*\{")

def parse_actions(region, gate=None):
    """-> list of dicts, in source order, for every action entry in `region` (a source substring)"""
    acts = []
    for m in ACTION_RE.finditer(region):
        cs = m.end() - 1
        ce = match_close(region, cs, "{", "}")
        conds_src = region[cs + 1:ce]
        rest = region[ce + 1:]
        nm = re.match(r"\s*,\s*\"((?:[^\"\\]|\\.)*)\"\s*(,\s*true)?", rest)
        note = nm.group(1) if nm else ""
        unshift = bool(nm and nm.group(2))
        conds = [cond_text(c) for c in split_top(conds_src) if c.strip()]
        if gate:
            conds = [cond_text(gate)] + conds
        acts.append({"spell": m.group(1), "aim": m.group(2), "conds": conds, "note": note, "unshift": unshift, "pos": m.start()})
    return acts

# named lists:  Acts NAME = [gate(cond(...),] { ... } [)];
named = {}
for m in re.finditer(r"Acts\s+(\w+)\s*=\s*", src):
    start = m.end()
    gate = None
    rest = src[start:]
    gm = re.match(r"gate\(", rest)
    if gm:
        close = match_close(src, start + 3, "(", ")")
        inner = src[start + 5:close]
        parts = split_top(inner)
        gate = parts[0]
        region = ",".join(parts[1:])
    else:
        brace = src.index("{", start)
        close = match_close(src, brace, "{", "}")
        region = src[brace:close + 1]
    named[m.group(1)] = parse_actions(region, gate)

def list_from_arg(arg):
    """an argument of P.push_back: literal { ... }, join({ a, { ... }, b }) or a name -> ordered actions"""
    items = []
    for a in parse_actions(arg):
        items.append((a["pos"], [a]))
    for name, acts in named.items():
        for m in re.finditer(r"(?<![\w:])" + re.escape(name) + r"(?![\w(])", arg):
            items.append((m.start(), acts))
    items.sort(key=lambda t: t[0])
    flat = []
    for _, acts in items:
        flat.extend(acts)
    return flat

profiles = []
for m in re.finditer(r"P\.push_back\(\{", src):
    open_i = m.end() - 1
    close_i = match_close(src, open_i, "{", "}")
    args = split_top(src[open_i + 1:close_i])
    cm = re.match(r"CLASS_(\w+)", args[0])
    profiles.append({
        "cls": cm.group(1), "tree": int(args[1]), "name": args[2].strip('"'), "melee": args[3] == "true",
        "hostile": list_from_arg(args[4]) if len(args) > 4 else [],
        "friendly": list_from_arg(args[5]) if len(args) > 5 else [],
    })


# ------------------------------------------------------------------ big cooldowns: DOCUMENTATION ONLY
# AutoCast NEVER casts these. They are listed so a player knows which buttons stay in their own hands. Every id and cooldown length was read from the
# game's Spell.dbc (2026-11-26). (spell, id, cooldown in seconds, talent tree or "any", what it is for)
COOLDOWNS = {
    "DRUID": [
        ("Berserk", 50334, 180, "Feral", "offensive: Cat / Bear burst"), ("Survival Instincts", 61336, 180, "Feral", "defensive: big health buffer (Cat / Bear Form)"),
        ("Frenzied Regeneration", 22842, 180, "Feral", "defensive: self-heal (Bear Form)"), 
        ("Innervate", 29166, 180, "any", "utility: mana for you or an ally"), ("Nature's Swiftness", 17116, 180, "Restoration", "healing: instant big heal"),
        ("Force of Nature", 33831, 180, "Balance", "offensive: summons treants"), ("Starfall", 53201, 90, "Balance", "offensive: AoE burst"),
            ("Rebirth", 48477, 600, "any", "utility: combat resurrection"),
        ("Dash", 33357, 180, "Cat Form", "movement: speed burst"), ("Challenging Roar", 5209, 180, "Bear Form", "threat: forces nearby enemies onto you"),
        ("Tranquility", 48447, 480, "Restoration", "healing: a channelled group heal"), ],
    "WARRIOR": [
        ("Recklessness", 1719, 300, "Arms / Fury", "offensive: crits (needs Berserker Stance)"), ("Death Wish", 12292, 180, "Fury", "offensive: damage burst"), ("Bladestorm", 46924, 90, "Arms", "offensive: whirlwind burst"),
        ("Shield Wall", 871, 300, "Protection", "defensive: large damage reduction (needs Defensive Stance)"), ("Last Stand", 12975, 180, "Protection", "defensive: health buffer"),
            ("Mocking Blow", 47504, 120, "Battle Stance", "threat: forces one target onto you"),
        ("Intimidating Shout", 5246, 120, "any", "control: fears nearby enemies"), ("Challenging Shout", 1161, 180, "any", "threat: forces nearby enemies onto you"),
        ("Shattering Throw", 64382, 300, "any", "utility: removes an enemy's immunity"), 
],
    "MAGE": [
        ("Arcane Power", 12042, 120, "Arcane", "offensive burst"), ("Combustion", 11129, 120, "Fire", "offensive burst"), ("Icy Veins", 12472, 180, "Frost", "offensive burst"),
        ("Ice Block", 45438, 300, "any", "defensive: last resort, full immunity"), ("Evocation", 12051, 240, "any", "mana: refills your mana"), ("Mirror Image", 55342, 180, "any", "offensive: decoys that deal damage"),
    ],
    "ROGUE": [
        ("Adrenaline Rush", 13750, 180, "Combat", "offensive: energy burst"), ("Killing Spree", 51690, 120, "Combat", "offensive burst"), ("Blade Flurry", 13877, 120, "Combat", "offensive / cleave"),
        ("Shadow Dance", 51713, 60, "Subtlety", "offensive: opener abilities without stealth"), ("Evasion", 5277, 180, "any", "defensive: dodge"),
    ],
    "HUNTER": [
        ("Bestial Wrath", 19574, 120, "Beast Mastery", "offensive: your pet"), ("Rapid Fire", 3045, 300, "any", "offensive burst"), ("Deterrence", 19263, 90, "any", "defensive: dodge and parry"),
    ],
    "PALADIN": [
        ("Avenging Wrath", 31884, 180, "any (mainly Retribution)", "offensive burst"), ("Divine Protection", 498, 180, "any", "defensive: damage reduction"),
        ("Divine Shield", 642, 300, "any", "defensive: last resort, full immunity"),
            ],
    "DEATH_KNIGHT": [
        ("Dancing Rune Weapon", 49028, 90, "Blood", "offensive / threat"), 
        ("Summon Gargoyle", 49206, 180, "Unholy", "offensive burst"),
        ("Icebound Fortitude", 48792, 120, "any", "defensive: damage reduction"),
            ("Lichborne", 49039, 120, "any", "defensive: immunity to charm / fear / sleep"),
        ("Army of the Dead", 42650, 600, "any", "offensive: ghoul army"),
],
    "SHAMAN": [
        ("Elemental Mastery", 16166, 180, "Elemental", "offensive burst"), ("Feral Spirit", 51533, 180, "Enhancement", "offensive: summons two wolves"),
        
            ("Bloodlust / Heroism", 2825, 300, "any", "group buff: a group decision (Heroism for Alliance is 32182)"),
],
    "WARLOCK": [
        ("Metamorphosis", 47241, 180, "Demonology", "offensive burst"),
    ],
    "PRIEST": [
        ("Dispersion", 47585, 120, "Shadow", "defensive: damage reduction and mana"), ("Power Infusion", 10060, 120, "Discipline", "buff for yourself or an ally"),
        ("Pain Suppression", 33206, 180, "Discipline", "defensive: on an ally"), ("Guardian Spirit", 47788, 180, "Holy", "defensive: on an ally"),
    ],
}

# ------------------------------------------------------------------ category 2: spells that are simply NOT in the rotation (DOCUMENTATION ONLY)
# (name, reason). Every name was checked to exist in the game's Spell.dbc. AutoCast never casts any of them unless a rotation table above lists it.
R_MOVE  = "movement: the module never moves you"
R_CTRL  = "control: who to control, and when, is your decision (it can also break other crowd control)"
R_TAUNT = "threat: forcing a target onto you is your decision"
R_INT   = "interrupt: depends on what the enemy is casting, your decision"
R_BUFF  = "buff / seal / aura: set up before the fight, not part of a rotation"
R_PET   = "pet / summon: set up before the fight"
R_STEALTH = "stealth or opener: AutoCast stays out of the way while you are stealthed; you open the fight"
R_AOE   = "AoE: not part of the single-target rotation (only the feral druid's Swipe counts enemies so far)"
R_UTIL  = "utility (dispel, resurrection, travel ...): your decision"
R_FORM  = "form / stance / presence change: yours (the druid form options are off by default)"
R_LATER = "not in the lists yet: a candidate to add"
NOT_IN_ROTATION = {
    "WARRIOR": [(["Charge", "Intercept", "Heroic Leap", "Intervene"], R_MOVE), (["Hamstring", "Piercing Howl"], R_CTRL), (["Taunt"], R_TAUNT),
                (["Pummel", "Shield Bash"], R_INT), (["Battle Shout"], R_BUFF), (["Cleave", "Sweeping Strikes"], R_AOE),
                (["Berserker Rage"], "rage tool: Bloodrage already covers rage"), (["Disarm"], "1 minute cooldown but situational: only works on enemies that fight with weapons, so it stays yours"), (["Spell Reflection"], "defensive reaction to a spell: your decision")],
    "DRUID": [(["Feral Charge - Bear", "Feral Charge - Cat"], R_MOVE), (["Cyclone", "Entangling Roots", "Hibernate", "Soothe Animal", "Maim"], R_CTRL), (["Growl"], R_TAUNT),
              (["Cower"], "threat reduction: your decision"), (["Remove Curse", "Abolish Poison", "Cure Poison", "Revive"], R_UTIL),
              (["Mark of the Wild", "Gift of the Wild", "Thorns"], R_BUFF), (["Prowl", "Pounce", "Ravage"], R_STEALTH), (["Hurricane"], R_AOE),
              (["Typhoon"], "knockback: displaces enemies, your decision"), (["Nature's Grasp"], "1 minute cooldown, reactive: roots whoever hits you, your decision"), (["Travel Form", "Aquatic Form", "Moonkin Form", "Tree of Life"], R_FORM), (["Cat Form", "Dire Bear Form"], "form change: yours, except the optional AutoShift / Bearweave rows (listed under Form changes), which are OFF by default")],
    "MAGE": [(["Blink"], R_MOVE), (["Polymorph", "Frost Nova", "Cone of Cold"], R_CTRL), (["Counterspell"], R_INT),
             (["Arcane Intellect", "Arcane Brilliance", "Dalaran Brilliance", "Frost Armor", "Mage Armor", "Molten Armor", "Ice Barrier", "Mana Shield"], R_BUFF),
             (["Remove Curse", "Spellsteal", "Slow Fall", "Conjure Refreshment", "Ritual of Refreshment"], R_UTIL),
             (["Arcane Explosion", "Blizzard", "Flamestrike"], R_AOE), (["Fire Blast", "Scorch", "Ice Lance", "Arcane Barrage"], R_LATER + " (filler or mover buttons that guides use in special cases)")],
    "WARLOCK": [(["Demonic Circle: Summon"], R_MOVE), (["Fear", "Howl of Terror", "Banish", "Enslave Demon", "Death Coil", "Shadowfury"], R_CTRL),
                (["Curse of Agony", "Curse of the Elements", "Curse of Tongues", "Curse of Weakness", "Curse of Doom"], "curse: one curse per target, and which one is your choice"),
                (["Seed of Corruption", "Rain of Fire", "Hellfire"], R_AOE), (["Summon Imp", "Summon Voidwalker", "Summon Succubus", "Summon Felhunter", "Summon Felguard", "Ritual of Summoning", "Health Funnel"], R_PET),
                (["Fel Armor", "Demon Armor", "Unending Breath", "Soul Link"], R_BUFF), (["Create Soulstone", "Create Healthstone"], R_UTIL),
                (["Drain Life", "Drain Mana", "Shadowburn", "Searing Pain"], R_LATER)],
    "PRIEST": [(["Psychic Scream", "Mind Control", "Shackle Undead"], R_CTRL), (["Silence"], R_INT + " (and control)"), (["Dispel Magic", "Cure Disease", "Abolish Disease", "Mass Dispel", "Levitate", "Mind Vision", "Resurrection"], R_UTIL),
               (["Fade"], "threat reduction: your decision"), (["Power Word: Fortitude", "Prayer of Fortitude", "Divine Spirit", "Prayer of Spirit", "Shadow Protection", "Prayer of Shadow Protection", "Inner Fire", "Fear Ward"], R_BUFF),
               (["Mind Sear", "Holy Nova"], R_AOE), (["Lightwell"], R_PET), (["Shadowform", "Vampiric Embrace"], R_FORM),
               (["Binding Heal"], "heals you and the target together: not in the single-target lists"), (["Shadow Word: Death"], R_LATER + " (a mover filler for Shadow)"), (["Shadowfiend"], "pet: your decision, 5 minute cooldown")],
    "ROGUE": [(["Sprint", "Shadowstep"], R_MOVE), (["Gouge", "Blind", "Sap", "Cheap Shot", "Kidney Shot"], R_CTRL), (["Kick"], R_INT),
              (["Stealth", "Distract", "Garrote", "Ambush", "Premeditation"], R_STEALTH), (["Shadow Dance"], "1 minute cooldown, but it only helps with Ambush / Garrote / Cheap Shot rows, which the lists do not have yet"), (["Fan of Knives"], R_AOE),
              (["Feint"], "threat reduction: your decision"), (["Deadly Poison", "Instant Poison", "Wound Poison", "Crippling Poison"], R_BUFF + " (poisons are applied outside the fight)"),
              (["Disarm Trap", "Pick Pocket", "Pick Lock", "Tricks of the Trade"], R_UTIL), (["Shiv", "Expose Armor", "Deadly Throw"], R_LATER)],
    "HUNTER": [(["Disengage"], R_MOVE), (["Freezing Trap", "Frost Trap", "Snake Trap", "Immolation Trap", "Explosive Trap"], "trap: placed on the ground, your decision"),
               (["Concussive Shot", "Scatter Shot", "Wing Clip", "Scare Beast"], R_CTRL), (["Distracting Shot", "Misdirection"], R_TAUNT + " (or threat transfer)"),
               (["Aspect of the Hawk", "Aspect of the Dragonhawk", "Aspect of the Viper", "Aspect of the Monkey", "Aspect of the Pack", "Aspect of the Wild", "Trueshot Aura"], R_BUFF + " (mana swaps between aspects are yours)"),
               (["Mend Pet", "Call Pet", "Revive Pet", "Dismiss Pet"], R_PET), (["Feign Death", "Tranquilizing Shot", "Flare"], R_UTIL), (["Volley"], R_AOE), (["Kill Command"], R_LATER + " (a pet button)")],
    "PALADIN": [(["Repentance", "Turn Evil"], R_CTRL), (["Hand of Reckoning", "Righteous Defense"], R_TAUNT),
                (["Seal of Righteousness", "Seal of Command", "Seal of Vengeance", "Seal of Wisdom", "Seal of Light", "Seal of Justice", "Seal of Corruption"], "seal: the choice of seal is yours; Judgement needs one up"),
                (["Blessing of Might", "Blessing of Kings", "Blessing of Wisdom", "Blessing of Sanctuary", "Greater Blessing of Kings", "Devotion Aura", "Retribution Aura", "Crusader Aura", "Concentration Aura", "Righteous Fury", "Sacred Shield"], R_BUFF),
                (["Cleanse", "Purify", "Redemption", "Hand of Freedom", "Hand of Protection", "Hand of Sacrifice", "Hand of Salvation"], R_UTIL),
                (["Holy Wrath"], "only useful against undead and demons"), (["Avenger's Shield"], R_LATER + " (a Protection pull / threat button)"),
                (["Divine Plea"], "mana at a healing penalty: your decision"), (["Judgement of Light", "Judgement of Justice"], "only Judgement of Wisdom is used")],
    "DEATH_KNIGHT": [(["Death Grip"], R_MOVE + " (it pulls the target to you)"), (["Chains of Ice", "Strangulate"], R_CTRL), (["Mind Freeze"], R_INT), (["Dark Command"], R_TAUNT),
                     (["Blood Presence", "Frost Presence", "Unholy Presence"], R_FORM), (["Blood Boil", "Corpse Explosion"], R_AOE),
                     (["Raise Dead", "Raise Ally", "Path of Frost", "Death Gate"], R_UTIL), (["Death and Decay", "Rune Strike"], R_LATER + " (Death and Decay: Unholy AoE; Rune Strike: a tank spender)")],
    "SHAMAN": [(["Ghost Wolf"], R_MOVE), (["Hex", "Frost Shock", "Earthbind Totem"], R_CTRL), (["Wind Shear"], R_INT),
               (["Searing Totem", "Magma Totem", "Fire Elemental Totem", "Earth Elemental Totem", "Stoneskin Totem", "Strength of Earth Totem", "Windfury Totem", "Wrath of Air Totem", "Mana Spring Totem",
                 "Healing Stream Totem", "Mana Tide Totem", "Tremor Totem", "Grounding Totem"], "totem: dropped where you stand, your decision"),
               (["Lightning Shield", "Water Shield", "Flametongue Weapon", "Windfury Weapon", "Frostbrand Weapon", "Rockbiter Weapon", "Earthliving Weapon"], R_BUFF),
               (["Purge", "Cleanse Spirit", "Cure Toxins", "Water Walking", "Water Breathing", "Ancestral Spirit", "Astral Recall", "Totemic Recall", "Thunderstorm"], R_UTIL),
               (["Fire Nova", "Chain Lightning"], R_LATER + " (Fire Nova: Enhancement; Chain Lightning: Elemental)")],
}

def not_in_rotation_section(cls):
    groups = NOT_IN_ROTATION.get(cls)
    if not groups:
        return []
    out = ["## Never cast, category 2: spells that are simply not in the rotation", "",
           "These are not big cooldowns. AutoCast does not cast them because they are not part of a damage or healing rotation (movement, control, buffs, interrupts, pets ...), "
           "or because they are not in the lists yet. The reason is in the right-hand column.", "",
           "| Spell | Why it is not in the rotation |", "|---|---|"]
    for names, why in groups:
        for n in names:
            out.append(f"| {n} | {why} |")
    out.append("")
    return out

def cooldown_section(cls):
    rows = COOLDOWNS.get(cls)
    if not rows:
        return []
    out = ["## Never cast, category 1: big cooldowns (longer than a minute)", "",
           "Every spell below has a cooldown LONGER than a minute (a cast with a 1 minute cooldown or less is a rotation candidate: see the tables above, and the next category). **AutoCast never casts any of them**: they stay on your own bars, for you to press when the situation "
           "calls for it (burst windows, emergencies, group decisions). They are listed here so you know which buttons are still yours. "
           "(Casts with a cooldown of ONE MINUTE OR LESS are rotation candidates and are in the lists above where they make sense: for example Bloodrage, Enrage, Barkskin, Shamanistic Rage, Bash, Hammer of Justice, Shield Block, Bone Shield, Unbreakable Armor. The one long-cooldown exception is Lay on Hands (paladin, 20 minutes), cast as a last resort on a friend below 15% health.)",
           "| Spell | Id | Cooldown | Talent tree | What it is for |", "|---|---|---|---|---|"]
    for name, sid, cd, tree, why in rows:
        mins = f"{cd // 60} min" if cd % 60 == 0 else f"{cd} s"
        out.append(f"| {name} | {sid} | {mins} | {tree} | {why} |")
    out.append("")
    return out

# ------------------------------------------------------------------ output
DEFAULT_BLOCKLIST = {"slam"}   # the default of AutoCast.Blocklist in AutoCast.conf.dist

def table(acts):
    lines = ["| # | Spell | Target | Only when | Why / note |", "|---|---|---|---|---|"]
    for i, a in enumerate(acts, 1):
        when = "<br>".join(a["conds"]) if a["conds"] else "always (if the spell is ready and castable)"
        tgt = "yourself" if a["aim"] == "Self" else "selected target"
        note = a["note"] + (" *(leaves the druid form first)*" if a["unshift"] else "")
        if pretty(a["spell"]).lower() in DEFAULT_BLOCKLIST:
            note += " **(BLOCKED by default: AutoCast.Blocklist)**"
        lines.append(f"| {i} | {spell(a['spell'])} | {tgt} | {when} | {note} |")
    return "\n".join(lines)

HEADER_TXT = """Rules that apply to every row below (see `README.md` in this folder and `docs/DESIGN.md`):

- **Top to bottom, first row that can be cast wins**, once per tick. A row is skipped silently when its "Only when" is not true, the spell is not learned,
  it is on cooldown or the global cooldown, or the core says it cannot be cast right now (out of range, not enough rage/energy/mana, wrong position...).
- The spell id is the top rank; AutoCast casts the highest rank **you know**.
- Cast-time spells are skipped while you are moving. The module never moves, turns or targets for you.
"""

CLASS_NOTES = {
    "WARRIOR": ["**Chosen by STANCE, not by talent spec:** Battle Stance gives the first list, Berserker Stance the second, Defensive Stance the third (AutoCast never changes your stance). "
                "Spells you have not learned are skipped, so any spec can use any list. **Movement is yours:** AutoCast never casts Charge (11578) or Intercept (20252) (nor any other charge, leap or jump).",
                "**Rage:** rage is saved for the *reactive* and proc attacks, which come first: Victory Rush (right after a kill), Overpower (right after the target dodges), Revenge (right after you dodge, parry or block), "
                "Execute on Sudden Death. Heroic Strike is only a dump: it fires above `AutoCast.Rage.DumpAbove` (default 80, \"a ton\" of rage) and never while another next-swing ability "
                "is already waiting. Bloodrage only when rage is almost empty (`AutoCast.Rage.StarvedBelow`, default 15). "
                "**Slam is in the lists (it follows the simulator) but is BLOCKED by default** in the config (`AutoCast.Blocklist = \"Slam\"`): it is not worth its cast time and rage. Take it out of the blocklist to use it.", ""],
    "DRUID": ["**Chosen by FORM and TARGET, not by talent spec:** Cat or Bear Form gives the Feral list; Moonkin Form the first (Balance) list; Tree of Life the last (Restoration) list. "
              "In no form (or another form) an **enemy** selected gives the Balance list and a **friendly player** selected gives the Restoration list. "
              "With `AutoCast.Druid.AutoShift` on, a feral-spec druid out of form keeps the Feral list so its first rows can put you into Cat / Bear Form.",
              "**Bear Form:** with enough enemies in front of you (`AutoCast.Aoe.MinEnemies`, default 4) it is ONLY Swipe, Swipe, Swipe (plus Demoralizing Roar when it has run out): Lacerate, Mangle, Maul and the rest wait until fewer enemies "
              "are close, then the single-target list takes over. Bear has no reactive attacks, so rage is spent as it comes in (`AutoCast.Rage.BearDumpAbove`, default 0): Mangle, Lacerate and Faerie Fire first, then Swipe and Maul. "
              "**Movement is yours:** AutoCast never casts Feral Charge - Bear (16979) or Feral Charge - Cat (49376) (nor any other charge, leap or jump).", ""],
    "PRIEST": ["**Chosen by FORM:** Shadowform gives the Shadow list; otherwise one list serves Discipline and Holy (damage on an enemy, healing on a friend). "
               "Penance and Circle of Healing only exist for the specs that have them.", ""],
    "MAGE": ["**The talent tree is the tiebreaker for mages** (every mage knows Fireball, Frostbolt and Arcane Blast, so the spec is what picks the nuke). "
             "Evocation (a 4 minute cooldown) is not cast.", ""],
    "WARLOCK": ["**The talent tree is the tiebreaker for warlocks** (Shadow Bolt and Incinerate are known by everyone).", ""],
    "HUNTER": ["**One list for every spec.** Distance decides: in melee reach it uses Mongoose Bite and Raptor Strike (and swings), out of reach Auto Shot and the shots. "
               "Talent shots (Explosive, Chimera, Silencing, Black Arrow) are skipped when not learned.", ""],
    "SHAMAN": ["**One list for every spec.** Talent buttons sort themselves out (Lava Burst, Stormstrike, Lava Lash), and distance picks the filler: "
               "Lightning Bolt when out of melee reach. Earth Shock is only used by shamans who know Stormstrike.", ""],
    "ROGUE": ["**One list for every spec.** Mutilate needs two daggers, Backstab a dagger and a position behind the target, Envenom and Hemorrhage are talents: what you cannot cast is skipped.", ""],
    "PALADIN": ["**One list for every spec** (damage on an enemy, healing on a friend). The melee swing starts only when the target is in melee reach.", ""],
    "DEATH_KNIGHT": ["**One list for every spec.** Obliterate, Scourge Strike, Heart Strike and Frost Strike are talents and skipped when not learned; Death Coil is the runic power "
                     "spender for anyone without Frost Strike.", ""],
}

def druid_sections(ps):
    """The Feral profile holds the Cat rows, the Bear rows and the (off by default) form changes in one list; the docs show ONE FORM PER SECTION."""
    feral = [p for p in ps if p["tree"] == 1][0]
    def strip(acts, form_text):
        out = []
        for a in acts:
            if a["conds"] and a["conds"][0] == form_text:
                b = dict(a)
                b["conds"] = a["conds"][1:]
                out.append(b)
        return out
    def power_word(acts, word):
        return [dict(a, conds=[c.replace("rage/energy/mana", word) for c in a["conds"]]) for a in acts]
    cat = power_word(strip(feral["hostile"], "in Cat Form"), "energy")
    bear = power_word(strip(feral["hostile"], "in Bear Form"), "rage")
    shifts = [a for a in feral["hostile"] if not a["conds"] or a["conds"][0] not in ("in Cat Form", "in Bear Form")]
    sections = [
        {"name": "Cat Form", "melee": True, "hostile": cat, "friendly": []},
        {"name": "Bear Form", "melee": True, "hostile": bear, "friendly": []},
    ]
    for p in ps:                                                                  # Moonkin Form / no form + enemy (0); Tree of Life / no form + friend (2)
        if p["tree"] in (0, 2):
            sections.append(dict(p, hostile=power_word(p["hostile"], "mana"), friendly=power_word(p["friendly"], "mana")))
    sections.append({"name": "Form changes (all OFF by default: AutoCast.Druid.AutoShift, Bearweave, PredatoryHeal)", "melee": False, "hostile": shifts, "friendly": []})
    return sections

def write_class(cls):
    ps = sorted([p for p in profiles if p["cls"] == cls], key=lambda p: p["tree"])
    if cls == "DRUID":
        ps = druid_sections(ps)
    title = CLASS_TITLES[cls]
    notes = CLASS_NOTES.get(cls, [])
    out = [f"# {title}: rotation priorities", "",
           "*Generated from `src/Profiles.cpp` by `docs/rotations/generate.py`: do not edit by hand, change the code and run the script.*", "", HEADER_TXT] + notes
    for p in ps:
        out += [f"## {p['name']}", ""]
        if p["melee"]:
            out += ["While you are in the fight it keeps your auto-attack switched on and aimed at the selected enemy, like your `/startattack` macro (`AutoCast.AutoAttack`); it never turns the swing off.", ""]
        if p["hostile"]:
            out += ["### Enemy selected", "", table(p["hostile"]), ""]
        else:
            out += ["### Enemy selected", "", "No actions (this is a healing build: nothing is cast on enemies).", ""]
        if p["friendly"]:
            out += ["### Friendly player selected (healing: only the target you selected)", "", table(p["friendly"]), ""]
    out += cooldown_section(cls)
    out += not_in_rotation_section(cls)
    ids = [p for p in ps if any(("unverified" in spell(a["spell"])) for l in (p["hostile"], p["friendly"]) for a in l)]
    if ids:
        out += ["---", "", "⚠ *unverified*: the spell id was written from memory, not taken from the simulator files; check it in game on the first test.", ""]
    open(os.path.join(HERE, CLASS_FILES[cls] + ".md"), "w", encoding="utf-8").write("\n".join(out))
    return len(ps)

total = 0
for cls in CLASS_FILES:
    total += write_class(cls)

readme = ["# AutoCast rotation priorities", "",
          "One file per class: the order in which AutoCast tries each spell, and when. Generated from the code, so it is always what the server really does.", "",
          "| Class | File |", "|---|---|"]
for cls in CLASS_FILES:
    readme.append(f"| {CLASS_TITLES[cls]} | [{CLASS_FILES[cls]}.md]({CLASS_FILES[cls]}.md) |")
readme += ["", "## How to read them", "", HEADER_TXT,
           "## How the list for you is chosen", "",
           "By **state**, not by talent spec: class + stance or form (+ friend or enemy selected for druids). Distance to the target is a *condition* inside the lists "
           "(`the target is within melee reach` / `is NOT within melee reach`). Spells you have not learned are skipped, so one list serves every spec of a class. "
           "Only mages and warlocks still use the talent tree, because every mage knows Fireball, Frostbolt and Arcane Blast. Each class file starts with its own rule.", "",
           "**Rage users:** a warrior saves rage for the reactive / proc attacks (Victory Rush, Overpower, Revenge, Execute on Sudden Death) and dumps Heroic Strike only with a ton of "
           "rage (`AutoCast.Rage.DumpAbove`, default 80). A bear spends its rage as it comes in (`AutoCast.Rage.BearDumpAbove`, default 0), and in Swipe mode (3+ enemies) does nothing but Swipe. Neither dumps while another next-swing ability is waiting; "
           "Bloodrage only when rage is almost empty (`AutoCast.Rage.StarvedBelow`).", "",
           "## What is NOT in the priorities (on purpose)", "",
           "Big cooldowns (1 minute and longer: listed at the end of each class file, but never cast), trinkets, potions, Heroism / Bloodlust, stance and form dancing (except the druid options), "
           "totems, curses, pets, buffs and seals, swing-timer logic. See `docs/DESIGN.md` section 5b.", "",
           "**Movement abilities are always yours:** Charge, Intercept, Feral Charge (Bear and Cat), Heroic Leap and every other charge, leap or jump spell are never cast by AutoCast, "
           "even if a profile listed one (a rule in the engine, not just in the lists).", "",
           "## Sources", "", "Most lists are ported from the wowsims WotLK simulator (priorities only), merged by hand across the specs of a class. Subtlety, Holy Paladin, Discipline and the "
           "healing / enemy-damage lists of healers are hand-written standard builds. Every spell id was checked against the game's own Spell.dbc (name and rank).", "",
           f"*{total} profiles. Regenerate with `python3 docs/rotations/generate.py` from the module folder.*", ""]
open(os.path.join(HERE, "README.md"), "w", encoding="utf-8").write("\n".join(readme))
print(f"wrote {len(CLASS_FILES)} class files + README.md for {total} profiles", file=sys.stderr)
