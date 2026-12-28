#!/usr/bin/env python3
"""Checks the rotation JSON files in this folder WITHOUT compiling or starting the server.

    python3 rotations/validate.py              (from the module folder; checks every rotations/*.json)
    python3 rotations/validate.py warrior.json (just one file)

It reports the same mistakes the server would log when it loads the files (unknown condition names, a spell that is not a number, a
rule that is not in a list ...) plus a few softer warnings (a "name" that does not match the id). Exit code 1 = at least one error.
The valid condition / config / flag names are read from src/Engine.h, so this script cannot drift from the code.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE_H = os.path.join(HERE, "..", "src", "Engine.h")

CLASSES = ["WARRIOR", "PALADIN", "HUNTER", "ROGUE", "PRIEST", "DEATH_KNIGHT", "SHAMAN", "MAGE", "WARLOCK", "DRUID"]
FILE_OF = {"DEATH_KNIGHT": "death-knight"}   # every other class: the lower-case class name
AIMS = ("target", "self")

# parameters each condition uses. "id" = a spell / aura id, "value" = a number (or "config" = the name of a config number from
# AutoCast.conf), "flag" = the name of a config switch. Anything not listed here takes no parameters.
NEEDS_ID = {"SelfAuraMissing", "SelfAuraPresent", "SelfAuraStacksAtLeast", "SelfAuraStacksBelow", "SelfAuraRemainingBelowMs", "SelfAuraRemainingAtLeastMs",
            "TargetAuraMissingMine", "TargetAuraRemainingBelowMs", "TargetAuraRemainingAtLeastMineMs", "TargetAuraRemainingBelowAnyMs",
            "TargetAuraStacksAtLeastMine", "TargetAuraStacksBelowMine", "SpellKnown", "SpellUnknown"}
NEEDS_VALUE = {"TargetHpBelowPct", "TargetHpAtLeastPct", "SelfHpBelowPct", "PowerAtLeast", "PowerBelow", "PowerPctAtLeast", "PowerPctBelow",
               "SelfAuraStacksAtLeast", "SelfAuraStacksBelow", "SelfAuraRemainingBelowMs", "SelfAuraRemainingAtLeastMs",
               "TargetAuraRemainingBelowMs", "TargetAuraRemainingAtLeastMineMs", "TargetAuraRemainingBelowAnyMs",
               "TargetAuraStacksAtLeastMine", "TargetAuraStacksBelowMine", "ComboPointsAtLeast", "ComboPointsBelow",
               "EnemiesNearTargetBelow", "EnemiesNearTargetAtLeast", "FormHeldAtLeastMs", "EnergyAtMost", "RageAtMost", "ManaPctAtLeast", "SpecIs", "SpecIsNot"}
NEEDS_FLAG = {"ConfigOn", "ConfigOff"}


def engine_names():
    """(condition names, config switch names, config number names) from src/Engine.h"""
    src = open(ENGINE_H, encoding="utf-8").read()
    src = re.sub(r"//[^\n]*", "", src)
    cond = re.search(r"enum class Cond : uint8\s*\{(.*?)\};", src, re.S).group(1)
    flags = re.search(r"enum CfgFlag : int32\s*\{(.*?)\};", src, re.S).group(1)
    nums = re.search(r"enum CfgNum : int32\s*\{(.*?)\};", src, re.S).group(1)
    ids = lambda blk, prefix: [n for n in re.findall(r"[A-Za-z_][A-Za-z_0-9]*", blk) if n.startswith(prefix) and n != prefix + "COUNT"]
    return (set(n for n in re.findall(r"[A-Za-z_][A-Za-z_0-9]*", cond)),
            set(n[3:] for n in ids(flags, "CF_")),
            set(n[3:] for n in ids(nums, "CN_")))


COND_NAMES, FLAG_NAMES, NUM_NAMES = engine_names()


class Report:
    def __init__(self):
        self.errors = []
        self.warnings = []

    def err(self, where, msg):
        self.errors.append("%s: %s" % (where, msg))

    def warn(self, where, msg):
        self.warnings.append("%s: %s" % (where, msg))


def is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def check_cond(c, where, rep):
    """returns the normalised condition (type, id, value, config, flag) or None"""
    if isinstance(c, str):
        c = {"if": c}
    if not isinstance(c, dict):
        rep.err(where, "a condition must be a name (\"TargetCasting\") or an object ({\"if\": \"PowerAtLeast\", \"value\": 45})")
        return None
    unknown = set(c) - {"if", "id", "value", "config", "flag", "name"}
    if unknown:
        rep.err(where, "unknown key(s) in a condition: %s" % ", ".join(sorted(unknown)))
    t = c.get("if")
    if t not in COND_NAMES:
        rep.err(where, "unknown condition %r (valid names are in the \"Cond\" list of src/Engine.h, see rotations/README.md)" % (t,))
        return None
    ok = True
    if "id" in c and not is_int(c["id"]):
        rep.err(where, "\"id\" must be a number"); ok = False
    if "value" in c and not is_int(c["value"]):
        rep.err(where, "\"value\" must be a whole number"); ok = False
    if "config" in c and c["config"] not in NUM_NAMES:
        rep.err(where, "unknown \"config\" %r (valid: %s)" % (c["config"], ", ".join(sorted(NUM_NAMES)))); ok = False
    if "flag" in c and c["flag"] not in FLAG_NAMES:
        rep.err(where, "unknown \"flag\" %r (valid: %s)" % (c["flag"], ", ".join(sorted(FLAG_NAMES)))); ok = False
    if t in NEEDS_ID and "id" not in c:
        rep.err(where, "%s needs an \"id\" (the spell / aura id)" % t); ok = False
    if t in NEEDS_VALUE and "value" not in c and "config" not in c:
        rep.err(where, "%s needs a \"value\" (or a \"config\" name)" % t); ok = False
    if t in NEEDS_FLAG and "flag" not in c:
        rep.err(where, "%s needs a \"flag\"" % t); ok = False
    if "value" in c and "config" in c:
        rep.warn(where, "both \"value\" and \"config\": the config number wins, \"value\" is ignored")
    if t not in NEEDS_ID and "id" in c:
        rep.warn(where, "%s does not use \"id\"" % t)
    if t not in NEEDS_VALUE and ("value" in c or "config" in c):
        rep.warn(where, "%s does not use \"value\" / \"config\"" % t)
    if not ok:
        return None
    return dict(type=t, id=c.get("id", 0), v=c.get("value", 0), cfg=c.get("config"), flag=c.get("flag"))


def check_rows(rows, where, rep, catalog, gate=None):
    """returns a flat list of normalised rows (groups are expanded: the group's conditions are put first on every row inside)"""
    out = []
    if not isinstance(rows, list):
        rep.err(where, "must be a list [ ... ]")
        return out
    for i, r in enumerate(rows):
        w = "%s[%d]" % (where, i)
        if not isinstance(r, dict):
            rep.err(w, "each entry must be an object { ... }")
            continue
        if "rows" in r:   # a group: shared conditions + rows
            unknown = set(r) - {"when", "rows", "note"}
            if unknown:
                rep.err(w, "unknown key(s) in a group: %s" % ", ".join(sorted(unknown)))
            g = []
            for j, c in enumerate(r.get("when", [])):
                n = check_cond(c, "%s.when[%d]" % (w, j), rep)
                if n:
                    g.append(n)
            if not r.get("when"):
                rep.err(w, "a group needs a non-empty \"when\"")
            for sub in check_rows(r["rows"], w + ".rows", rep, catalog):
                sub["conds"] = g + sub["conds"]
                out.append(sub)
            continue
        unknown = set(r) - {"spell", "name", "aim", "when", "note", "unshift"}
        if unknown:
            rep.err(w, "unknown key(s): %s" % ", ".join(sorted(unknown)))
        sid = r.get("spell")
        if not is_int(sid) or sid <= 0:
            rep.err(w, "\"spell\" must be a spell id (a positive number)")
            continue
        aim = r.get("aim", "target")
        if aim not in AIMS:
            rep.err(w, "\"aim\" must be \"target\" or \"self\"")
        if "name" in r and str(sid) in catalog and catalog[str(sid)] != r["name"]:
            rep.warn(w, "name %r does not match the \"spells\" list entry %r for id %d" % (r["name"], catalog[str(sid)], sid))
        if str(sid) not in catalog:
            rep.warn(w, "spell %d (%s) is not in this file's \"spells\" list: add it so others can find it" % (sid, r.get("name", "?")))
        if "note" in r and not isinstance(r["note"], str):
            rep.err(w, "\"note\" must be text")
        if "unshift" in r and not isinstance(r["unshift"], bool):
            rep.err(w, "\"unshift\" must be true or false")
        conds = []
        when = r.get("when", [])
        if not isinstance(when, list):
            rep.err(w, "\"when\" must be a list")
            when = []
        for j, c in enumerate(when):
            n = check_cond(c, "%s.when[%d]" % (w, j), rep)
            if n:
                conds.append(n)
        out.append(dict(spell=sid, aim="Victim" if aim == "target" else "Self", conds=conds, note=r.get("note", ""), unshift=bool(r.get("unshift", False))))
    return out


def load_file(path, rep):
    """parses one file; returns [profile dicts] (normalised, groups expanded) or None when it cannot be read"""
    base = os.path.basename(path)
    try:
        data = json.load(open(path, encoding="utf-8"))
    except json.JSONDecodeError as e:
        rep.err(base, "not valid JSON: %s (line %d, column %d)" % (e.msg, e.lineno, e.colno))
        return None
    if not isinstance(data, dict):
        rep.err(base, "the file must be one { ... } object")
        return None
    unknown = set(data) - {"_help", "class", "spells", "profiles"}
    if unknown:
        rep.err(base, "unknown top-level key(s): %s" % ", ".join(sorted(unknown)))
    cls = data.get("class")
    if cls not in CLASSES:
        rep.err(base, "\"class\" must be one of: %s" % ", ".join(CLASSES))
        return None
    if base != FILE_OF.get(cls, cls.lower()) + ".json":
        rep.warn(base, "the file for %s should be called %s.json" % (cls, FILE_OF.get(cls, cls.lower())))
    catalog = data.get("spells", {})
    if not isinstance(catalog, dict):
        rep.err(base, "\"spells\" must be an object { \"id\": \"Spell Name\" }")
        catalog = {}
    for k, v in catalog.items():
        if not k.isdigit() or not isinstance(v, str):
            rep.err(base + ".spells", "entries look like \"47486\": \"Mortal Strike\" (got %r: %r)" % (k, v))
    profs = data.get("profiles")
    if not isinstance(profs, list) or not profs:
        rep.err(base, "\"profiles\" must be a non-empty list")
        return None
    out, seen = [], set()
    for i, p in enumerate(profs):
        w = "%s profiles[%d]" % (base, i)
        if not isinstance(p, dict):
            rep.err(w, "each profile must be an object")
            continue
        unknown = set(p) - {"key", "name", "meleeAutoAttack", "rotation", "friendly"}
        if unknown:
            rep.err(w, "unknown key(s): %s" % ", ".join(sorted(unknown)))
        key = p.get("key")
        if not is_int(key) or not 0 <= key <= 2:
            rep.err(w, "\"key\" must be 0, 1 or 2 (what the key means per class: see rotations/README.md)")
            continue
        if key in seen:
            rep.err(w, "key %d is used twice in this file" % key)
        seen.add(key)
        if not isinstance(p.get("name"), str) or not p.get("name"):
            rep.err(w, "\"name\" must be text")
        if not isinstance(p.get("meleeAutoAttack", False), bool):
            rep.err(w, "\"meleeAutoAttack\" must be true or false")
        rot = check_rows(p.get("rotation"), w + " rotation", rep, catalog)
        if not rot:
            rep.err(w, "\"rotation\" must contain at least one rule")
        fr = check_rows(p["friendly"], w + " friendly", rep, catalog) if "friendly" in p else []
        out.append(dict(cls=cls, tree=key, name=p.get("name", ""), melee=bool(p.get("meleeAutoAttack", False)), rotation=rot, friendly=fr))
    return out


def check_pet_file(path, rep):
    """rotations/pet/*.json (hunter pet abilities, src/PetRotation.cpp); returns the number of rules"""
    base = "pet/" + os.path.basename(path)
    src = open(os.path.join(HERE, "..", "src", "PetRotation.cpp"), encoding="utf-8").read()
    block = src[src.index("#define AC_PET_CONDS(X)"):src.index("enum class PC")]
    conds = {m[0]: m[1] or "" for m in re.findall(r"X\((\w+)\)[ \t]*(/\*.*?\*/)?", block)}
    try:
        rules = json.load(open(path, encoding="utf-8"))["rules"]
    except (json.JSONDecodeError, KeyError, TypeError) as e:
        rep.err(base, "not valid: %s" % e)
        return 0
    for i, r in enumerate(rules):
        w = "%s rules[%d] (%s)" % (base, i, r.get("note", "?"))
        unknown = set(r) - {"note", "aim", "special", "petDead", "spells", "whenAny"}
        if unknown:
            rep.err(w, "unknown key(s): %s" % ", ".join(sorted(unknown)))
        if not isinstance(r.get("note"), str):
            rep.err(w, "\"note\" is missing")
        if r.get("aim", "target") not in ("target", "self", "owner"):
            rep.err(w, "\"aim\" must be target, self or owner")
        if not r.get("spells") or not all(isinstance(s, dict) and is_int(s.get("spell")) for s in r["spells"]):
            rep.err(w, "\"spells\" must be a list of { \"spell\": id, \"name\": ... }")
        for g in r.get("whenAny", []):
            if not isinstance(g, list) or not g:
                rep.err(w, "\"whenAny\" must be a list of non-empty lists of conditions")
                continue
            for c in g:
                c = {"if": c} if isinstance(c, str) else c
                t = c.get("if")
                if t not in conds:
                    rep.err(w, "unknown condition %r (see the list at the top of src/PetRotation.cpp)" % t)
                    continue
                for key, mark in (("value", "/* v"), ("id", "/* id")):
                    if conds[t].startswith(mark) != is_int(c.get(key)):
                        rep.err(w, "%s: \"%s\" is %s" % (t, key, "missing" if conds[t].startswith(mark) else "not used"))
    return len(rules)


def main(argv):
    files = [os.path.join(HERE, a) if not os.path.isabs(a) and not os.path.exists(a) else a for a in argv] or \
            sorted(os.path.join(HERE, f) for f in os.listdir(HERE) if f.endswith(".json"))
    rep = Report()
    total = 0
    for f in files:
        ps = load_file(f, rep)
        if ps:
            total += sum(len(p["rotation"]) + len(p["friendly"]) for p in ps)
    if not argv:
        pets = [os.path.join(HERE, "pet", f) for f in sorted(os.listdir(os.path.join(HERE, "pet"))) if f.endswith(".json")]
        total += sum(check_pet_file(f, rep) for f in pets)
        files += pets
    for w in rep.warnings:
        print("warning:", w)
    for e in rep.errors:
        print("ERROR:", e)
    print("%d file(s), %d rule(s), %d error(s), %d warning(s)" % (len(files), total, len(rep.errors), len(rep.warnings)))
    return 1 if rep.errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
