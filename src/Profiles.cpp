// Rotation profiles: loaded from the JSON files in <module>/rotations/ (one file per class) when the server starts.
// The lists themselves, how to edit them and the meaning of every condition are in rotations/README.md. This file is only the loader.
//
// HOW A PROFILE IS CHOSEN (AutoCast.cpp, RefreshProfile): by STATE, not by talent spec:
//   class + stance / form (+ friend or enemy selected for druids) ; distance to the target is a CONDITION inside the lists (InMeleeRange / OutOfMeleeRange).
//   Spells the player has not learned are skipped, so one list serves every spec (Mutilate only exists for Assassination, Stormstrike for Enhancement, ...).
//   The "key" of a profile (the "tree" field of Profile) therefore means a STATE:
//     Warrior 0 Battle Stance, 1 Berserker Stance, 2 Defensive Stance      Druid 0 Moonkin / no form + enemy, 1 Cat + Bear, 2 Tree of Life / no form + friend
//     Priest 0 no form (damage + healing), 2 Shadowform                    Mage / Warlock 0,1,2 = talent tree (their baseline nukes are shared by every tree)
//     every other class: key 0, the only list
//
// FIRST ENTRY THAT PASSES WINS each tick, so rules are listed in priority order.
//
// IF A FILE IS WRONG the server logs an ERROR naming the file and the rule, and that class gets NO rotation until it is fixed (the other classes are
// unaffected). Check edits before starting the server: python3 rotations/validate.py
#include "Config.h"
#include "Engine.h"
#include "Log.h"
#include "Player.h"
#include <boost/bind/placeholders.hpp>   // the core builds with BOOST_BIND_NO_PLACEHOLDERS, which the JSON parser header below needs undone
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <deque>
#include <iterator>
#include <string>

namespace AutoCast
{
    namespace
    {
        namespace pt = boost::property_tree;
        using C = Cond;

        // ---------------------------------------------------------------- names used in the JSON files
        // (keep in step with the enums in Engine.h: the static_asserts below fail the build when one is added there and not here;
        //  rotations/validate.py reads the names straight from Engine.h)
        struct CondName { char const* name; Cond type; };
#define AC_C(x) { #x, C::x }
        constexpr CondName kConds[] =
        {
            AC_C(TargetHpBelowPct), AC_C(TargetHpAtLeastPct), AC_C(SelfHpBelowPct),
            AC_C(PowerAtLeast), AC_C(PowerBelow), AC_C(PowerPctAtLeast), AC_C(PowerPctBelow),
            AC_C(SelfAuraMissing), AC_C(SelfAuraPresent), AC_C(SelfAuraStacksAtLeast), AC_C(SelfAuraStacksBelow),
            AC_C(SelfAuraRemainingBelowMs), AC_C(SelfAuraRemainingAtLeastMs),
            AC_C(TargetAuraMissingMine), AC_C(TargetAuraRemainingBelowMs), AC_C(TargetAuraRemainingAtLeastMineMs), AC_C(TargetAuraRemainingBelowAnyMs),
            AC_C(TargetAuraStacksAtLeastMine), AC_C(TargetAuraStacksBelowMine),
            AC_C(ComboPointsAtLeast), AC_C(ComboPointsBelow),
            AC_C(EnemiesNearTargetBelow), AC_C(EnemiesNearTargetAtLeast),
            AC_C(InCatForm), AC_C(InBearForm), AC_C(NoForm), AC_C(FormHeldAtLeastMs),
            AC_C(EnergyAtMost), AC_C(RageAtMost),
            AC_C(ConfigOn), AC_C(ConfigOff),
            AC_C(AutoShotIdle), AC_C(TargetCasting), AC_C(InMeleeRange), AC_C(OutOfMeleeRange), AC_C(NoMeleeSpellQueued),
            AC_C(ManaPctAtLeast), AC_C(SpellKnown), AC_C(SpellUnknown), AC_C(TargetAttackingOther), AC_C(NotInBattleground), AC_C(DebuffWorthIt), AC_C(TargetWorthIt),
            AC_C(SpecIs), AC_C(SpecIsNot), AC_C(HasRangedWeapon), AC_C(Opening),
        };
#undef AC_C
        static_assert(std::size(kConds) == uint32(Cond::Opening) + 1, "kConds must list every Cond of Engine.h, in the same order");

        struct IdxName { char const* name; int32 idx; };
#define AC_F(x) { #x, CF_##x }
        constexpr IdxName kFlags[] =
        {
            AC_F(DRUID_AUTOSHIFT), AC_F(DRUID_PREFER_BEAR), AC_F(DRUID_BEARWEAVE), AC_F(DRUID_PREDATORY_HEAL), AC_F(HEAL_AOE_PULSE), AC_F(HEAL_SINGLE),
            AC_F(DRUID_SNARESHIFT), AC_F(AUTOLOOT), AC_F(AUTOLOOT_GREY), AC_F(AUTOLOOT_TRADE), AC_F(AUTOLOOT_ALL), AC_F(PET), AC_F(HUNTER_ASPECTS),
        };
#undef AC_F
        static_assert(std::size(kFlags) == CF_COUNT, "kFlags must list every CfgFlag of Engine.h");

#define AC_N(x) { #x, CN_##x }
        constexpr IdxName kNums[] =
        {
            AC_N(BEAR_ENTER_ENERGY), AC_N(BEAR_LEAVE_RAGE), AC_N(FORM_MIN_MS), AC_N(PRED_HEAL_BELOW_PCT), AC_N(AOE_MIN_ENEMIES),
            AC_N(HEAL_EMERGENCY_PCT), AC_N(HEAL_BIG_PCT), AC_N(HEAL_TOPUP_PCT), AC_N(RAGE_DUMP), AC_N(RAGE_DUMP_BEAR), AC_N(RAGE_STARVED),
            AC_N(BARKSKIN_PCT), AC_N(SHAMAN_RAGE_HP_PCT), AC_N(SHAMAN_RAGE_MANA_PCT), AC_N(DK_DEF_PCT), AC_N(SHIFT_MIN_MANA_PCT), AC_N(WEAVE_WAIT_MS),
            AC_N(DEBUFF_SKIP_CASTERS), AC_N(DEBUFF_MIN_HP_PCT), AC_N(DEBUFF_TRIVIAL_LEVELS), AC_N(DEBUFF_ENEMIES), AC_N(PRIEST_SHIELD_PCT),
            AC_N(VIPER_BELOW_PCT), AC_N(VIPER_UNTIL_PCT),
        };
#undef AC_N
        static_assert(std::size(kNums) == CN_COUNT, "kNums must list every CfgNum of Engine.h");

        struct ClassFile { char const* cls; uint8 classId; char const* file; };
        constexpr ClassFile kClasses[] =
        {
            { "WARRIOR", CLASS_WARRIOR, "warrior" }, { "PALADIN", CLASS_PALADIN, "paladin" }, { "HUNTER", CLASS_HUNTER, "hunter" },
            { "ROGUE", CLASS_ROGUE, "rogue" }, { "PRIEST", CLASS_PRIEST, "priest" }, { "DEATH_KNIGHT", CLASS_DEATH_KNIGHT, "death-knight" },
            { "SHAMAN", CLASS_SHAMAN, "shaman" }, { "MAGE", CLASS_MAGE, "mage" }, { "WARLOCK", CLASS_WARLOCK, "warlock" }, { "DRUID", CLASS_DRUID, "druid" },
        };

        // Profile / Action hold plain `char const*` text: keep the loaded strings alive for the life of the server
        char const* Keep(std::string const& s)
        {
            static std::deque<std::string> pool;
            pool.push_back(s);
            return pool.back().c_str();
        }

        // ---------------------------------------------------------------- parsing
        struct Loader
        {
            std::string file;     // for messages
            bool ok = true;

            void Fail(std::string const& where, std::string const& msg)
            {
                ok = false;
                LOG_ERROR("module", "AutoCast rotations: {}: {}: {}", file, where, msg);
            }

            static bool IsArray(pt::ptree const& n)
            {
                for (auto const& kv : n)
                    if (!kv.first.empty())
                        return false;
                return true;
            }

            bool ParseCond(pt::ptree const& n, std::string const& where, Condition& out)
            {
                std::string type;
                bool const plainName = n.empty() && !n.data().empty();   // "TargetCasting"
                type = plainName ? n.data() : n.get<std::string>("if", "");

                CondName const* found = nullptr;
                for (CondName const& c : kConds)
                    if (type == c.name) { found = &c; break; }
                if (!found)
                {
                    Fail(where, "unknown condition '" + type + "' (see rotations/README.md)");
                    return false;
                }
                out = Condition{ found->type, 0, 0, -1 };
                if (plainName)
                    return true;

                out.id = n.get<uint32>("id", 0);
                out.v = n.get<int32>("value", 0);

                if (auto cfg = n.get_optional<std::string>("config"))
                {
                    bool hit = false;
                    for (IdxName const& c : kNums)
                        if (*cfg == c.name) { out.cfg = c.idx; hit = true; break; }
                    if (!hit)
                    {
                        Fail(where, "unknown config number '" + *cfg + "'");
                        return false;
                    }
                }
                if (found->type == C::ConfigOn || found->type == C::ConfigOff)
                {
                    std::string const flag = n.get<std::string>("flag", "");
                    bool hit = false;
                    for (IdxName const& c : kFlags)
                        if (flag == c.name) { out.id = uint32(c.idx); hit = true; break; }
                    if (!hit)
                    {
                        Fail(where, "unknown config switch '" + flag + "'");
                        return false;
                    }
                }
                return true;
            }

            bool ParseWhen(pt::ptree const& parent, std::string const& where, std::vector<Condition>& out)
            {
                auto when = parent.get_child_optional("when");
                if (!when)
                    return true;
                int i = 0;
                for (auto const& kv : *when)
                {
                    Condition c{ C::TargetCasting, 0, 0, -1 };
                    if (!ParseCond(kv.second, where + ".when[" + std::to_string(i) + "]", c))
                        return false;
                    out.push_back(c);
                    ++i;
                }
                return true;
            }

            // rules (and groups of rules sharing conditions) -> actions; `gate` is put in front of every rule's own conditions
            void ParseRows(pt::ptree const& rows, std::string const& where, std::vector<Condition> const& gate, std::vector<Action>& out)
            {
                if (!IsArray(rows))
                {
                    Fail(where, "must be a list [ ... ]");
                    return;
                }
                int i = 0;
                for (auto const& kv : rows)
                {
                    std::string const w = where + "[" + std::to_string(i++) + "]";
                    pt::ptree const& r = kv.second;

                    if (auto sub = r.get_child_optional("rows"))   // a group
                    {
                        std::vector<Condition> g = gate;
                        if (!ParseWhen(r, w, g))
                            continue;
                        ParseRows(*sub, w + ".rows", g, out);
                        continue;
                    }

                    Action a{};
                    a.spellId = r.get<uint32>("spell", 0);
                    if (!a.spellId)
                    {
                        Fail(w, "\"spell\" must be a spell id");
                        continue;
                    }
                    std::string const aim = r.get<std::string>("aim", "target");
                    if (aim == "target")
                        a.aim = Aim::Victim;
                    else if (aim == "self")
                        a.aim = Aim::Self;
                    else
                    {
                        Fail(w, "\"aim\" must be \"target\" or \"self\"");
                        continue;
                    }
                    a.conds = gate;
                    if (!ParseWhen(r, w, a.conds))
                        continue;
                    a.note = Keep(r.get<std::string>("note", ""));
                    a.unshift = r.get<bool>("unshift", false);
                    out.push_back(std::move(a));
                }
            }
        };

        // one class file -> profiles appended to `all`; a file with any error contributes nothing
        void LoadFile(std::string const& path, ClassFile const& cf, std::vector<Profile>& all)
        {
            Loader L;
            L.file = path;

            pt::ptree root;
            try
            {
                pt::read_json(path, root);
            }
            catch (std::exception const& e)
            {
                LOG_ERROR("module", "AutoCast rotations: cannot read {}: {} (check it with: python3 rotations/validate.py)", path, e.what());
                return;
            }

            if (root.get<std::string>("class", "") != cf.cls)
            {
                L.Fail("class", std::string("must be \"") + cf.cls + "\"");
                return;
            }
            auto profiles = root.get_child_optional("profiles");
            if (!profiles || !Loader::IsArray(*profiles) || profiles->empty())
            {
                L.Fail("profiles", "must be a non-empty list");
                return;
            }

            std::vector<Profile> loaded;
            int i = 0;
            for (auto const& kv : *profiles)
            {
                pt::ptree const& p = kv.second;
                std::string const w = "profiles[" + std::to_string(i++) + "]";
                int const key = p.get<int>("key", -1);
                if (key < 0 || key > 2)
                {
                    L.Fail(w, "\"key\" must be 0, 1 or 2");
                    continue;
                }
                std::vector<Action> rotation, friendly;
                std::vector<Condition> const none;
                if (auto rot = p.get_child_optional("rotation"))
                    L.ParseRows(*rot, w + ".rotation", none, rotation);
                else
                    L.Fail(w, "\"rotation\" is missing");
                if (auto fr = p.get_child_optional("friendly"))
                    L.ParseRows(*fr, w + ".friendly", none, friendly);
                if (rotation.empty())
                    L.Fail(w, "\"rotation\" has no rules");
                loaded.emplace_back(cf.classId, uint8(key), Keep(p.get<std::string>("name", cf.cls)), p.get<bool>("meleeAutoAttack", false),
                    std::move(rotation), std::move(friendly));
            }

            if (!L.ok)
            {
                LOG_ERROR("module", "AutoCast rotations: {} has errors, {} gets NO rotation until it is fixed", path, cf.cls);
                return;
            }
            for (Profile& p : loaded)
                all.push_back(std::move(p));
        }

        std::vector<Profile> Load()
        {
            std::vector<Profile> all;
            std::string const dir = RotationsDir();
            for (ClassFile const& cf : kClasses)
                LoadFile(dir + "/" + cf.file + ".json", cf, all);
            LOG_INFO("module", "AutoCast: loaded {} rotation profile(s) from {}", all.size(), dir);
            return all;
        }

        std::vector<Profile> const& All()
        {
            static std::vector<Profile> const profiles = Load();
            return profiles;
        }
    }

    // where the files are: AutoCast.Rotations.Path, else the rotations/ folder next to src/ of the module this binary was compiled from
    std::string RotationsDir()
    {
        std::string dir = sConfigMgr->GetOption<std::string>("AutoCast.Rotations.Path", "");
        if (dir.empty())
        {
            std::string src = __FILE__;                           // .../<module>/src/Profiles.cpp
            for (int up = 0; up < 2; ++up)
            {
                size_t const slash = src.find_last_of("/\\");
                src = slash == std::string::npos ? std::string(".") : src.substr(0, slash);
            }
            dir = src + "/rotations";
        }
        while (!dir.empty() && (dir.back() == '/' || dir.back() == '\\'))
            dir.pop_back();
        return dir;
    }

    Profile const* FindProfile(uint8 classId, uint8 tree)
    {
        for (Profile const& p : All())
            if (p.classId == classId && p.tree == tree)
                return &p;
        return nullptr;
    }

    uint8 DetectTree(Player* player)
    {
        uint8 pts[3] = { 0, 0, 0 };
        player->GetTalentTreePoints(pts);
        if (!pts[0] && !pts[1] && !pts[2])
            return 255;
        uint8 best = 0;
        for (uint8 i = 1; i < 3; ++i)
            if (pts[i] > pts[best])
                best = i;
        return best;
    }
}
