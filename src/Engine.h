// AutoCast engine: data-driven priority lists ("APL"-style) evaluated server-side for a human player.
// The PLAYER chooses the target and does all movement/facing. The engine only reads the selected target.
// Within combat it picks spells; for druids it can also manage shapeshifting (config switches, see AutoCast.conf.dist).
// See docs/DESIGN.md.
#pragma once

#include "Config.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "ScriptMgr.h"   // DataMap::Base
#include "WorldPacket.h"
#include <memory>
#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>

class Player;
class Unit;
class Creature;
class SpellInfo;
class Spell;

namespace AutoCast
{
    // ---- cached config: every config read in this module goes through AC_OPT. The value is read from the config manager once per call site and
    // then served from memory; `.reload config` (WorldScript::OnAfterConfigLoad) bumps g_cfgGeneration, which makes every site re-read once.
    inline std::atomic<uint32> g_cfgGeneration{ 1 };
    template<typename T> struct CachedOpt
    {
        char const* key; T def; std::atomic<T> value; std::atomic<uint32> gen{ 0 };
        CachedOpt(char const* k, T d) : key(k), def(d), value(d) { }
        T Get()
        {
            uint32 const g = g_cfgGeneration.load(std::memory_order_relaxed);
            if (gen.load(std::memory_order_relaxed) != g)
            {
                value.store(sConfigMgr->GetOption<T>(key, def), std::memory_order_relaxed);
                gen.store(g, std::memory_order_relaxed);
            }
            return value.load(std::memory_order_relaxed);
        }
    };
#define AC_OPT(T, key, def) ([]() -> T { static ::AutoCast::CachedOpt<T> c_(key, def); return c_.Get(); }())

    // ---- config switches usable inside profiles (names/defaults live in Engine.cpp, documented in AutoCast.conf.dist)
    enum CfgFlag : int32
    {
        CF_DRUID_AUTOSHIFT,        // AutoCast.Druid.AutoShift          enter Cat/Bear Form when a feral druid has a target but no form
        CF_DRUID_PREFER_BEAR,      // AutoCast.Druid.PreferBear         which form AutoShift enters
        CF_DRUID_BEARWEAVE,        // AutoCast.Druid.Bearweave          cat <-> bear weaving by energy/rage thresholds
        CF_DRUID_PREDATORY_HEAL,   // AutoCast.Druid.PredatoryHeal      leave form to self-heal on a Predatory Swiftness proc
        CF_HEAL_AOE_PULSE,         // AutoCast.Heal.AoePulse            healers pulse their AoE heal on a selected friendly target
        CF_HEAL_SINGLE,            // AutoCast.Heal.SingleTarget        healers heal the selected friendly target, sized to what it needs
        CF_DRUID_SNARESHIFT,       // AutoCast.Druid.SnareShift        when snared / rooted, leave the current form and enter the SAME form again (breaks the snare)
        CF_AUTOLOOT,               // AutoCast.AutoLoot.DefaultOn       .autoloot: take gold and the items below from corpses near you (master switch)
        CF_AUTOLOOT_GREY,          // AutoCast.AutoLoot.Grey            .autoloot grey: also grey (Poor quality) items
        CF_AUTOLOOT_TRADE,         // AutoCast.AutoLoot.Trade           .autoloot trade: also trade materials (trade goods and gems that stack)
        CF_AUTOLOOT_ALL,           // AutoCast.AutoLoot.All             .autoloot all: take EVERY item (default off)
        CF_PET,                    // AutoCast.Pet                      .autocast pet: AutoCast chooses the abilities of a hunter's pet (PetRotation.cpp)
        CF_HUNTER_ASPECTS,         // AutoCast.Hunter.Aspects           hunters: Hawk / Dragonhawk in a fight, Viper when low on mana, Monkey for Survival in melee
        CF_COUNT
    };
    enum CfgNum : int32
    {
        CN_BEAR_ENTER_ENERGY,      // AutoCast.Druid.Bearweave.EnterEnergy   cat -> bear when energy <= this
        CN_BEAR_LEAVE_RAGE,        // AutoCast.Druid.Bearweave.LeaveRage     bear -> cat when rage <= this
        CN_FORM_MIN_MS,            // AutoCast.Druid.Bearweave.MinFormMs     never leave a form sooner than this (prevents flip-flop)
        CN_PRED_HEAL_BELOW_PCT,    // AutoCast.Druid.PredatoryHeal.BelowPct  only self-heal below this health %
        CN_AOE_MIN_ENEMIES,        // AutoCast.Aoe.MinEnemies           switch to the AoE button when at least this many enemies are in front of you
        CN_HEAL_EMERGENCY_PCT,     // AutoCast.Heal.EmergencyPct        target below this % health: fastest big heals, shields, cooldown heals
        CN_HEAL_BIG_PCT,           // AutoCast.Heal.BigPct              target below this %: the large efficient heals
        CN_HEAL_TOPUP_PCT,         // AutoCast.Heal.TopUpPct            target below this %: HoTs and small heals; at or above it, nothing is cast
        CN_RAGE_DUMP,              // AutoCast.Rage.DumpAbove           WARRIOR: Heroic Strike only above this much rage ("a ton"): rage is kept for the reactive / proc attacks
        CN_RAGE_DUMP_BEAR,         // AutoCast.Rage.BearDumpAbove       BEAR: Maul and filler Swipe only above this much rage
        CN_RAGE_STARVED,           // AutoCast.Rage.StarvedBelow        rage generators (Bloodrage) when rage is below this
        CN_BARKSKIN_PCT,           // AutoCast.Defensive.BarkskinBelowPct          druid: Barkskin below this % of your health
        CN_SHAMAN_RAGE_HP_PCT,     // AutoCast.Defensive.ShamanisticRageHpBelowPct  shaman: Shamanistic Rage below this % of your health
        CN_SHAMAN_RAGE_MANA_PCT,   // AutoCast.Defensive.ShamanisticRageManaBelowPct  ... or below this % of your mana
        CN_DK_DEF_PCT,             // AutoCast.Defensive.DeathKnightBelowPct         death knight: Rune Tap / Vampiric Blood below this % of your health
        CN_SHIFT_MIN_MANA_PCT,     // AutoCast.Druid.ShiftMinManaPct                 druid: SnareShift and bearweave stop below this % of your mana (AutoShift has no mana floor)
        CN_WEAVE_WAIT_MS,          // AutoCast.Druid.Bearweave.WaitMs   bearweave only: wait this long in a form before shifting out of it (time for the Bear to build rage)
        CN_DEBUFF_SKIP_CASTERS,    // AutoCast.Debuff.SkipCasters       1 = Demoralizing Roar / Shout and Thunder Clap are not used on casters (they only weaken MELEE attacks)
        CN_DEBUFF_MIN_HP_PCT,      // AutoCast.Debuff.MinTargetHpPct    ... nor on a target below this % health (it dies before the debuff pays off)
        CN_DEBUFF_TRIVIAL_LEVELS,  // AutoCast.Debuff.TrivialLevels     ... nor on a target this many levels (or more) below you; 0 = never skip for level
        CN_DEBUFF_ENEMIES,         // AutoCast.Debuff.EnemiesAlways     ... unless at least this many enemies are in combat around you (the debuff hits them all); 0 = never
        CN_PRIEST_SHIELD_PCT,      // AutoCast.Defensive.PowerWordShieldBelowPct   priest: Power Word: Shield on yourself below this % of your health
        CN_VIPER_BELOW_PCT,        // AutoCast.Hunter.ViperBelowPct     hunter: Aspect of the Viper below this % of your mana; 0 = never
        CN_VIPER_UNTIL_PCT,        // AutoCast.Hunter.ViperUntilPct     ... and back to the normal aspect at this %
        CN_COUNT
    };

    // Conditions are evaluated at decision time. "id" = spell id of an aura (any rank), "v" = value (or config number, see cfg).
    enum class Cond : uint8
    {
        TargetHpBelowPct, TargetHpAtLeastPct, SelfHpBelowPct,
        PowerAtLeast, PowerBelow,            // displayed units of the main power (rage/runic power are shown /10 in game)
        PowerPctAtLeast, PowerPctBelow,      // percent of max main power (mana %)
        SelfAuraMissing, SelfAuraPresent,
        SelfAuraStacksAtLeast, SelfAuraStacksBelow,
        SelfAuraRemainingBelowMs,            // true when MISSING or below ("refresh it")
        SelfAuraRemainingAtLeastMs,          // false when missing
        TargetAuraMissingMine,               // my aura NOT on the target, or about to expire (AutoCast.RefreshMs + its cast time): "keep it up"
        TargetAuraRemainingBelowMs,          // my aura on target; true when missing or below
        TargetAuraRemainingAtLeastMineMs,    // my aura on target; false when missing
        TargetAuraRemainingBelowAnyMs,       // aura from ANY caster; true when missing or below (e.g. Mangle debuff)
        TargetAuraStacksAtLeastMine, TargetAuraStacksBelowMine,
        ComboPointsAtLeast, ComboPointsBelow,
        EnemiesNearTargetBelow,              // fewer than v enemies as counted for EnemiesNearTargetAtLeast (single-target mode)
        EnemiesNearTargetAtLeast,            // enemies in combat, alive, within AutoCast.Aoe.Range of YOU and in front of you; 0 if any of them has a breakable crowd control on it
        InCatForm, InBearForm, NoForm,       // druid shapeshift state
        FormHeldAtLeastMs,                   // current form has been kept this long
        EnergyAtMost, RageAtMost,            // raw energy / displayed rage, whatever the current form
        ConfigOn, ConfigOff,                 // id = CfgFlag
        AutoShotIdle,                        // hunter: Auto Shot is not currently repeating
        TargetCasting,                       // the target is casting or channeling a spell with a cast timer right now (not Auto Shot, not a wand)
        InMeleeRange, OutOfMeleeRange,       // the selected target is / is not within melee reach of you
        NoMeleeSpellQueued,                  // no "next melee swing" ability (Heroic Strike, Cleave, Maul, Raptor Strike) is already waiting
        ManaPctAtLeast,                      // cfg number: mana (not the form's power) is at least this % of its maximum
        SpellKnown, SpellUnknown,            // id = a spell id: you do / do not know any rank of it (separates talent-only buttons in merged lists)
        TargetAttackingOther,                // the target is fighting someone other than you (the taunt condition)
        NotInBattleground,                   // you are not in a battleground or arena (Map::IsBattlegroundOrArena)
        DebuffWorthIt,                       // an area weakening debuff (Demoralizing Roar / Shout, Thunder Clap) is worth its rage on this target: see AutoCast.Debuff.* (Engine.cpp)
        TargetWorthIt,                       // a debuff that helps against any target (Hunter's Mark) is worth its cast: the target is not nearly dead and not trivial (AutoCast.Debuff.*)
        SpecIs, SpecIsNot,                   // v = talent tree 0..2 (order of the talent UI): most of your talents are / are not in it (no talents yet = in none)
        HasRangedWeapon,                     // a bow, gun, crossbow ... is equipped and not broken
        Opening                              // the pull: neither you nor the target is in combat yet, and AutoCast has not just cast at it (a bolt may still be in the air)
    };

    struct Condition
    {
        Cond   type;
        uint32 id  = 0;
        int32  v   = 0;
        int32  cfg = -1;    // >= 0: ignore v and use the CfgNum with this index (config-tunable thresholds)
    };

    enum class Aim : uint8 { Victim, Self };

    struct Action
    {
        uint32 spellId;                 // any rank: the highest rank the player KNOWS is used
        Aim    aim = Aim::Victim;       // Victim = the selected unit (hostile list: enemy, friendly list: friend)
        std::vector<Condition> conds;   // all must hold
        char const* note = "";
        bool   unshift = false;         // cancel the druid form first (needed for spells not castable in form; skips the castability probe)
    };

    struct Profile
    {
        uint8 classId;                  // CLASS_*
        uint8 tree;                     // talent tab index 0..2 (order of the talent UI)
        char const* name;
        bool meleeAutoAttack;           // start auto-attack when in melee range of a hostile selected target
        std::vector<Action> actions;    // used when the selected target is hostile; first that passes wins each tick
        std::vector<Action> friendlyActions; // used when the selected target is friendly (healer pulses); may be empty

        // a constructor (not plain aggregate init) so profiles without friendly actions can leave that list out without compiler warnings
        Profile(uint8 c, uint8 t, char const* n, bool melee, std::vector<Action> a, std::vector<Action> f = {})
            : classId(c), tree(t), name(n), meleeAutoAttack(melee), actions(std::move(a)), friendlyActions(std::move(f)) { }
    };

    // a corpse the player got kill credit for, waiting to be auto looted (see AutoLoot.cpp); times are game time ms
    struct AutoLootKill { uint64 guid; uint32 expiresMs; uint32 retryMs; };

    // per-player runtime state, stored on Player::CustomData
    struct State : public DataMap::Base
    {
        bool     on = false;
        uint32   accMs = 0;
        uint32   specRefreshMs = 0;
        uint8    lastForm = 0;
        uint32   autoLootMs = 0;    // throttle of the auto loot scan (AutoLoot.cpp)
        std::vector<AutoLootKill> autoLootKills;           // corpses you got kill credit for and have not looted yet (AutoLoot.cpp)
        uint32   autoFormSpell = 0; // the last druid form AutoCast cast itself, and when (game time ms): the player's duplicate press is dropped (AutoCast.cpp)
        uint32   autoFormAtMs = 0;
        uint32   weaveCdMs = 0;     // bearweave: no second attempt within this time (Engine.cpp)
        uint32   formHeldMs = 0;
        Profile const* profile = nullptr;
        // the PLAYER trumps AutoCast: any spell the player casts by hand pauses the rotation for AutoCast.PlayerInputPauseMs (see AutoCast.cpp, OnPlayerSpellCast)
        uint32   pauseMs = 0;
        bool     ourSwing = false;                // AutoCast started the melee swing / Auto Shot, so AutoCast ends it when you disengage
        bool     chatDebug = false;         // .autocast debug on: each spell AutoCast casts is shown in this player's chat (never saved)
        bool     casting = false;           // true while AutoCast itself is casting (so the hook can tell its own casts from the player's)
        // a cast the player sent a moment too early (global cooldown still running): held here and sent again the moment the cooldown ends (AutoCast.cpp)
        // per-player overrides of the druid config switches, set with .autocast bearweave / autoshift / bear (session only): -1 = use the config, 0 = off, 1 = on
        int8     flagOv[CF_COUNT];
        uint32   snareShiftCdMs = 0;       // after a snare-shift, wait this long before another
        State() { for (int8& f : flagOv) f = -1; }
        std::shared_ptr<WorldPacket> heldCast;
        uint32   heldSpellId = 0;
        uint32   heldAgeMs = 0;
        bool     replaying = false;         // the next cast packet is our own replay: let it through untouched
        Spell const* ownSpell = nullptr;    // a cast-time / channeled spell AutoCast started (it reaches the hook later, when the cast completes)
        // caches (all rebuilt cheaply; `mutable` because conditions see the state as const)
        mutable std::unordered_map<uint32, uint32> rankCache;   // base spell id -> highest known rank (cleared with the twice-a-second talent re-read)
        mutable uint32 aoeCount = 0;                            // last enemy count for AoE conditions
        mutable uint32 aoeAgeMs = 1000000;                      // how old it is (recounted at most every 200 ms)
        uint8    tree = 255;                // talent tree last read (0..2, 255 = none), cached between the twice-a-second re-reads
        // auto fishing (Fishing.cpp)
        bool     fishing = false;
        uint32   fishAccMs = 0;
        uint32   biteMs = 0;
        uint32   idleMs = 0;
        uint32   stuckMs = 0;       // time spent unable to recast
        bool     fishAuto = false;  // fishing was engaged automatically because the player cast it
        bool     fishOptOut = false;// player typed .autofish off: do not auto-engage again
        uint8    retargetWhy = 0;   // last reason RetargetTick logged for not sending (so each reason is logged once)
        uint32   retargetAtkMs = 0; // throttle of the start-attack-on-a-fighting-target check (Retarget.cpp)
        uint32   retargetMs = 0;    // time since the last retarget payload was sent (Retarget.cpp)
        uint8    fishDbg = 0;       // last fishing step that was written to the log (AutoCast.Debug), so each step is logged once
        // NO-REPEAT: a "keep it up" row (a debuff / DoT the target should carry) that fired at a target and did NOT produce its aura (immune, resisted, cannot be applied
        // there) waits longer each time before it fires at that target again (AutoCast.NoRepeat.*, Engine.cpp). Cleared as soon as the aura is seen on the target.
        struct RefreshTry
        {
            ObjectGuid target;
            Action const* row = nullptr;
            uint32 atMs = 0;       // game time of the last cast
            uint8  fails = 0;      // casts in a row after which the aura never showed
            bool   seen = false;   // the aura was seen on the target after the last cast
        };
        std::vector<RefreshTry> refreshTries;
        // the pull (Cond::Opening): the last enemy AutoCast finished a cast at, and when (game time ms)
        ObjectGuid openedTarget;
        uint32   openedAtMs = 0;
        // hunter pet (PetRotation.cpp); times are game time ms, 0 = never
        struct PetAreaHit { uint32 atMs; uint32 amount; };
        std::vector<PetAreaHit> petAreaHits;     // area damage the pet took in the last seconds
        uint32   petHitMs = 0;
        uint32   ownerHitMs = 0;
        uint32   petAccMs = 0;
        uint32   petPressSpell = 0;              // the last pet ability the player pressed, and when
        uint32   petPressMs = 0;
        bool     petCasting = false;             // true while AutoCast itself makes the pet cast
    };

    // profiles (Profiles.cpp loads them from rotations/*.json when the server starts)
    Profile const* FindProfile(uint8 classId, uint8 tree);
    uint8 DetectTree(Player* player);                 // 0..2, or 255 when no talents are spent

    // silent "would the core accept this cast right now" check (cooldown, GCD, moving, CheckCast); never sends an error to the player
    bool ProbeCast(Player* player, SpellInfo const* info, Unit* target);
    uint32 ProbeCastResult(Player* player, SpellInfo const* info, Unit* target);   // same check, returns the SpellCastResult number (255 = OK)
    void AutoLootNoteKill(Player* player, State& st, Creature* killed);   // AutoLoot.cpp: remember a corpse you got kill credit for
    void AutoLootTick(Player* player, State& st, uint32 diffMs);   // AutoLoot.cpp: take gold / grey / trade items from corpses within loot distance
    bool FlagIsOn(State const& st, CfgFlag f);                      // a config switch with the player's own override applied
    void RetargetTick(Player* player, State& st, uint32 diffMs);   // Retarget.cpp: Warden Lua payload that picks a new target in combat
    State* FindState(Player* player);                               // AutoCast.cpp: null when the player has none
    std::string RotationsDir();                                     // Profiles.cpp
    bool IsSpellBlocked(SpellInfo const* info);                     // Engine.cpp: on AutoCast.Blocklist
    void PetTick(Player* player, State& st, uint32 diffMs);         // PetRotation.cpp: call every update while `on`
    void PetPressed(State& st, uint32 spellId);                     // PetRotation.cpp: the player pressed a pet ability
    void FishTick(Player* player, State& st, uint32 diffMs);   // Fishing.cpp: call every update while the player has fishing on

    // engine (Engine.cpp)
    void Tick(Player* player, State& st, uint32 elapsedMs);   // call every TickMs while `on`
}
