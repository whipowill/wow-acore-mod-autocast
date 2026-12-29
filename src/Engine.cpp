#include "Engine.h"
#include "GameTime.h"
#include "Snares.h"
#include "Chat.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "CellImpl.h"
#include "Config.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Log.h"
#include "StringFormat.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace AutoCast
{
    namespace
    {
        struct FlagDef { char const* key; bool def; };
        FlagDef const FLAGS[CF_COUNT] =
        {
            { "AutoCast.Druid.AutoShift",       false },
            { "AutoCast.Druid.PreferBear",      false },
            { "AutoCast.Druid.Bearweave",       false },
            { "AutoCast.Druid.PredatoryHeal",   false },
            { "AutoCast.Heal.AoePulse",         false },
            { "AutoCast.Heal.SingleTarget",     true  },
            { "AutoCast.Druid.SnareShift",      false },
            { "AutoCast.AutoLoot.DefaultOn",    true  },   // CF_AUTOLOOT
            { "AutoCast.AutoLoot.Grey",         true  },   // CF_AUTOLOOT_GREY
            { "AutoCast.AutoLoot.Trade",        true  },   // CF_AUTOLOOT_TRADE
            { "AutoCast.AutoLoot.All",          false },   // CF_AUTOLOOT_ALL
            { "AutoCast.Pet",                   true  },   // CF_PET
            { "AutoCast.Hunter.Aspects",        true  },   // CF_HUNTER_ASPECTS
        };
        struct NumDef { char const* key; int32 def; };
        // !! THE ORDER HERE MUST MATCH enum CfgNum IN Engine.h, ENTRY FOR ENTRY !!
        NumDef const NUMS[CN_COUNT] =
        {
            { "AutoCast.Druid.Bearweave.EnterEnergy",    30   },   // CN_BEAR_ENTER_ENERGY
            { "AutoCast.Druid.Bearweave.LeaveRage",      15   },   // CN_BEAR_LEAVE_RAGE
            { "AutoCast.Druid.Bearweave.MinFormMs",      1500 },   // CN_FORM_MIN_MS
            { "AutoCast.Druid.PredatoryHeal.BelowPct",   90   },   // CN_PRED_HEAL_BELOW_PCT
            { "AutoCast.Aoe.MinEnemies",                 4    },   // CN_AOE_MIN_ENEMIES
            { "AutoCast.Heal.EmergencyPct",              40   },   // CN_HEAL_EMERGENCY_PCT
            { "AutoCast.Heal.BigPct",                    70   },   // CN_HEAL_BIG_PCT
            { "AutoCast.Heal.TopUpPct",                  90   },   // CN_HEAL_TOPUP_PCT
            { "AutoCast.Rage.DumpAbove",                 80   },   // CN_RAGE_DUMP
            { "AutoCast.Rage.BearDumpAbove",             0    },   // CN_RAGE_DUMP_BEAR
            { "AutoCast.Rage.StarvedBelow",              15   },   // CN_RAGE_STARVED
            { "AutoCast.Defensive.BarkskinBelowPct",     65   },   // CN_BARKSKIN_PCT
            { "AutoCast.Defensive.ShamanisticRageHpBelowPct",  50 },   // CN_SHAMAN_RAGE_HP_PCT
            { "AutoCast.Defensive.ShamanisticRageManaBelowPct", 20 },  // CN_SHAMAN_RAGE_MANA_PCT
            { "AutoCast.Defensive.DeathKnightBelowPct",  50   },   // CN_DK_DEF_PCT
            { "AutoCast.Druid.ShiftMinManaPct",             33   },   // CN_SHIFT_MIN_MANA_PCT
            { "AutoCast.Druid.Bearweave.WaitMs",         3000 },   // CN_WEAVE_WAIT_MS
            { "AutoCast.Debuff.SkipCasters",             1    },   // CN_DEBUFF_SKIP_CASTERS
            { "AutoCast.Debuff.MinTargetHpPct",          25   },   // CN_DEBUFF_MIN_HP_PCT
            { "AutoCast.Debuff.TrivialLevels",           5    },   // CN_DEBUFF_TRIVIAL_LEVELS
            { "AutoCast.Debuff.EnemiesAlways",           2    },   // CN_DEBUFF_ENEMIES
            { "AutoCast.Defensive.PowerWordShieldBelowPct", 65 },  // CN_PRIEST_SHIELD_PCT
            { "AutoCast.Hunter.ViperBelowPct",           20   },   // CN_VIPER_BELOW_PCT
            { "AutoCast.Hunter.ViperUntilPct",           60   },   // CN_VIPER_UNTIL_PCT
        };

        // cached like AC_OPT (one entry per switch / number, re-read after `.reload config`)
        CachedOpt<bool>& FlagOpt(int32 f)
        {
            static std::array<std::unique_ptr<CachedOpt<bool>>, CF_COUNT> const a = []
            {
                std::array<std::unique_ptr<CachedOpt<bool>>, CF_COUNT> r;
                for (int32 i = 0; i < CF_COUNT; ++i)
                    r[i] = std::make_unique<CachedOpt<bool>>(FLAGS[i].key, FLAGS[i].def);
                return r;
            }();
            return *a[f];
        }
        CachedOpt<int32>& NumOpt(int32 n)
        {
            static std::array<std::unique_ptr<CachedOpt<int32>>, CN_COUNT> const a = []
            {
                std::array<std::unique_ptr<CachedOpt<int32>>, CN_COUNT> r;
                for (int32 i = 0; i < CN_COUNT; ++i)
                    r[i] = std::make_unique<CachedOpt<int32>>(NUMS[i].key, NUMS[i].def);
                return r;
            }();
            return *a[n];
        }
        bool Flag(int32 f)  { return f >= 0 && f < CF_COUNT && FlagOpt(f).Get(); }
        bool FlagFor(State const& st, int32 f) { return (f >= 0 && f < CF_COUNT && st.flagOv[f] >= 0) ? st.flagOv[f] != 0 : Flag(f); }
        int32 Val(Condition const& c)
        {
            if (c.cfg >= 0 && c.cfg < CN_COUNT)
                return NumOpt(c.cfg).Get();
            return c.v;
        }

        // The action lists name BASE spell ids; resolve to the highest rank this player has learned. Cached per player (the cache is dropped
        // twice a second together with the talent re-read, so learning / unlearning a spell is picked up within half a second).
        uint32 ResolveRank(Player* p, State const& st, uint32 spellId)
        {
            auto const it = st.rankCache.find(spellId);
            if (it != st.rankCache.end())
                return it->second;
            uint32 best = 0;
            uint32 cur = sSpellMgr->GetFirstSpellInChain(spellId);
            if (!cur)
                cur = spellId;
            for (int guard = 0; cur && guard < 32; ++guard)
            {
                if (p->HasSpell(cur))
                    best = cur;
                cur = sSpellMgr->GetNextSpellInChain(cur);
            }
            st.rankCache.emplace(spellId, best);
            return best;
        }

        Aura* FindAura(Unit* u, uint32 id, ObjectGuid caster)
        {
            if (AuraApplication* app = u->GetAuraApplicationOfRankedSpell(id, caster))
                return app->GetBase();
            return nullptr;
        }

        // ---- NO-REPEAT helpers. A "keep it up" row is one with a TargetAuraMissingMine / TargetAuraRemainingBelowMs / TargetAuraRemainingBelowAnyMs condition: it fires
        // whenever the aura it names is not on the target. If the target can never carry it (immune, a boss rule, a mob that always resists) the row would fire for ever.
        bool IsRefreshCond(Condition const& c)
        {
            return c.id && (c.type == Cond::TargetAuraMissingMine || c.type == Cond::TargetAuraRemainingBelowMs || c.type == Cond::TargetAuraRemainingBelowAnyMs);
        }

        bool IsRefreshRow(Action const& a)
        {
            for (Condition const& c : a.conds)
                if (IsRefreshCond(c))
                    return true;
            return false;
        }

        // is any aura this row keeps up on the target right now (the same lookup the conditions use, ranks included)
        bool RowAuraPresent(Player* p, Unit* target, Action const& a)
        {
            for (Condition const& c : a.conds)
                if (IsRefreshCond(c) && FindAura(target, c.id, c.type == Cond::TargetAuraRemainingBelowAnyMs ? ObjectGuid::Empty : p->GetGUID()))
                    return true;
            return false;
        }

        // IMMUNE: would this spell do nothing useful to the target? The core's own test (school, poison / magic / ... type, mechanic, effects), plus: a row that keeps an aura up
        // is useless when all its auras are refused, and a pure damage spell when the target takes no damage of that kind. Changes with the target's own buffs, so it is asked
        // every time and never remembered.
        bool TargetIsImmune(Player const* p, Unit const* target, SpellInfo const* info, bool refreshRow)
        {
            if (target->IsImmunedToSpell(info))
                return true;

            bool hasAura = false, auraLands = false, hasDamage = false, onlyDamage = true;
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            {
                SpellEffectInfo const& e = info->Effects[i];
                if (!e.IsEffect())
                    continue;
                if (e.ApplyAuraName)
                {
                    hasAura = true;
                    if (!target->IsImmunedToSpellEffect(info, i))
                        auraLands = true;
                }
                switch (e.Effect)
                {
                    case SPELL_EFFECT_SCHOOL_DAMAGE:
                    case SPELL_EFFECT_HEALTH_LEECH:
                    case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
                    case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
                    case SPELL_EFFECT_WEAPON_DAMAGE:
                    case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                        hasDamage = true;
                        break;
                    case SPELL_EFFECT_ADD_COMBO_POINTS:
                    case SPELL_EFFECT_DUMMY:
                        break;                           // goes with a strike, worth nothing on its own
                    default:
                        if (e.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE || e.ApplyAuraName == SPELL_AURA_PERIODIC_LEECH)
                            hasDamage = true;
                        else
                            onlyDamage = false;
                        break;
                }
            }
            if (refreshRow && hasAura && !auraLands)
                return true;
            return hasDamage && onlyDamage && target->IsImmunedToDamage(p, info);
        }

        // How many enemies an AoE button would hit right now: alive, hostile, fighting, within AutoCast.Aoe.Range of the player and in a 120 degree
        // cone in front. Returns 0 (= "do not AoE") if ANY enemy near the player has a crowd control that breaks on damage, so a Swipe never frees a
        // polymorphed / trapped / sapped mob.
        uint32 AoeEnemyCount(Player* p, State const& st)
        {
            if (st.aoeAgeMs < 200)
                return st.aoeCount;          // the grid search is the most expensive thing here: at most 5 times a second
            float const range = std::max(1.0f, AC_OPT(float, "AutoCast.Aoe.Range", 8.0f));
            std::list<Unit*> found;
            Acore::AnyUnfriendlyUnitInObjectRangeCheck check(p, p, range);
            Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(p, found, check);
            Cell::VisitObjects(p, searcher, range);

            uint32 n = 0;
            for (Unit* u : found)
            {
                if (!u->IsAlive() || !p->IsValidAttackTarget(u))
                    continue;
                if (u->HasBreakableByDamageCrowdControlAura())
                    return 0;
                if (u->IsInCombat() && p->HasInArc(2.0f * float(M_PI) / 3.0f, u))
                    ++n;
            }
            st.aoeCount = n;
            st.aoeAgeMs = 0;
            return n;
        }

        uint32 DisplayedPower(Player* p, Powers pw)
        {
            uint32 raw = p->GetPower(pw);
            return (pw == POWER_RAGE || pw == POWER_RUNIC_POWER) ? raw / 10 : raw;
        }

        // Is this row wasted because of an immunity? Everything harmful the lists cast: at the target, or around the player (Consecration). An area spell still goes off when other
        // enemies are around. Auto Shot / Shoot are left alone: they cost no global cooldown, and a wand's school is not the spell's.
        bool WastedOnImmune(Player* p, Unit* sel, State const& st, Action const& a, SpellInfo const* info)
        {
            if (info->IsPositive() || info->IsAutoRepeatRangedSpell() || !TargetIsImmune(p, sel, info, IsRefreshRow(a)))
                return false;
            return !info->IsAffectingArea() || AoeEnemyCount(p, st) < 2;
        }

        // Is the target worth a debuff at all: not about to die, not trivial. For those that help against any target (Hunter's Mark).
        bool TargetWorthIt(Player* p, Unit* victim)
        {
            if (!victim)
                return false;
            int32 const minHp = NumOpt(CN_DEBUFF_MIN_HP_PCT).Get();
            if (minHp > 0 && victim->GetHealthPct() < float(minHp))
                return false;
            int32 const trivial = NumOpt(CN_DEBUFF_TRIVIAL_LEVELS).Get();
            if (trivial > 0 && int32(p->GetLevel()) - int32(victim->GetLevel()) >= trivial)
                return false;
            return true;
        }

        // Demoralizing Roar / Shout cut MELEE attack power and Thunder Clap slows MELEE attacks: worth their rage unless the target is a caster, is about to die, or
        // is trivial. When several enemies are around the debuff hits them all, so it is always worth it then. Settings: AutoCast.Debuff.* (AutoCast.conf.dist).
        bool DebuffWorthIt(Player* p, Unit* victim, State const& st)
        {
            if (!victim)
                return false;
            int32 const crowd = NumOpt(CN_DEBUFF_ENEMIES).Get();
            if (crowd > 0 && AoeEnemyCount(p, st) >= uint32(crowd))
                return true;
            if (NumOpt(CN_DEBUFF_SKIP_CASTERS).Get() > 0)
            {
                uint32 cls = 0;
                if (Player* tp = victim->ToPlayer())
                    cls = tp->getClass();
                else if (Creature* cr = victim->ToCreature())
                    cls = cr->GetCreatureTemplate()->unit_class;   // the creature's "class" (mage / priest / warlock = a caster)
                if (cls == CLASS_MAGE || cls == CLASS_PRIEST || cls == CLASS_WARLOCK)
                    return false;
            }
            return TargetWorthIt(p, victim);
        }

        bool Holds(Player* p, Unit* victim, State const& st, Condition const& c)
        {
            int32 const v = Val(c);
            switch (c.type)
            {
                case Cond::TargetHpBelowPct:     return victim && victim->GetHealthPct() < float(v);
                case Cond::TargetHpAtLeastPct:   return victim && victim->GetHealthPct() >= float(v);
                case Cond::SelfHpBelowPct:       return p->GetHealthPct() < float(v);
                case Cond::PowerAtLeast:         return DisplayedPower(p, p->getPowerType()) >= uint32(v);
                case Cond::PowerBelow:           return DisplayedPower(p, p->getPowerType()) < uint32(v);
                case Cond::PowerPctAtLeast:
                {
                    uint32 mx = p->GetMaxPower(p->getPowerType());
                    return mx && (100.f * p->GetPower(p->getPowerType()) / mx) >= float(v);
                }
                case Cond::PowerPctBelow:
                {
                    uint32 mx = p->GetMaxPower(p->getPowerType());
                    return mx && (100.f * p->GetPower(p->getPowerType()) / mx) < float(v);
                }
                case Cond::SelfAuraMissing:      return !FindAura(p, c.id, ObjectGuid::Empty);
                case Cond::SelfAuraPresent:      return FindAura(p, c.id, ObjectGuid::Empty) != nullptr;
                case Cond::SelfAuraStacksAtLeast:
                {
                    Aura* a = FindAura(p, c.id, ObjectGuid::Empty);
                    return a && a->GetStackAmount() >= v;
                }
                case Cond::SelfAuraStacksBelow:
                {
                    Aura* a = FindAura(p, c.id, ObjectGuid::Empty);
                    return !a || a->GetStackAmount() < v;
                }
                case Cond::SelfAuraRemainingBelowMs:
                {
                    Aura* a = FindAura(p, c.id, ObjectGuid::Empty);
                    if (!a)
                        return true;
                    int32 d = a->GetDuration();             // -1 = permanent
                    return d >= 0 && d < v;
                }
                case Cond::SelfAuraRemainingAtLeastMs:
                {
                    Aura* a = FindAura(p, c.id, ObjectGuid::Empty);
                    return a && (a->GetDuration() < 0 || a->GetDuration() >= v);
                }
                case Cond::TargetAuraMissingMine:
                {
                    // "keep it up": true when my DoT / HoT / debuff is not on the target OR is about to run out. The refresh window is
                    // AutoCast.RefreshMs (default 1500) plus the spell's own cast time, so cast-time DoTs are renewed before they drop and
                    // instant ones just before their last tick. Permanent auras (no duration) never count as expiring.
                    if (!victim)
                        return false;
                    Aura* a = FindAura(victim, c.id, p->GetGUID());
                    if (!a)
                        return true;
                    int32 const left = a->GetDuration();
                    if (left < 0)
                        return false;
                    SpellInfo const* si = sSpellMgr->GetSpellInfo(c.id);
                    int32 const window = int32(AC_OPT(uint32, "AutoCast.RefreshMs", 1500)) + (si ? int32(si->CalcCastTime(p)) : 0);
                    return left < window;
                }
                case Cond::TargetAuraRemainingBelowMs:
                {
                    if (!victim)
                        return false;
                    Aura* a = FindAura(victim, c.id, p->GetGUID());
                    if (!a)
                        return true;
                    int32 d = a->GetDuration();
                    return d >= 0 && d < v;
                }
                case Cond::TargetAuraRemainingAtLeastMineMs:
                {
                    Aura* a = victim ? FindAura(victim, c.id, p->GetGUID()) : nullptr;
                    return a && (a->GetDuration() < 0 || a->GetDuration() >= v);
                }
                case Cond::TargetAuraRemainingBelowAnyMs:
                {
                    if (!victim)
                        return false;
                    Aura* a = FindAura(victim, c.id, ObjectGuid::Empty);
                    if (!a)
                        return true;
                    int32 d = a->GetDuration();
                    return d >= 0 && d < v;
                }
                case Cond::TargetAuraStacksAtLeastMine:
                {
                    Aura* a = victim ? FindAura(victim, c.id, p->GetGUID()) : nullptr;
                    return a && a->GetStackAmount() >= v;
                }
                case Cond::TargetAuraStacksBelowMine:
                {
                    Aura* a = victim ? FindAura(victim, c.id, p->GetGUID()) : nullptr;
                    return victim && (!a || a->GetStackAmount() < v);
                }
                case Cond::ComboPointsAtLeast:   return victim && p->GetComboPoints(victim) >= v;
                case Cond::ComboPointsBelow:     return !victim || p->GetComboPoints(victim) < v;
                case Cond::EnemiesNearTargetAtLeast:
                    return AoeEnemyCount(p, st) >= uint32(std::max(1, v));
                case Cond::EnemiesNearTargetBelow:
                    return AoeEnemyCount(p, st) < uint32(std::max(1, v));
                case Cond::InCatForm:            return p->GetShapeshiftForm() == FORM_CAT;
                case Cond::InBearForm:           return p->GetShapeshiftForm() == FORM_BEAR || p->GetShapeshiftForm() == FORM_DIREBEAR;
                case Cond::NoForm:               return p->GetShapeshiftForm() == FORM_NONE;
                case Cond::FormHeldAtLeastMs:    return st.formHeldMs >= uint32(std::max(0, v));
                case Cond::EnergyAtMost:         return DisplayedPower(p, POWER_ENERGY) <= uint32(std::max(0, v));
                case Cond::RageAtMost:           return DisplayedPower(p, POWER_RAGE) <= uint32(std::max(0, v));
                case Cond::ManaPctAtLeast:
                {
                    uint32 mx = p->GetMaxPower(POWER_MANA);
                    return mx && (100.f * p->GetPower(POWER_MANA) / mx) >= float(v);
                }
                case Cond::ConfigOn:             return FlagFor(st, int32(c.id));
                case Cond::ConfigOff:            return !FlagFor(st, int32(c.id));
                case Cond::TargetCasting:        return victim && victim->IsNonMeleeSpellCast(false);
                case Cond::InMeleeRange:         return victim && p->IsWithinMeleeRange(victim);
                case Cond::OutOfMeleeRange:      return victim && !p->IsWithinMeleeRange(victim);
                case Cond::NoMeleeSpellQueued:   return p->GetCurrentSpell(CURRENT_MELEE_SPELL) == nullptr;
                case Cond::TargetAttackingOther:
                {
                    Unit* tv = victim ? victim->GetVictim() : nullptr;
                    return tv && tv != p;
                }
                case Cond::NotInBattleground:    return !p->GetMap() || !p->GetMap()->IsBattlegroundOrArena();
                case Cond::DebuffWorthIt:        return DebuffWorthIt(p, victim, st);
                case Cond::TargetWorthIt:        return TargetWorthIt(p, victim);
                case Cond::SpecIs:               return st.tree == uint8(v);
                case Cond::SpecIsNot:            return st.tree != uint8(v);
                case Cond::HasRangedWeapon:      return p->GetWeaponForAttack(RANGED_ATTACK, true) != nullptr;
                case Cond::Opening:
                    // one free cast before the enemy reacts; not again while the first one is still flying at it (8 s)
                    return AC_OPT(bool, "AutoCast.Opener.Enable", true) && victim && !p->IsInCombat() && !victim->IsInCombat() &&
                        !(st.openedTarget == victim->GetGUID() && uint32(GameTime::GetGameTimeMS().count()) - st.openedAtMs < 8000);
                case Cond::SpellKnown:           return ResolveRank(p, st, c.id) != 0;
                case Cond::SpellUnknown:         return ResolveRank(p, st, c.id) == 0;
                case Cond::AutoShotIdle:         return p->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) == nullptr;
            }
            return false;
        }

        bool OnCooldown(Player* p, SpellInfo const* info)
        {
            return p->HasSpellCooldown(info->Id) || p->GetGlobalCooldownMgr().HasGlobalCooldown(info);
        }

        // Would the core accept this cast right now? Done silently, because a real failed cast sends the player
        // the red error text + sound (a rotation would spam it every tick).
        // ---- BLOCKLIST (AutoCast.Blocklist in the config): spell ids and / or names that AutoCast never casts, whatever the profiles say.
        // "Slam, 47475, Heroic Strike" ; a name matches that spell in every rank, an id matches its whole rank chain. Re-read after `.reload config`.
        struct BlockSet { std::unordered_set<uint32> ids; std::unordered_set<std::string> names; };
        std::string Lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            return s;
        }
        std::string Trim(std::string const& s)
        {
            size_t a = s.find_first_not_of(" \t\"'"), b = s.find_last_not_of(" \t\"'");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        }
        bool IsBlocked(SpellInfo const* info)
        {
            static std::mutex mtx;
            static BlockSet set;
            static std::unordered_map<uint32, bool> verdict;     // spell id -> blocked?, so the string work below happens once per spell, not on every tick
            static uint32 seenGen = 0;
            std::lock_guard<std::mutex> lock(mtx);
            uint32 const g = g_cfgGeneration.load(std::memory_order_relaxed);
            if (seenGen != g)
            {
                seenGen = g;
                set.ids.clear();
                set.names.clear();
                verdict.clear();
                std::string const raw = sConfigMgr->GetOption<std::string>("AutoCast.Blocklist", "");
                size_t pos = 0;
                while (pos <= raw.size())
                {
                    size_t const comma = raw.find(',', pos);
                    std::string const tok = Trim(raw.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos));
                    if (!tok.empty())
                    {
                        if (std::all_of(tok.begin(), tok.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
                        {
                            uint32 const id = uint32(std::stoul(tok));
                            set.ids.insert(id);
                            if (uint32 const first = sSpellMgr->GetFirstSpellInChain(id))
                                set.ids.insert(first);
                        }
                        else
                            set.names.insert(Lower(tok));
                    }
                    if (comma == std::string::npos)
                        break;
                    pos = comma + 1;
                }
            }
            if (set.ids.empty() && set.names.empty())
                return false;
            auto const cached = verdict.find(info->Id);
            if (cached != verdict.end())
                return cached->second;
            bool const blocked = set.ids.count(info->Id) || set.ids.count(sSpellMgr->GetFirstSpellInChain(info->Id)) ||
                                 (info->SpellName[0] && set.names.count(Lower(info->SpellName[0])) > 0);
            verdict.emplace(info->Id, blocked);
            return blocked;
        }

        // Spells that MOVE the player (Charge, Intercept, Feral Charge - Bear / Cat, Heroic Leap, ...) are never cast by AutoCast: the module never moves you.
        bool IsPlayerOnlyMovement(SpellInfo const* info)
        {
            return info->HasEffect(SPELL_EFFECT_CHARGE) || info->HasEffect(SPELL_EFFECT_CHARGE_DEST) || info->HasEffect(SPELL_EFFECT_LEAP) ||
                   info->HasEffect(SPELL_EFFECT_LEAP_BACK) || info->HasEffect(SPELL_EFFECT_JUMP) || info->HasEffect(SPELL_EFFECT_JUMP_DEST);
        }

        // returns SPELL_CAST_OK (255) or the reason the core would refuse
        SpellCastResult CastCheck(Player* p, SpellInfo const* info, Unit* target)
        {
            if (OnCooldown(p, info))
                return SPELL_FAILED_NOT_READY;
            // never stop to cast: skip cast-time spells while the player is moving
            if (p->isMoving() && info->CalcCastTime(p) > 0)
                return SPELL_FAILED_MOVING;

            // The core only calculates a spell's power cost when a real cast is prepared, so the CheckCast below would see a cost of 0 and always
            // say "enough energy / rage / mana". Check the cost here ourselves (runes are checked by CheckCast itself).
            if (info->PowerType != POWER_RUNE && info->PowerType != POWER_HEALTH && info->PowerType < MAX_POWERS)
            {
                int32 const cost = info->CalcPowerCost(p, info->GetSchoolMask());
                if (cost > 0 && int32(p->GetPower(Powers(info->PowerType))) < cost)
                    return SPELL_FAILED_NO_POWER;
            }

            Spell* probe = new Spell(p, info, TRIGGERED_NONE);
            probe->m_targets.SetUnitTarget(target);
            SpellCastResult res = probe->CheckCast(true);
            delete probe;
            return res;
        }

        bool CanCastNow(Player* p, SpellInfo const* info, Unit* target) { return CastCheck(p, info, target) == SPELL_CAST_OK; }
    }

    bool ProbeCast(Player* p, SpellInfo const* info, Unit* target) { return CanCastNow(p, info, target); }
    uint32 ProbeCastResult(Player* p, SpellInfo const* info, Unit* target) { return uint32(CastCheck(p, info, target)); }

    // "In combat" for the purpose of starting the rotation: you are fighting something, OR you have started attacking the selected target yourself
    // (auto-attack on it, as your /startattack macro does), OR it is already fighting you. Merely selecting a hostile never starts it.
    static bool Engaged(Player* p, Unit* sel)
    {
        if (p->IsInCombat() || p->GetVictim() == sel || sel->IsInCombatWith(p))
            return true;
        // a hostile target that is in combat with ANYONE (whoever it is: no check of who) also counts, for every profile (AutoCast.Retarget.StartAttack): the
        // rotation starts at once instead of waiting until you have been pulled into the fight yourself. Melee profiles also get their swing started (Retarget.cpp).
        if (AC_OPT(bool, "AutoCast.Retarget.StartAttack", true) && sel->IsInCombat() && p->IsValidAttackTarget(sel))
            return true;
        // HEALERS: the friend you selected is in combat, even though you are not yet (you normally only enter combat by healing): the heals and AoE pulses start at
        // once. Only the SELECTED friend counts, not the rest of the group. AutoCast.EngageWhenFriendInCombat = 0 turns this off.
        if (AC_OPT(bool, "AutoCast.EngageWhenFriendInCombat", true) && sel->IsInCombat() && p->IsFriendlyTo(sel))
            return true;
        return false;
    }

    // The healer AoE pulse rows (the ones gated by CF_HEAL_AOE_PULSE) of the player's healing spec, wherever the current profile is: a resto druid with an enemy
    // selected is on the Balance list, a holy priest in Shadowform on the Shadow list, but the pulse must work all the time. nullptr = not a pulse spec.
    static Profile const* PulseProfile(Player* p, State const& st)
    {
        switch (p->getClass())
        {
            case CLASS_DRUID:  return st.tree == 2 ? FindProfile(CLASS_DRUID, 2) : nullptr;                   // Restoration: the Tree of Life list
            case CLASS_PRIEST: return (st.tree == 0 || st.tree == 1) ? FindProfile(CLASS_PRIEST, 0) : nullptr; // Discipline / Holy: the no-form list
            case CLASS_SHAMAN: return st.tree == 2 ? FindProfile(CLASS_SHAMAN, 0) : nullptr;                  // Restoration
            default:           return nullptr;
        }
    }
    static bool IsPulseRow(Action const& a)
    {
        for (Condition const& c : a.conds)
            if (c.type == Cond::ConfigOn && c.id == uint32(CF_HEAL_AOE_PULSE))
                return true;
        return false;
    }

    // Heals for a friendly target ONLY in a healing spec (design rule): Holy / Discipline priest, Holy paladin, Restoration shaman and druid.
    // Any other spec (or no talents yet) gets an empty friendly list, so it does nothing for a friend. Classes without heal lists are unaffected.
    std::vector<Action> const& FriendlyList(Player* p, State const& st)
    {
        static std::vector<Action> const none;
        bool ok = true;
        switch (p->getClass())
        {
            case CLASS_DRUID:   ok = st.tree == 2;                  break;
            case CLASS_PALADIN: ok = st.tree == 0;                  break;
            case CLASS_PRIEST:  ok = st.tree == 0 || st.tree == 1;  break;
            case CLASS_SHAMAN:  ok = st.tree == 2;                  break;
            default: break;
        }
        return ok ? st.profile->friendlyActions : none;
    }

    bool IsSpellBlocked(SpellInfo const* info) { return IsBlocked(info); }
    bool FlagIsOn(State const& st, CfgFlag f) { return FlagFor(st, int32(f)); }

    // the core's own minimum range rule for bows, guns and crossbows (Spell::CheckRange), our "shoot at any range" option included
    static bool TooCloseToShoot(Player* p, Unit* target, SpellInfo const* shot)
    {
        if (!shot->RangeEntry || shot->RangeEntry->Flags != SPELL_RANGE_RANGED || AC_OPT(bool, "Hunter.ShootAtAnyRange", false))
            return false;
        return p->IsWithinRange(target, p->GetSpellMinRangeForTarget(target, shot) + p->GetMeleeRange(target));
    }

    void Tick(Player* p, State& st, uint32 elapsedMs)
    {
        st.aoeAgeMs = std::min<uint32>(st.aoeAgeMs + elapsedMs, 1000000);
        st.pauseMs = st.pauseMs > elapsedMs ? st.pauseMs - elapsedMs : 0;
        st.snareShiftCdMs = st.snareShiftCdMs > elapsedMs ? st.snareShiftCdMs - elapsedMs : 0;
        st.weaveCdMs = st.weaveCdMs > elapsedMs ? st.weaveCdMs - elapsedMs : 0;
        if (st.ownSpell && !p->IsNonMeleeSpellCast(false, false, true))
            st.ownSpell = nullptr;                   // our long cast is over: forget it
        // track how long the current druid form has been held
        uint8 const form = uint8(p->GetShapeshiftForm());
        if (form != st.lastForm)
        {
            // a druid that LEAVES its form (to heal itself, to talk, to use an item ...) is left alone for AutoCast.Druid.NoFormPauseMs: no Wrath, no AutoShift
            // straight back into form, so a deliberate form break is not fought over
            if (form == FORM_NONE && st.lastForm != FORM_NONE && p->getClass() == CLASS_DRUID)
            {
                uint32 const ms = AC_OPT(uint32, "AutoCast.Druid.NoFormPauseMs", 1000);
                if (ms > st.pauseMs)
                    st.pauseMs = ms;
                if (AC_OPT(bool, "AutoCast.Debug", false))
                    LOG_INFO("module", "AutoCast: {} left its form: AutoCast pauses for {} ms", p->GetName(), ms);
            }
            st.lastForm = form;
            st.formHeldMs = 0;
        }
        else                      st.formHeldMs += elapsedMs;

        if (!p->IsAlive() || p->IsMounted() || p->IsInFlight())
            return;
        // TRAVEL ASPECTS (hunter): Cheetah and Pack daze you (and with Pack your group) on every hit, so your own one is cancelled in combat. Before every pause below: always.
        if (p->getClass() == CLASS_HUNTER && p->IsInCombat() && AC_OPT(bool, "AutoCast.Hunter.CancelTravelAspects", true))
            for (uint32 aspect : { 5118u /*Cheetah*/, 13159u /*Pack*/ })
                p->RemoveAurasDueToSpell(aspect, p->GetGUID());
        // Stealth (Stealth, Prowl, Shadowmeld): do nothing at all, not even auto-attack, so nothing breaks the stealth or opens the fight for the player
        if (p->HasStealthAura() && AC_OPT(bool, "AutoCast.PauseInStealth", true))
        {
            // also clear every auto attack that is already running (melee swing, Auto Shot / Shoot), so none of them breaks the stealth
            if (p->HasUnitState(UNIT_STATE_MELEE_ATTACKING) || p->GetVictim())
                p->AttackStop();
            if (p->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
                p->InterruptSpell(CURRENT_AUTOREPEAT_SPELL, false);
            st.ourSwing = false;
            return;
        }
        // TOO CLOSE (hunter): the core keeps Auto Shot running when the enemy steps inside its minimum range, only without firing, and the client then holds the bow drawn
        // for the rest of the fight. End it; the Auto Shot row starts it again once there is room. Before every pause below, so mashing Raptor Strike does not delay it.
        if (Spell* shot = p->getClass() == CLASS_HUNTER ? p->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) : nullptr)
            if (Unit* at = shot->m_targets.GetUnitTarget(); at && TooCloseToShoot(p, at, shot->GetSpellInfo()))
                p->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
        // mid-cast or channeling: do not interrupt (a repeating Auto Shot does not count)
        if (p->IsNonMeleeSpellCast(false, false, true))
            return;
        // The PLAYER trumps AutoCast: after anything the player cast by hand, stay out of the way for AutoCast.PlayerInputPauseMs
        if (st.pauseMs > 0)
            return;

        // SNARE SHIFT (druid): rooted / slowed (the NoShift list, src/Snares.h) and not crowd controlled: leave the form you are in and enter the SAME form again
        // (Cat, Bear, Travel, Aquatic, Flight ...: whatever you are in), which removes roots and slows. Stops below AutoCast.Druid.ShiftMinManaPct of your
        // mana, never while a stun / fear / polymorph from the list is on you, and not more often than every 2.5 s.
        if (p->getClass() == CLASS_DRUID && p->GetShapeshiftForm() != FORM_NONE && p->IsInCombat() && st.snareShiftCdMs == 0
            && FlagFor(st, CF_DRUID_SNARESHIFT) && HasAnyAura(p, SNARE_AURAS) && !HasAnyAura(p, CC_AURAS))
        {
            uint32 const mx = p->GetMaxPower(POWER_MANA);
            bool const manaOk = mx && (100.f * p->GetPower(POWER_MANA) / mx) >= float(NumOpt(CN_SHIFT_MIN_MANA_PCT).Get());
            auto const& forms = p->GetAuraEffectsByType(SPELL_AURA_MOD_SHAPESHIFT);
            uint32 const formSpell = forms.empty() ? 0 : forms.front()->GetId();
            SpellInfo const* fi = formSpell ? sSpellMgr->GetSpellInfo(formSpell) : nullptr;
            if (manaOk && fi && !p->GetGlobalCooldownMgr().HasGlobalCooldown(fi) && !p->HasSpellCooldown(formSpell)
                && st.formHeldMs >= uint32(std::max(0, NumOpt(CN_FORM_MIN_MS).Get())) && int32(p->GetPower(POWER_MANA)) >= fi->CalcPowerCost(p, fi->GetSchoolMask()))
            {
                st.snareShiftCdMs = 2500;
                p->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
                p->CastSpell(p, formSpell, false);
                st.autoFormSpell = formSpell;                // see AutoCast.Druid.DuplicateFormMs (AutoCast.cpp): the player's own press of this form is dropped for a moment
                st.autoFormAtMs = uint32(GameTime::GetGameTimeMS().count());
                if (st.chatDebug)
                    ChatHandler(p->GetSession()).PSendSysMessage("AutoCast: snare shift ({})", fi->SpellName[0]);
                return;
            }
        }

        Profile const* prof = st.profile;
        if (!prof)
            return;

        // HEALER AoE PULSE (AutoCast.Heal.AoePulse): works at ALL times just by virtue of being in combat, whatever is selected or not. With a living friend selected
        // it pulses from him, otherwise (nothing, or an enemy, selected) from yourself. Only the pulse rows of the spec's list, one cast per tick, then the normal
        // rotation below gets the next tick.
        if (p->IsInCombat() && FlagFor(st, CF_HEAL_AOE_PULSE))
        {
            if (Profile const* hp = PulseProfile(p, st))
            {
                Unit* picked = p->GetSelectedUnit();
                Unit* from = (picked && picked->IsAlive() && !p->IsValidAttackTarget(picked) && p->IsFriendlyTo(picked)) ? picked : static_cast<Unit*>(p);
                for (Action const& a : hp->friendlyActions)
                {
                    if (!IsPulseRow(a))
                        continue;
                    bool ok = true;
                    for (Condition const& c : a.conds)
                        if (!Holds(p, from, st, c)) { ok = false; break; }
                    if (!ok)
                        continue;
                    uint32 const spellId = ResolveRank(p, st, a.spellId);
                    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
                    if (!info || IsBlocked(info) || !CanCastNow(p, info, from))
                        continue;
                    st.casting = true;                       // lets the player-input hook tell this cast from one the player made
                    SpellCastResult const r = p->CastSpell(from, spellId, TRIGGERED_NONE);
                    st.casting = false;
                    if (AC_OPT(bool, "AutoCast.Debug", false))
                        LOG_INFO("module", "AutoCast: {} pulse {} ({}) from {} -> result {}", p->GetName(), spellId, a.note, from == p ? "self" : from->GetName(), uint32(r));
                    if (r == SPELL_CAST_OK)
                    {
                        Spell* cur = p->GetCurrentSpell(CURRENT_GENERIC_SPELL);
                        st.ownSpell = (cur && cur->GetSpellInfo()->Id == spellId) ? cur : nullptr;
                        return;
                    }
                }
            }
        }

        // The PLAYER picks the target; we read it. A dead or missing target ends the fight (the Warden retarget, Retarget.cpp, may give you a new one).
        // DISENGAGE: when you deselect your target, or walk far away from it, or the fight is over, AutoCast ends the swing / Auto Shot it started and stops.
        auto disengage = [&]()
        {
            if (st.ourSwing)
            {
                st.ourSwing = false;
                if (p->GetVictim())
                    p->AttackStop();
                if (p->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
                    p->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
            }
        };

        Unit* sel = p->GetSelectedUnit();
        if (!sel)                                        // you deselected: you have disengaged
        {
            disengage();
            return;
        }
        if (!sel->IsAlive())
        {
            if (!p->IsFriendlyTo(sel))
                disengage();                             // your target died: the fight is over until you (or the Warden retarget) pick another
            return;
        }

        // far away from the target: you have walked off, stop swinging at it (no more "Target too far away")
        if (p->GetDistance(sel) > AC_OPT(float, "AutoCast.DisengageRange", 40.0f))
        {
            disengage();
            return;
        }

        // never opens a fight: wait until the player is fighting, has started attacking this target, or the target is fighting the player
        if (AC_OPT(bool, "AutoCast.OnlyInCombat", true) && !Engaged(p, sel))
            return;
        bool const hostile  = p->IsValidAttackTarget(sel);
        bool const friendly = !hostile && p->IsFriendlyTo(sel);
        if (!hostile && !friendly)
            return;

        std::vector<Action> const& list = hostile ? prof->actions : FriendlyList(p, st);
        if (list.empty())
            return;

        // melee auto-attack: while engaged, make sure the swing is on and aimed at the selected hostile (no movement, no facing)
        // (a druid in no form is casting Wrath and friends, not meleeing: no auto-attack then)
        // Paladins and shamans (one list for melee and caster specs) and hunters swing only when the target is actually within melee reach.
        bool const reachOnly = p->getClass() == CLASS_HUNTER || p->getClass() == CLASS_PALADIN || p->getClass() == CLASS_SHAMAN;
        bool const swings = (prof->meleeAutoAttack || p->getClass() == CLASS_HUNTER) && (!reachOnly || p->IsWithinMeleeRange(sel));
        if (hostile && swings && AC_OPT(bool, "AutoCast.AutoAttack", true) &&
            !(p->getClass() == CLASS_DRUID && p->GetShapeshiftForm() == FORM_NONE) &&
            (!p->HasUnitState(UNIT_STATE_MELEE_ATTACKING) || p->GetVictim() != sel))
        {
            p->Attack(sel, true);   // like /startattack: also out of range (the swing starts by itself once you are close); ended only by "disengage" above
            st.ourSwing = true;
        }


        bool const debug = AC_OPT(bool, "AutoCast.Debug", false);

        // BEARWEAVE (feral druid; .autocast bearweave): Cat -> Bear when energy is at or below Bearweave.EnterEnergy, Bear -> Cat when rage is at or below
        // Bearweave.LeaveRage, each form held at least Bearweave.WaitMs (3 s: time for the Bear to build rage before it shifts back). Written like SnareShift (which works), not as rows of the priority list: leave the form,
        // cast the other one at once, same safeguards (no global / spell cooldown, enough mana for the form, and above AutoCast.Druid.ShiftMinManaPct of your mana). It runs before the list, so the shift wins the tick.
        if (hostile && p->getClass() == CLASS_DRUID && prof->tree == 1 && st.weaveCdMs == 0 && FlagFor(st, CF_DRUID_BEARWEAVE))
        {
            bool const inCat = p->GetShapeshiftForm() == FORM_CAT;
            bool const inBear = p->GetShapeshiftForm() == FORM_BEAR || p->GetShapeshiftForm() == FORM_DIREBEAR;
            bool const lowEnergy = inCat && DisplayedPower(p, POWER_ENERGY) <= uint32(std::max(0, NumOpt(CN_BEAR_ENTER_ENERGY).Get()));
            bool const lowRage = inBear && DisplayedPower(p, POWER_RAGE) <= uint32(std::max(0, NumOpt(CN_BEAR_LEAVE_RAGE).Get()));
            uint32 const weaveMaxMana = p->GetMaxPower(POWER_MANA);
            bool const weaveManaOk = weaveMaxMana && (100.f * p->GetPower(POWER_MANA) / weaveMaxMana) >= float(NumOpt(CN_SHIFT_MIN_MANA_PCT).Get());
            if ((lowEnergy || lowRage) && weaveManaOk && st.formHeldMs >= uint32(std::max(0, NumOpt(CN_WEAVE_WAIT_MS).Get())))
            {
                uint32 const formSpell = ResolveRank(p, st, inCat ? 9634u /* Dire Bear Form */ : 768u /* Cat Form */);
                SpellInfo const* fi = formSpell ? sSpellMgr->GetSpellInfo(formSpell) : nullptr;
                if (fi && !p->GetGlobalCooldownMgr().HasGlobalCooldown(fi) && !p->HasSpellCooldown(formSpell)
                    && int32(p->GetPower(POWER_MANA)) >= fi->CalcPowerCost(p, fi->GetSchoolMask()))
                {
                    st.weaveCdMs = 1500;
                    p->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
                    st.casting = true;                       // lets the player-input hook tell this cast from one the player made
                    p->CastSpell(p, formSpell, false);
                    st.autoFormSpell = formSpell;
                    st.autoFormAtMs = uint32(GameTime::GetGameTimeMS().count());
                    st.casting = false;
                    if (debug)
                        LOG_INFO("module", "AutoCast: {} bearweave: {} -> {} (energy {}, rage {})", p->GetName(), inCat ? "Cat" : "Bear", fi->SpellName[0],
                            DisplayedPower(p, POWER_ENERGY), DisplayedPower(p, POWER_RAGE));
                    return;
                }
            }
        }

        // NO-REPEAT bookkeeping (AutoCast.NoRepeat.Enable): forget old tries, and note which of the remembered casts have shown their aura on the selected target
        bool const noRepeat = AC_OPT(bool, "AutoCast.NoRepeat.Enable", true);
        bool const skipImmune = AC_OPT(bool, "AutoCast.SkipImmune.Enable", true);
        uint32 const nowMs = uint32(GameTime::GetGameTimeMS().count());
        uint32 const holdBase = std::max<uint32>(500, AC_OPT(uint32, "AutoCast.NoRepeat.HoldMs", 6000));
        uint32 const holdMax = std::max<uint32>(holdBase, AC_OPT(uint32, "AutoCast.NoRepeat.MaxMs", 60000));
        if (noRepeat)
        {
            auto& tries = st.refreshTries;
            tries.erase(std::remove_if(tries.begin(), tries.end(), [&](State::RefreshTry const& t) { return nowMs - t.atMs > holdMax + 10000; }), tries.end());
            for (State::RefreshTry& t : tries)
                if (!t.seen && t.target == sel->GetGUID() && RowAuraPresent(p, sel, *t.row))
                    t.seen = true;
        }

        for (Action const& a : list)
        {
            Unit* target = (a.aim == Aim::Self) ? static_cast<Unit*>(p) : sel;

            bool ok = true;
            for (Condition const& c : a.conds)
                if (!Holds(p, sel, st, c)) { ok = false; break; }
            if (!ok)
                continue;

            // NO-REPEAT: this row already fired at this target and its aura never showed: wait (holdBase, then double each time, up to holdMax) before trying again
            State::RefreshTry* tried = nullptr;
            bool const refreshRow = noRepeat && IsRefreshRow(a);
            if (refreshRow)
            {
                for (State::RefreshTry& t : st.refreshTries)
                    if (t.row == &a && t.target == sel->GetGUID())
                    {
                        tried = &t;
                        break;
                    }
                if (tried && !tried->seen && nowMs - tried->atMs < std::min<uint32>(holdMax, holdBase << std::min<uint8>(tried->fails, 8)))
                    continue;
            }

            uint32 spellId = ResolveRank(p, st, a.spellId);
            if (!spellId)
                continue;                                // spell not learned yet (low level / other talents)
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            if (!info)
                continue;
            if (IsPlayerOnlyMovement(info) || IsBlocked(info))
                continue;                                // Charge, Intercept, Feral Charge, Heroic Leap ...: movement stays the player's (hard rule, whatever a profile says)
            if (skipImmune && hostile && WastedOnImmune(p, sel, st, a, info))
                continue;                                // the target is immune to it: do not waste the global cooldown, go on with the next row

            if (a.unshift)
            {
                // the spell cannot be probed while in form; check only cooldown/GCD, then leave the form and cast
                if (OnCooldown(p, info))
                    continue;
                p->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
            }
            else if (!CanCastNow(p, info, target))
                continue;

            st.casting = true;                           // lets the player-input hook tell this cast from one the player made
            SpellCastResult r = p->CastSpell(target, spellId, TRIGGERED_NONE);
            st.casting = false;
            if (r == SPELL_CAST_OK)
            {
                // a cast-time or channeled spell reaches the hook later, when it completes: remember it
                Spell* cur = p->GetCurrentSpell(CURRENT_GENERIC_SPELL);
                if (!cur || cur->GetSpellInfo()->Id != spellId)
                    cur = p->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
                st.ownSpell = (cur && cur->GetSpellInfo()->Id == spellId) ? cur : nullptr;
                if (!st.ownSpell && hostile && target == sel)
                {
                    st.openedTarget = sel->GetGUID();    // an instant: the pull is over (a cast-time spell is noted when it completes, AutoCast.cpp)
                    st.openedAtMs = nowMs;
                }
            }
            if (debug)
                LOG_INFO("module", "AutoCast: {} cast {} ({}) -> result {}", p->GetName(), spellId, a.note, uint32(r));
            if (r == SPELL_CAST_OK && st.chatDebug && p->GetSession())
                ChatHandler(p->GetSession()).PSendSysMessage("AutoCast: {}", info->SpellName[0]);   // just what is being cast
            if (r == SPELL_CAST_OK && info->HasAura(SPELL_AURA_MOD_SHAPESHIFT))
            {
                st.autoFormSpell = spellId;              // a form AutoCast just cast (AutoShift): the player's own press of the same form is dropped for a moment
                st.autoFormAtMs = uint32(GameTime::GetGameTimeMS().count());
            }
            if (r == SPELL_CAST_OK && info->Id == 75)
                st.ourSwing = true;                      // we started Auto Shot
            if (r == SPELL_CAST_OK && refreshRow)
            {
                // remember this cast: the aura must show on the target; if it does not before this row comes up again, the next wait is twice as long
                if (!tried)
                {
                    if (st.refreshTries.size() >= 32)
                        st.refreshTries.erase(st.refreshTries.begin());
                    st.refreshTries.push_back(State::RefreshTry{});
                    tried = &st.refreshTries.back();
                    tried->target = sel->GetGUID();
                    tried->row = &a;
                }
                else
                    tried->fails = tried->seen ? 0 : uint8(std::min<int>(tried->fails + 1, 8));
                tried->atMs = nowMs;
                tried->seen = false;
                if (debug && tried->fails)
                    LOG_INFO("module", "AutoCast: {} {} did not land on {} {} time(s) in a row: waiting longer before the next try", p->GetName(), spellId, sel->GetName(), uint32(tried->fails));
            }
            if (r == SPELL_CAST_OK)
            {
                return;                              // one decision per tick; the next tick sees the new GCD
            }
        }
    }
}
