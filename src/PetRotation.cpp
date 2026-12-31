// HUNTER PETS: AutoCast decides which ability the pet uses next.
// The rules are data: rotations/pet/hunter.json (first rule that passes wins; format in the file's _help and in CLAUDE.md).
//
// The server's own pet AI takes the abilities whose autocast border is on and casts one of them AT RANDOM. While AutoCast and its pet switch are on, that is
// refused (AllSpellScript::OnSpellCheckCast) for everything a hunter pet knows, and the rules below cast instead, whatever the pet bar says. What the player presses
// always goes through. The saved autocast settings are never changed, so `.autocast pet off` gives the normal pet bar back.
//
// Never done here: picking the pet's target, moving it by hand, changing its stance.
#include "CellImpl.h"
#include "CharmInfo.h"
#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "Engine.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Log.h"
#include "MotionMaster.h"
#include "Pet.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldSession.h"
#include <algorithm>
#include <boost/bind/placeholders.hpp>   // see Profiles.cpp
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <list>
#include <string>
#include <vector>

namespace AutoCast
{
    namespace
    {
        namespace pt = boost::property_tree;

        // rotations/validate.py reads the names from this list: one PC_x per condition, "v" in the comment = it takes a "value"
#define AC_PET_CONDS(X) \
        X(TargetAttackingOwner)          /* the pet's target is attacking you */ \
        X(TargetAttackingOwnerOrPet)     /* ... you or the pet */ \
        X(TargetIsCreature)              /* not a player */ \
        X(TargetCasting)                 /* a cast or channel with a timer */ \
        X(TargetCastingInterruptible)    /* ... that an interrupt can stop */ \
        X(TargetFleeing)                 /* the target is running away */ \
        X(TargetNotHeld)                 /* not already stunned or rooted */ \
        X(TargetUsesWeapon)              /* holds a weapon (disarm) */ \
        X(TargetIsElite)                 /* elite or boss */ \
        X(TargetInMelee)                 /* the pet can reach it */ \
        X(TargetHpAtLeastPct)            /* v */ \
        X(TargetDistanceAtLeast)         /* v: yards from the pet */ \
        X(EnemiesNearPetAtLeast)         /* v: fighting enemies within 8 yards of the pet */ \
        X(NoCrowdControlNearPet)         /* nobody near the pet would be woken up by damage */ \
        X(PetHpBelowPct)                 /* v */ \
        X(PetHpAtLeastPct)               /* v */ \
        X(PetBeingHit)                   /* attacked, or hurt in the last 3 seconds */ \
        X(PetNotBeingHit) \
        X(PetAttackersAtLeast)           /* v */ \
        X(PetAreaDamageAtLeastPct)       /* v: % of the pet's health lost to area damage in the last 3 seconds */ \
        X(PetMoving) \
        X(PetNotMoving) \
        X(PetMayMove)                    /* not told to stay */ \
        X(PetControlled)                 /* stunned, feared, confused, rooted or slowed */ \
        X(PetAuraMissing)                /* id */ \
        X(PetInCombat) \
        X(OwnerHpBelowPct)               /* v */ \
        X(OwnerManaBelowPct)             /* v */ \
        X(OwnerBeingHit) \
        X(OwnerInCombat) \
        X(NobodyInCombat)                /* neither you nor the pet */ \
        X(FocusToSpare)                  /* v: Focus that must be left over, plus the cost of a "special" that is ready within 2 seconds */

        enum class PC : uint8
        {
#define X(n) n,
            AC_PET_CONDS(X)
#undef X
        };
        char const* const PC_NAMES[] =
        {
#define X(n) #n,
            AC_PET_CONDS(X)
#undef X
        };

        struct PetCond { PC type; int32 v = 0; uint32 id = 0; };
        enum class PetAim : uint8 { Target, Self, Owner };
        struct PetRule
        {
            std::string note;
            PetAim aim = PetAim::Target;
            bool special = false;                        // Bite / Claw / Smack save Focus for these (FocusToSpare)
            bool petDead = false;                        // only while the pet is dead
            std::vector<uint32> spells;                  // any rank: the highest one the pet knows is used
            std::vector<std::vector<PetCond>> when;      // any of these groups; inside a group all must hold; empty = always
        };

        constexpr uint32 RECENT_MS = 3000;
        constexpr float NEAR_YARDS = 8.0f;

        uint32 NowMs() { return uint32(GameTime::GetGameTimeMS().count()); }

        // ---------------------------------------------------------------- loading
        std::vector<PetRule> Load()
        {
            std::string const path = RotationsDir() + "/pet/hunter.json";
            std::vector<PetRule> rules;
            try
            {
                pt::ptree root;
                pt::read_json(path, root);
                for (auto const& kv : root.get_child("rules"))
                {
                    pt::ptree const& n = kv.second;
                    PetRule r;
                    r.note = n.get<std::string>("note");
                    std::string const aim = n.get<std::string>("aim", "target");
                    if (aim != "target" && aim != "self" && aim != "owner")
                        throw std::runtime_error(r.note + ": \"aim\" must be target, self or owner");
                    r.aim = aim == "self" ? PetAim::Self : aim == "owner" ? PetAim::Owner : PetAim::Target;
                    r.special = n.get<bool>("special", false);
                    r.petDead = n.get<bool>("petDead", false);
                    for (auto const& s : n.get_child("spells"))
                        r.spells.push_back(s.second.get<uint32>("spell"));
                    if (auto any = n.get_child_optional("whenAny"))
                        for (auto const& g : *any)
                        {
                            std::vector<PetCond> group;
                            for (auto const& c : g.second)
                            {
                                bool const plain = c.second.empty();
                                std::string const name = plain ? c.second.data() : c.second.get<std::string>("if");
                                auto const it = std::find_if(std::begin(PC_NAMES), std::end(PC_NAMES), [&name](char const* x) { return name == x; });
                                if (it == std::end(PC_NAMES))
                                    throw std::runtime_error(r.note + ": unknown condition '" + name + "'");
                                PetCond pc;
                                pc.type = PC(it - std::begin(PC_NAMES));
                                pc.v = plain ? 0 : c.second.get<int32>("value", 0);
                                pc.id = plain ? 0 : c.second.get<uint32>("id", 0);
                                group.push_back(pc);
                            }
                            r.when.push_back(std::move(group));
                        }
                    rules.push_back(std::move(r));
                }
            }
            catch (std::exception const& e)
            {
                LOG_ERROR("module", "AutoCast pet rules: {}: {}. Hunter pets keep the normal pet bar until it is fixed (check it with: python3 rotations/validate.py)", path, e.what());
                return {};
            }
            LOG_INFO("module", "AutoCast: loaded {} hunter pet rule(s) from {}", rules.size(), path);
            return rules;
        }
        std::vector<PetRule> const& Rules()
        {
            static std::vector<PetRule> const rules = Load();
            return rules;
        }

        // ---------------------------------------------------------------- facts
        uint32 KnownRank(Pet const* pet, uint32 spellId)
        {
            uint32 best = 0;
            uint32 cur = sSpellMgr->GetFirstSpellInChain(spellId);
            if (!cur)
                cur = spellId;
            for (int guard = 0; cur && guard < 32; ++guard)
            {
                if (pet->HasSpell(cur))
                    best = cur;
                cur = sSpellMgr->GetNextSpellInChain(cur);
            }
            return best;
        }

        // what one decision needs more than once
        struct Scene
        {
            Player* owner;
            Pet* pet;
            Unit* target;       // the pet's own target, may be null
            State const& st;
            uint32 now;
            int32 near = -1;    // fighting enemies near the pet, -1 = not counted yet
            bool crowdControl = false;

            void CountNear()
            {
                if (near >= 0)
                    return;
                near = 0;
                std::list<Unit*> found;
                Acore::AnyUnfriendlyUnitInObjectRangeCheck check(pet, pet, NEAR_YARDS);
                Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(pet, found, check);
                Cell::VisitObjects(pet, searcher, NEAR_YARDS);
                for (Unit* u : found)
                {
                    if (!u->IsAlive() || !owner->IsValidAttackTarget(u))
                        continue;
                    if (u->HasBreakableByDamageCrowdControlAura())
                        crowdControl = true;
                    else if (u->IsInCombat())
                        ++near;
                }
            }
            bool Recent(uint32 atMs) const { return atMs && now - atMs < RECENT_MS; }
            bool PetHit() const { return !pet->getAttackers().empty() || Recent(st.petHitMs); }
        };

        bool Interruptible(Unit const* target)
        {
            // the same test as Spell::EffectInterruptCast
            for (CurrentSpellTypes type : { CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL })
            {
                Spell* spell = target->GetCurrentSpell(type);
                if (!spell || spell->GetSpellInfo()->PreventionType != SPELL_PREVENTION_TYPE_SILENCE)
                    continue;
                if (spell->getState() != SPELL_STATE_CASTING && !(spell->getState() == SPELL_STATE_PREPARING && spell->GetCastTime() > 0))
                    continue;
                if (type == CURRENT_GENERIC_SPELL ? (spell->GetSpellInfo()->InterruptFlags & SPELL_INTERRUPT_FLAG_INTERRUPT) != 0
                                                  : (spell->GetSpellInfo()->ChannelInterruptFlags & CHANNEL_INTERRUPT_FLAG_INTERRUPT) != 0)
                    return true;
            }
            return false;
        }

        bool Fleeing(Unit* target, Player* owner, Pet* pet)
        {
            if (target->HasUnitState(UNIT_STATE_FLEEING) || target->GetMotionMaster()->GetCurrentMovementGeneratorType() == ASSISTANCE_MOTION_TYPE)
                return true;
            // a player: moving with the back to both of you
            return target->IsPlayer() && target->isMoving() && !target->HasInArc(float(M_PI), owner) && !target->HasInArc(float(M_PI), pet);
        }

        // the most a "special" costs that is ready now or within 2 seconds
        int32 SpecialCost(Scene const& s)
        {
            int32 most = 0;
            for (PetRule const& r : Rules())
                if (r.special)
                    for (uint32 base : r.spells)
                        if (uint32 const id = KnownRank(s.pet, base))
                            if (SpellInfo const* info = sSpellMgr->GetSpellInfo(id))
                                if (!IsSpellBlocked(info) && s.pet->GetSpellCooldown(id) <= 2000)
                                    most = std::max(most, info->CalcPowerCost(s.pet, info->GetSchoolMask()));
            return most;
        }

        bool Holds(Scene& s, PetCond const& c, SpellInfo const* info)
        {
            Unit* t = s.target;
            switch (c.type)
            {
                case PC::TargetAttackingOwner:       return t && t->GetVictim() == s.owner;
                case PC::TargetAttackingOwnerOrPet:  return t && (t->GetVictim() == s.owner || t->GetVictim() == s.pet);
                case PC::TargetIsCreature:           return t && t->IsCreature();
                case PC::TargetCasting:              return t && t->IsNonMeleeSpellCast(false, false, true);   // not Auto Shot, not a wand
                case PC::TargetCastingInterruptible: return t && Interruptible(t);
                case PC::TargetFleeing:              return t && Fleeing(t, s.owner, s.pet);
                case PC::TargetNotHeld:              return t && !t->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED);
                case PC::TargetUsesWeapon:           return t && t->HasWeapon(BASE_ATTACK) && !t->HasAuraType(SPELL_AURA_MOD_DISARM);
                case PC::TargetIsElite:              return t && t->IsCreature() && (t->ToCreature()->isElite() || t->ToCreature()->isWorldBoss() || t->ToCreature()->IsDungeonBoss());
                case PC::TargetInMelee:              return t && s.pet->IsWithinMeleeRange(t);
                case PC::TargetHpAtLeastPct:         return t && t->GetHealthPct() >= float(c.v);
                case PC::TargetDistanceAtLeast:      return t && s.pet->GetDistance(t) >= float(c.v);
                case PC::EnemiesNearPetAtLeast:      s.CountNear(); return s.near >= c.v;
                case PC::NoCrowdControlNearPet:      s.CountNear(); return !s.crowdControl;
                case PC::PetHpBelowPct:              return s.pet->GetHealthPct() < float(c.v);
                case PC::PetHpAtLeastPct:            return s.pet->GetHealthPct() >= float(c.v);
                case PC::PetBeingHit:                return s.PetHit();
                case PC::PetNotBeingHit:             return !s.PetHit();
                case PC::PetAttackersAtLeast:        return int32(s.pet->getAttackers().size()) >= c.v;
                case PC::PetAreaDamageAtLeastPct:
                {
                    uint64 sum = 0;
                    for (State::PetAreaHit const& h : s.st.petAreaHits)
                        if (s.Recent(h.atMs))
                            sum += h.amount;
                    return sum && sum * 100 >= uint64(s.pet->GetMaxHealth()) * uint64(std::max(1, c.v));
                }
                case PC::PetMoving:                  return s.pet->isMoving();
                case PC::PetNotMoving:               return !s.pet->isMoving();
                case PC::PetMayMove:                 return s.pet->GetCharmInfo() && !s.pet->GetCharmInfo()->HasCommandState(COMMAND_STAY);
                case PC::PetControlled:
                {
                    if (s.pet->HasUnitState(UNIT_STATE_CONTROLLED | UNIT_STATE_ROOT))
                        return true;
                    auto const& slows = s.pet->GetAuraEffectsByType(SPELL_AURA_MOD_DECREASE_SPEED);
                    return std::any_of(slows.begin(), slows.end(), [&s](AuraEffect const* e) { return e->GetCasterGUID() != s.pet->GetGUID(); });   // not Cower's own slow
                }
                case PC::PetAuraMissing:             return !s.pet->HasAura(c.id);
                case PC::PetInCombat:                return s.pet->IsInCombat();
                case PC::OwnerHpBelowPct:            return s.owner->GetHealthPct() < float(c.v);
                case PC::OwnerManaBelowPct:
                {
                    uint32 const mx = s.owner->GetMaxPower(POWER_MANA);
                    return mx && 100.0f * s.owner->GetPower(POWER_MANA) / mx < float(c.v);
                }
                case PC::OwnerBeingHit:              return !s.owner->getAttackers().empty() || s.Recent(s.st.ownerHitMs);
                case PC::OwnerInCombat:              return s.owner->IsInCombat();
                case PC::NobodyInCombat:             return !s.owner->IsInCombat() && !s.pet->IsInCombat();
                case PC::FocusToSpare:
                    return int32(s.pet->GetPower(POWER_FOCUS)) - info->CalcPowerCost(s.pet, info->GetSchoolMask()) >= c.v + SpecialCost(s);
            }
            return false;
        }

        bool RulePasses(Scene& s, PetRule const& r, SpellInfo const* info)
        {
            if (r.when.empty())
                return true;
            for (std::vector<PetCond> const& group : r.when)
                if (std::all_of(group.begin(), group.end(), [&](PetCond const& c) { return Holds(s, c, info); }))
                    return true;
            return false;
        }

        // would every part of the spell bounce off?
        bool Useless(Pet* pet, Unit* target, SpellInfo const* info)
        {
            if (target->IsImmunedToSpell(info, pet))
                return true;
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            {
                SpellEffectInfo const& e = info->Effects[i];
                if (!e.IsEffect() || target->IsImmunedToSpellEffect(info, i, pet))
                    continue;
                bool const damage = e.Effect == SPELL_EFFECT_SCHOOL_DAMAGE || e.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE;
                if (!damage || !target->IsImmunedToDamage(pet, info))
                    return false;
            }
            return true;
        }

        bool TryCast(Player* owner, State& st, Pet* pet, SpellInfo const* info, Unit* target)
        {
            // a bleed / poison / debuff / boost that does not stack is not renewed before it is about to end
            if (info->StackAmount <= 1)
                if (Aura* a = target->GetAura(info->Id, pet->GetGUID()))
                    if (a->GetDuration() < 0 || a->GetDuration() > 1500)
                        return false;
            if (target != pet && !info->IsPositive() && Useless(pet, target, info))
                return false;

            st.petCasting = true;                        // lets OnSpellCheckCast tell our cast from the pet AI's
            Spell* spell = new Spell(pet, info, TRIGGERED_NONE);
            spell->LoadScripts();
            SpellCastResult res = spell->CheckPetCast(target);
            if (res == SPELL_FAILED_UNIT_NOT_INFRONT)    // the pet turns to its target by itself, as the pet AI does
            {
                pet->SetInFront(target);
                pet->SendUpdateToPlayer(owner);
                res = SPELL_CAST_OK;
            }
            if (res != SPELL_CAST_OK)
            {
                delete spell;
                st.petCasting = false;
                return false;
            }
            if (!info->IsCooldownStartedOnEvent())
                pet->AddSpellCooldown(info->Id, 0, 0);
            SpellCastTargets targets;
            targets.SetUnitTarget(target);
            spell->prepare(&targets);
            // a channel (Pin, Lick Your Wounds) would be broken off by the step the pet is taking
            if (info->IsChanneled() && !info->IsActionAllowedChannel() && pet->IsMovementPreventedByCasting())
                pet->StopMoving();
            st.petCasting = false;
            return true;
        }

        bool PetSwitchOn(State const& st) { return st.on && FlagIsOn(st, CF_PET) && !Rules().empty(); }

        Player* HunterOf(Unit const* unit)
        {
            if (!unit || !unit->IsPet() || static_cast<Pet const*>(unit)->getPetType() != HUNTER_PET)
                return nullptr;
            return static_cast<Pet const*>(unit)->GetOwner();
        }
    }

    void PetTick(Player* p, State& st, uint32 diffMs)
    {
        if (p->getClass() != CLASS_HUNTER)
            return;
        st.petAccMs += diffMs;
        if (st.petAccMs < std::max<uint32>(100, AC_OPT(uint32, "AutoCast.TickMs", 250)))
            return;
        st.petAccMs = 0;
        std::erase_if(st.petAreaHits, [now = NowMs()](State::PetAreaHit const& h) { return now - h.atMs >= RECENT_MS; });

        Pet* pet = p->GetPet();
        if (!pet || !pet->IsInWorld() || pet->getPetType() != HUNTER_PET || !p->IsAlive() || !PetSwitchOn(st))
            return;
        CharmInfo* charm = pet->GetCharmInfo();
        if (!charm || pet->isPossessed() || pet->HasUnitState(UNIT_STATE_CASTING) || charm->GetForcedSpell() || pet->HasTempSpell())
            return;                                      // busy, or on its way to do what the player pressed

        Unit* target = pet->GetVictim();
        if (target && !target->IsAlive())
            target = nullptr;
        bool const held = target && target->HasBreakableByDamageCrowdControlAura(pet);     // never wake up a sheep

        Scene s{ p, pet, target, st, NowMs() };
        for (PetRule const& r : Rules())
        {
            if (r.petDead == pet->IsAlive())
                continue;
            Unit* aim = r.aim == PetAim::Self ? static_cast<Unit*>(pet) : r.aim == PetAim::Owner ? static_cast<Unit*>(p) : target;
            if (!aim || (r.aim == PetAim::Target && held))
                continue;
            for (uint32 base : r.spells)
            {
                uint32 const id = KnownRank(pet, base);
                SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
                if (!info || pet->HasSpellCooldown(id) || charm->GetGlobalCooldownMgr().HasGlobalCooldown(info) || IsSpellBlocked(info))
                    continue;
                if (!RulePasses(s, r, info) || !TryCast(p, st, pet, info, aim))
                    continue;
                if (AC_OPT(bool, "AutoCast.Debug", false))
                    LOG_INFO("module", "AutoCast: {}'s pet cast {} ({}): {}", p->GetName(), info->SpellName[0], id, r.note);
                if (st.chatDebug && p->GetSession())
                    ChatHandler(p->GetSession()).PSendSysMessage("AutoCast: pet: {}", info->SpellName[0]);
                return;                                  // one cast per tick
            }
        }
    }

    void PetPressed(State& st, uint32 spellId)
    {
        st.petPressSpell = spellId;
        st.petPressMs = NowMs();
    }
}

using namespace AutoCast;

// refuses the server's own random autocast (see the top of this file)
class AutoCast_PetSpellScript : public AllSpellScript
{
public:
    AutoCast_PetSpellScript() : AllSpellScript("AutoCast_PetSpellScript", { ALLSPELLHOOK_ON_SPELL_CHECK_CAST }) { }

    void OnSpellCheckCast(Spell* spell, bool strict, SpellCastResult& res) override
    {
        if (!strict || res != SPELL_CAST_OK || spell->IsTriggered() || !spell->GetCaster()->IsCreature())
            return;
        Pet* pet = spell->GetCaster()->ToCreature()->ToPet();
        Player* owner = HunterOf(pet);
        if (!owner)
            return;
        State* st = FindState(owner);
        if (!st || st->petCasting || !PetSwitchOn(*st) || pet->isPossessed())
            return;
        uint32 const id = spell->GetSpellInfo()->Id;
        if (!pet->HasSpell(id))
            return;                                      // cast by a script (Carrion Feeder's meal, Intimidation's stun)
        // the player's own press: being handled right now, or the pet is still walking up to do it
        CharmInfo* charm = pet->GetCharmInfo();
        if (charm && uint32(std::abs(charm->GetForcedSpell())) == id)
            return;
        if (st->petPressSpell == id && (pet->HasTempSpell() || NowMs() - st->petPressMs < 50))
            return;
        res = SPELL_FAILED_DONT_REPORT;
    }
};

// remembers who was hurt when, and how much area damage the pet took
class AutoCast_PetDamageScript : public UnitScript
{
public:
    AutoCast_PetDamageScript() : UnitScript("AutoCast_PetDamageScript", true,
        { UNITHOOK_ON_DAMAGE, UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK, UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN }) { }

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        if (!victim || attacker == victim || !damage)
            return;
        if (Player* hunter = victim->ToPlayer())
        {
            if (hunter->getClass() == CLASS_HUNTER)
                if (State* st = FindState(hunter))
                {
                    st->ownerHitMs = NowMs();
                    // TRAVEL ASPECTS: Cheetah and Pack daze you (and with Pack your group) when you are hit, so your own one goes with the first damage
                    if (st->on && AC_OPT(bool, "AutoCast.Hunter.CancelTravelAspects", true))
                        for (uint32 aspect : { 5118u /*Cheetah*/, 13159u /*Pack*/ })
                            hunter->RemoveAurasDueToSpell(aspect, hunter->GetGUID());
                }
        }
        else if (Player* owner = HunterOf(victim))
            if (State* st = FindState(owner))
                st->petHitMs = NowMs();
    }

    // already lowered by the pet's Avoidance when it gets here
    void ModifySpellDamageTaken(Unit* target, Unit* /*attacker*/, int32& damage, SpellInfo const* info) override
    {
        if (damage > 0)
            Note(target, uint32(damage), info);
    }

    // not lowered yet; also called for heals over time
    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* info) override
    {
        if (!damage || !info || info->IsPositive() || !HunterOf(target))
            return;
        bool const npc = attacker && !attacker->IsControlledByPlayer();
        Note(target, uint32(std::max(0, target->CalculateAOEDamageReduction(int32(damage), info->SchoolMask, npc))), info);
    }

private:
    static bool IsArea(SpellInfo const* info)
    {
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            SpellEffectInfo const& e = info->Effects[i];
            if (e.IsEffect() && (e.IsAreaAuraEffect() || e.IsTargetingArea() || e.Effect == SPELL_EFFECT_PERSISTENT_AREA_AURA))
                return true;
        }
        return false;
    }
    static void Note(Unit* target, uint32 amount, SpellInfo const* info)
    {
        Player* owner = HunterOf(target);
        if (!owner || !amount || !info || !IsArea(info))
            return;
        State* st = FindState(owner);
        if (!st || !st->on)
            return;
        if (st->petAreaHits.size() >= 64)
            st->petAreaHits.erase(st->petAreaHits.begin());
        st->petAreaHits.push_back({ NowMs(), amount });
    }
};

void AddAutoCastPetScripts()
{
    new AutoCast_PetSpellScript();
    new AutoCast_PetDamageScript();
}
