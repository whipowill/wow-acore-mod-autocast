// Rotation profiles. FIRST ENTRY THAT PASSES WINS each tick, so list in priority order.
//
// HOW A PROFILE IS CHOSEN (AutoCast.cpp, RefreshProfile): by STATE, not by talent spec:
//   class + stance / form (+ friend or enemy selected for druids) ; distance to the target is a CONDITION inside the lists (InMeleeRange / OutOfMeleeRange).
//   Spells the player has not learned are skipped, so one list serves every spec (Mutilate only exists for Assassination, Stormstrike for Enhancement, ...).
//   The key (the "tree" field of Profile) therefore means a STATE:
//     Warrior 0 Battle Stance, 1 Berserker Stance, 2 Defensive Stance      Druid 0 Moonkin / no form + enemy, 1 Cat + Bear, 2 Tree of Life / no form + friend
//     Priest 0 no form (damage + healing), 2 Shadowform                    Mage / Warlock 0,1,2 = talent tree (their baseline nukes are shared by every tree)
//     every other class: key 0, the only list
//
// SOURCE: ported from the wowsims WotLK simulator (https://github.com/wowsims/wotlk, master, read 2026-11-26) where it has a list, merged by hand
//   across the three trees of a class; Subtlety, Holy Paladin, Discipline and all healing / enemy-damage lists of healers are hand-written standard builds.
//   Every spell id was checked against the game's own Spell.dbc (name and rank exist). What a spell DOES in game is still tested by playing.
//   Left out on purpose: big (1 minute and longer) cooldowns, trinkets, potions, buffs, totems, curses, pets, stance dancing (docs/rotations/*.md list them).
// Rage GENERATORS (Bloodrage, Enrage) are cast although their cooldown is a minute: they are rotation tools, not burst (a design choice).
// RAGE users (warrior, bear): the main attacks come first; Heroic Strike / Maul / filler Swipe are "dumps" that only fire above AutoCast.Rage.DumpAbove
//   so the main attacks are never starved, and never while one is already queued on the next swing.
#include "Engine.h"
#include "Player.h"

namespace AutoCast
{
    namespace
    {
        using C = Cond;
        using Acts = std::vector<Action>;

        Condition cond(C t, uint32 id = 0, int32 v = 0) { return Condition{ t, id, v, -1 }; }
        Condition cfgc(C t, int32 cfgIdx)               { return Condition{ t, 0, 0, cfgIdx }; }
        Condition on(CfgFlag f)                         { return Condition{ C::ConfigOn,  uint32(f), 0, -1 }; }
        Condition off(CfgFlag f)                        { return Condition{ C::ConfigOff, uint32(f), 0, -1 }; }

        // prepend a condition to every action of a list (e.g. "only while in Cat Form")
        Acts gate(Condition g, Acts v)
        {
            for (Action& a : v)
                a.conds.insert(a.conds.begin(), g);
            return v;
        }
        Acts join(std::initializer_list<Acts> parts)
        {
            Acts out;
            for (Acts const& p : parts)
                out.insert(out.end(), p.begin(), p.end());
            return out;
        }

        // ---------------------------------------------------------------- spell / aura ids
        // Warrior
        constexpr uint32 W_BLOODRAGE = 2687, W_HEROIC_STRIKE = 47450, W_BLOODTHIRST = 23881, W_WHIRLWIND = 1680, 
            W_SLAM = 47475, W_EXECUTE = 47471, W_REND = 47465, W_OVERPOWER = 7384, W_MORTAL_STRIKE = 47486,
            W_SHIELD_SLAM = 47488, W_REVENGE = 57823, W_DEVASTATE = 47498, W_THUNDER_CLAP = 47502,
            W_COMMANDING_SHOUT = 47440, W_DEMO_SHOUT = 25203, W_SUNDER_ARMOR = 47467, A_SUNDER_ARMOR_DEBUFF = 58567, W_VICTORY_RUSH = 34428, W_SHIELD_BLOCK = 2565, W_HEROIC_THROW = 57755,
            W_PUMMEL = 6552, W_SHIELD_BASH = 72, W_SPELL_REFLECTION = 23920, W_BATTLE_SHOUT = 47436, W_CLEAVE = 47520, W_SWEEPING_STRIKES = 12328, W_BERSERKER_RAGE = 18499,
            A_BLOODSURGE = 46916, A_SUDDEN_DEATH = 52437, A_TASTE_FOR_BLOOD = 68051, A_DEMO_SHOUT_DEBUFF = 47437;
        // Druid
        constexpr uint32 D_SAVAGE_ROAR = 52610, D_RIP = 49800, D_FEROCIOUS_BITE = 48577, D_MANGLE_CAT = 48566, D_RAKE = 48574,
            D_SHRED = 48572, D_TIGERS_FURY = 50213,
            D_MANGLE_BEAR = 48564, D_LACERATE = 48568, D_DEMO_ROAR = 48560, D_SWIPE_BEAR = 48562, D_MAUL = 48480, D_FAERIE_FIRE_FERAL = 16857, D_ENRAGE = 5229, D_BARKSKIN = 22812, D_NATURES_GRASP = 53312, D_BASH = 8983, D_SWIPE_CAT = 62078 /*dbc*/, D_FAERIE_FIRE = 770 /*dbc*/,
            D_MOONFIRE = 48463 /*dbc*/, D_REJUVENATION = 48441 /*dbc*/, D_REGROWTH = 48443 /*dbc*/, D_LIFEBLOOM = 48451 /*dbc*/,
            D_NOURISH = 50464 /*dbc*/, D_SWIFTMEND = 18562 /*dbc*/, D_INSECT_SWARM = 48468, D_STARFIRE = 48465, D_WRATH = 48461,
            A_ECLIPSE_SOLAR = 48517, A_ECLIPSE_LUNAR = 48518,
            D_CAT_FORM = 768 /*dbc*/, D_DIRE_BEAR_FORM = 9634 /*dbc*/, D_HEALING_TOUCH = 48378 /*dbc*/,
            A_PREDATORY_SWIFTNESS = 69369 /*dbc*/, D_WILD_GROWTH = 53251 /*dbc*/;
        // Hunter
        constexpr uint32 H_RAPTOR_STRIKE = 48996, H_MONGOOSE_BITE = 53339, H_HUNTERS_MARK = 53338, H_AUTO_SHOT = 75 /*dbc*/, H_KILL_SHOT = 61006, H_SERPENT_STING = 49001, H_AIMED_SHOT = 49050, H_MULTI_SHOT = 49048,
            H_ARCANE_SHOT = 49045, H_STEADY_SHOT = 49052, H_CHIMERA_SHOT = 53209, H_SILENCING_SHOT = 34490, H_EXPLOSIVE_SHOT = 60053,
            H_BLACK_ARROW = 63672;
        // Mage
        constexpr uint32 M_ARCANE_BLAST = 42897, M_ARCANE_MISSILES = 42846, M_PYROBLAST = 42891, M_LIVING_BOMB = 55360,
            M_COUNTERSPELL = 2139 /*dbc*/, M_FIRE_BLAST = 42873 /*dbc*/, M_SCORCH = 42859 /*dbc*/, A_IMPROVED_SCORCH = 22959 /*dbc: the debuff*/, T_IMPROVED_SCORCH = 11095 /*dbc: the talent, rank 1*/,
            M_FIREBALL = 42833, M_FROSTBOLT = 42842, M_FROSTFIRE_BOLT = 47610, M_DEEP_FREEZE = 44572,
            A_ARCANE_BLAST_STACK = 36032, A_MISSILE_BARRAGE = 44401, A_HOT_STREAK = 48108, A_FINGERS_OF_FROST = 44544, A_BRAIN_FREEZE = 57761;   // the proc BUFFS (the talent ids 44448 / 44545 / 44549 are passive and always 'present')
        // Death Knight
        constexpr uint32 K_ICY_TOUCH = 59131, K_PLAGUE_STRIKE = 49921, K_BLOOD_STRIKE = 49930, K_HEART_STRIKE = 55262, K_DEATH_STRIKE = 49924,
            K_DEATH_COIL = 49895, K_PESTILENCE = 50842, K_FROST_STRIKE = 55268, K_OBLITERATE = 51425, K_HOWLING_BLAST = 51411,
            K_SCOURGE_STRIKE = 55271, K_HORN_OF_WINTER = 57623, K_BONE_SHIELD = 49222, K_RUNE_TAP = 48982, K_VAMPIRIC_BLOOD = 55233, K_UNBREAKABLE_ARMOR = 51271, A_FROST_FEVER = 55095, A_BLOOD_PLAGUE = 55078, A_FREEZING_FOG = 59052 /*dbc*/;
        // Rogue
        constexpr uint32 R_SLICE_AND_DICE = 6774, R_ENVENOM = 57993, R_MUTILATE = 48666, R_RUPTURE = 48672, R_EVISCERATE = 48668, R_SINISTER_STRIKE = 48638,
            R_BACKSTAB = 48657 /*dbc*/, R_HEMORRHAGE = 48660 /*dbc*/;
        // Paladin
        constexpr uint32 P_HAMMER_OF_WRATH = 48806, P_JUDGEMENT_OF_WISDOM = 53408, P_CRUSADER_STRIKE = 35395, P_DIVINE_STORM = 53385,
            P_EXORCISM = 48801, P_CONSECRATION = 48819, P_SHIELD_OF_RIGHTEOUSNESS = 61411, P_HAMMER_OF_THE_RIGHTEOUS = 53595, P_HOLY_SHIELD = 48952, P_HAMMER_OF_JUSTICE = 10308,
            A_ART_OF_WAR = 53489, A_ART_OF_WAR_2 = 59578,   // the proc buff, one id per talent rank (53488 is the passive talent)
            P_HOLY_SHOCK = 48825 /*dbc*/,
            P_HOLY_LIGHT = 48782 /*dbc*/, P_FLASH_OF_LIGHT = 48785 /*dbc*/, P_BEACON_OF_LIGHT = 53563 /*dbc*/, P_LAY_ON_HANDS = 48788 /*dbc*/;
        // Priest
        constexpr uint32 PR_SW_PAIN = 48125, PR_VAMPIRIC_TOUCH = 48160, PR_DEVOURING_PLAGUE = 48300, PR_MIND_BLAST = 48127, PR_MIND_FLAY = 48156,
            PR_CIRCLE_OF_HEALING = 48089 /*dbc*/, PR_PRAYER_OF_HEALING = 48072 /*dbc*/, PR_PRAYER_OF_MENDING = 48113 /*dbc*/,
            PR_FLASH_HEAL = 48071 /*dbc*/, PR_GREATER_HEAL = 48063 /*dbc*/, PR_RENEW = 48068 /*dbc*/, PR_POWER_WORD_SHIELD = 48066 /*dbc*/,
            A_WEAKENED_SOUL = 6788 /*dbc*/,
            PR_SMITE = 48123 /*dbc*/, PR_HOLY_FIRE = 48135 /*dbc*/, PR_PENANCE = 53007 /*dbc*/, PR_SILENCE = 15487 /*dbc*/;
        // Shaman
        constexpr uint32 S_FLAME_SHOCK = 49233, S_EARTH_SHOCK = 49231, S_LAVA_BURST = 60043, S_LIGHTNING_BOLT = 49238, S_STORMSTRIKE = 17364,
            S_LAVA_LASH = 60103, S_SHAMANISTIC_RAGE = 30823, A_MAELSTROM_WEAPON = 53817, S_CHAIN_HEAL = 55459 /*dbc*/,
            S_HEALING_WAVE = 49273 /*dbc*/, S_LESSER_HEALING_WAVE = 49276 /*dbc*/, S_RIPTIDE = 61301 /*dbc*/, S_EARTH_SHIELD = 49284 /*dbc*/;
        // Warlock
        constexpr uint32 L_HAUNT = 59164, L_CORRUPTION = 47813, L_UNSTABLE_AFFLICTION = 47843, L_LIFE_TAP = 57946, L_DRAIN_SOUL = 47855,
            L_SHADOW_BOLT = 47809, L_IMMOLATE = 47811, L_SOUL_FIRE = 47825, L_INCINERATE = 47838, L_CONFLAGRATE = 17962, L_CHAOS_BOLT = 59172,
            A_DECIMATION = 63167 /*dbc*/, A_MOLTEN_CORE = 71165 /*dbc*/;


        std::vector<Profile> Build()
        {
            std::vector<Profile> P;

            // Healing: only ever the player's SELECTED friendly target, and sized to what that target needs. Three health bands (config numbers):
            //   emergency  = below AutoCast.Heal.EmergencyPct   fastest big heal, shield, instant "save" buttons
            //   big        = below AutoCast.Heal.BigPct         the large efficient heals
            //   topUp      = below AutoCast.Heal.TopUpPct       HoTs and small heals; at or above it NOTHING is cast (no overhealing a full target)
            Condition const emergency = cfgc(C::TargetHpBelowPct, CN_HEAL_EMERGENCY_PCT);
            Condition const big       = cfgc(C::TargetHpBelowPct, CN_HEAL_BIG_PCT);
            Condition const topUp     = cfgc(C::TargetHpBelowPct, CN_HEAL_TOPUP_PCT);

            // Rage: the REACTIVE / PROC attacks come first and rage is kept for them (Victory Rush after a kill, Overpower after the target dodges, Revenge after you
            // dodge / parry / block, Slam on Bloodsurge, Execute on Sudden Death). The dump (Heroic Strike) fires only with a ton of rage, never while another
            // next-swing ability is waiting; generators (Bloodrage) only when starved.
            Condition const rageDump    = cfgc(C::PowerAtLeast, CN_RAGE_DUMP);            // warrior: only with "a ton" of rage
            Condition const rageDumpBear= cfgc(C::PowerAtLeast, CN_RAGE_DUMP_BEAR);
            Condition const rageStarved = cfgc(C::PowerBelow, CN_RAGE_STARVED);
            Condition const noQueued    = cond(C::NoMeleeSpellQueued);

            // ================================================================ WARRIOR: by STANCE (0 Battle, 1 Berserker, 2 Defensive). AutoCast never changes stance.
            P.push_back({ CLASS_WARRIOR, 0, "Warrior / Battle Stance", true,
              {
                  { W_SHIELD_BASH,    Aim::Victim, { cond(C::TargetCasting) },                              "Shield Bash (12 s cooldown): interrupts a target that is casting (needs a shield: skipped without one)" },
                  { W_SPELL_REFLECTION, Aim::Self, { cond(C::TargetCasting) },                              "Spell Reflection (10 s cooldown) while the target is casting and the interrupt is not ready (needs a shield)" },
                  { W_VICTORY_RUSH,   Aim::Victim, {},                                                      "Victory Rush (reactive: only right after you killed something)" },
                  { W_BLOODRAGE,      Aim::Self,   { rageStarved },                                         "Bloodrage when rage is almost empty" },
                  { W_BERSERKER_RAGE, Aim::Self,   { rageStarved },                                         "Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready (skipped where the stance does not allow it)" },
                  { W_BATTLE_SHOUT,   Aim::Self,   { cond(C::SelfAuraRemainingBelowMs, W_BATTLE_SHOUT, 3000) }, "keep Battle Shout up" },
                  { W_SWEEPING_STRIKES, Aim::Self, { cond(C::EnemiesNearTargetAtLeast, 0, 2) },             "Sweeping Strikes (30 s cooldown) when 2 or more enemies are in front of you" },
                  { W_SUNDER_ARMOR,   Aim::Victim, { cond(C::TargetAuraStacksBelowMine, A_SUNDER_ARMOR_DEBUFF, 5) }, "Sunder Armor: build to 5 stacks" },
                  { W_SUNDER_ARMOR,   Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, A_SUNDER_ARMOR_DEBUFF, 4000) }, "Sunder Armor: refresh before the stacks fall off" },
                  { W_OVERPOWER,      Aim::Victim, {},                                                      "Overpower (reactive: only right after the target dodged)" },
                  { W_EXECUTE,        Aim::Victim, { cond(C::SelfAuraPresent, A_SUDDEN_DEATH) },            "Execute on a Sudden Death proc (works above 20% health)" },
                  { W_REND,           Aim::Victim, { cond(C::TargetAuraMissingMine, W_REND) },              "keep Rend up" },
                  { W_MORTAL_STRIKE,  Aim::Victim, {},                                                      "Mortal Strike" },
                  { W_EXECUTE,        Aim::Victim, { cond(C::TargetHpBelowPct, 0, 20) },                    "Execute (target under 20% health)" },
                  { W_SLAM,           Aim::Victim, { cond(C::PowerAtLeast, 0, 45) },                        "Slam, only with rage to spare (45 = Mortal Strike 30 + Slam 15)" },
                  { W_CLEAVE,         Aim::Victim, { cond(C::EnemiesNearTargetAtLeast, 0, 2), rageDump, noQueued }, "Cleave instead of Heroic Strike: 2 or more enemies in front of you, only with a ton of rage" },
                  { W_HEROIC_STRIKE,  Aim::Victim, { rageDump, noQueued },                                  "Heroic Strike: only with a ton of rage" },
              } });
            P.push_back({ CLASS_WARRIOR, 1, "Warrior / Berserker Stance", true,
              {
                  { W_PUMMEL,         Aim::Victim, { cond(C::TargetCasting) },                              "Pummel (10 s cooldown): interrupts a target that is casting" },
                  { W_VICTORY_RUSH,   Aim::Victim, {},                                                      "Victory Rush (reactive: only right after you killed something)" },
                  { W_BLOODRAGE,      Aim::Self,   { rageStarved },                                         "Bloodrage when rage is almost empty" },
                  { W_BERSERKER_RAGE, Aim::Self,   { rageStarved },                                         "Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready" },
                  { W_BATTLE_SHOUT,   Aim::Self,   { cond(C::SelfAuraRemainingBelowMs, W_BATTLE_SHOUT, 3000) }, "keep Battle Shout up" },
                  { W_SUNDER_ARMOR,   Aim::Victim, { cond(C::TargetAuraStacksBelowMine, A_SUNDER_ARMOR_DEBUFF, 5) }, "Sunder Armor: build to 5 stacks" },
                  { W_SUNDER_ARMOR,   Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, A_SUNDER_ARMOR_DEBUFF, 4000) }, "Sunder Armor: refresh before the stacks fall off" },
                  { W_BLOODTHIRST,    Aim::Victim, {},                                                      "Bloodthirst" },
                  { W_WHIRLWIND,      Aim::Victim, {},                                                      "Whirlwind" },
                  { W_SLAM,           Aim::Victim, { cond(C::SelfAuraPresent, A_BLOODSURGE) },              "Slam on a Bloodsurge proc" },
                  { W_EXECUTE,        Aim::Victim, { cond(C::TargetHpBelowPct, 0, 20) },                    "Execute (target under 20% health)" },
                  { W_CLEAVE,         Aim::Victim, { cond(C::EnemiesNearTargetAtLeast, 0, 2), rageDump, noQueued }, "Cleave instead of Heroic Strike: 2 or more enemies in front of you, only with a ton of rage" },
                  { W_HEROIC_STRIKE,  Aim::Victim, { rageDump, noQueued },                                  "Heroic Strike: only with a ton of rage" },
              } });
            P.push_back({ CLASS_WARRIOR, 2, "Warrior / Defensive Stance", true,
              {
                  { W_SHIELD_BASH,    Aim::Victim, { cond(C::TargetCasting) },                              "Shield Bash (12 s cooldown): interrupts a target that is casting" },
                  { W_SPELL_REFLECTION, Aim::Self, { cond(C::TargetCasting) },                              "Spell Reflection (10 s cooldown) while the target is casting and the interrupt is not ready" },
                  { W_VICTORY_RUSH,   Aim::Victim, {},                                                      "Victory Rush (reactive: only right after you killed something)" },
                  { W_BLOODRAGE,      Aim::Self,   { rageStarved },                                         "Bloodrage when rage is almost empty (threat needs rage)" },
                  { W_BERSERKER_RAGE, Aim::Self,   { rageStarved },                                         "Berserker Rage (30 s cooldown) when rage is almost empty and Bloodrage is not ready (skipped where the stance does not allow it)" },
                  { W_REVENGE,        Aim::Victim, {},                                                      "Revenge (reactive: only right after you dodged / parried / blocked)" },
                  { W_SHIELD_SLAM,    Aim::Victim, {},                                                      "Shield Slam" },
                  { W_THUNDER_CLAP,   Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, W_THUNDER_CLAP, 2000) }, "keep Thunder Clap up" },
                  { W_DEMO_SHOUT,     Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, A_DEMO_SHOUT_DEBUFF, 2000) }, "keep Demoralizing Shout up" },
                  { W_COMMANDING_SHOUT, Aim::Self, { cond(C::SelfAuraRemainingBelowMs, W_COMMANDING_SHOUT, 3000) }, "keep Commanding Shout up" },
                  { W_SHIELD_BLOCK,   Aim::Self,   {},                                                      "Shield Block on its 60 s cooldown (more blocks: Revenge and block damage)" },
                  { W_HEROIC_THROW,   Aim::Victim, { cond(C::OutOfMeleeRange) },                            "Heroic Throw (60 s cooldown) at a target out of melee reach" },
                  { W_DEVASTATE,      Aim::Victim, {},                                                      "Devastate (talent: also builds Sunder Armor)" },
                  { W_SUNDER_ARMOR,   Aim::Victim, { cond(C::SpellUnknown, W_DEVASTATE), cond(C::TargetAuraStacksBelowMine, A_SUNDER_ARMOR_DEBUFF, 5) }, "Sunder Armor to 5 stacks (only without Devastate)" },
                  { W_CLEAVE,         Aim::Victim, { cond(C::EnemiesNearTargetAtLeast, 0, 2), rageDump, noQueued }, "Cleave instead of Heroic Strike: 2 or more enemies in front of you, threat dump, only with a ton of rage" },
                  { W_HEROIC_STRIKE,  Aim::Victim, { rageDump, noQueued },                                  "Heroic Strike: threat dump, only with a ton of rage" },
              } });

            // ================================================================ DRUID: by FORM, and in no form by what is SELECTED (enemy -> Balance, friend -> Restoration)
            // Feral: ONE profile that owns shapeshifting (config switches, see AutoCast.conf.dist) and then plays Cat or Bear.
            Acts feralShift =
            {
                { D_BARKSKIN,       Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_BARKSKIN_PCT) },            "Barkskin when your health is low (works in any form)" },
                { D_NATURES_GRASP,  Aim::Self,   { cond(C::SelfAuraMissing, D_NATURES_GRASP) },                    "Nature's Grasp on yourself whenever it is missing (works in any form)" },
                // Predatory Swiftness proc: leave the form, instant Healing Touch on yourself (the "Predatory Strikes" macro)
                { D_HEALING_TOUCH, Aim::Self, { on(CF_DRUID_PREDATORY_HEAL), cond(C::SelfAuraPresent, A_PREDATORY_SWIFTNESS),
                                                cfgc(C::SelfHpBelowPct, CN_PRED_HEAL_BELOW_PCT) }, "Predatory Swiftness self-heal", true },
                // bearweave (Cat <-> Bear by energy / rage; the NoShift macro numbers, config-tunable) is NOT a row here: it is its own block in Engine.cpp,
                // written like SnareShift
                { D_CAT_FORM,       Aim::Self, { on(CF_DRUID_AUTOSHIFT), cond(C::NoForm), off(CF_DRUID_PREFER_BEAR) },  "enter Cat Form" },
                { D_DIRE_BEAR_FORM, Aim::Self, { on(CF_DRUID_AUTOSHIFT), cond(C::NoForm), on(CF_DRUID_PREFER_BEAR) },   "enter Bear Form" },
            };
            Acts feralCat = gate(cond(C::InCatForm),
            {
                { D_TIGERS_FURY,    Aim::Self,   { cond(C::PowerBelow, 0, 40) },                          "Tiger's Fury when energy is low" },
                { D_FAERIE_FIRE_FERAL, Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE_FERAL, 0), cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE, 0) }, "Faerie Fire (Feral) ONLY when the target has neither Faerie Fire" },
                { D_SAVAGE_ROAR,    Aim::Self,   { cond(C::ComboPointsAtLeast, 0, 1), cond(C::SelfAuraRemainingBelowMs, D_SAVAGE_ROAR, 2000) }, "keep Savage Roar" },
                { D_SWIPE_CAT,      Aim::Self,   { cfgc(C::EnemiesNearTargetAtLeast, CN_AOE_MIN_ENEMIES) }, "AoE: Swipe (Cat) when enough enemies are in front of you" },
                { D_RIP,            Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 5), cond(C::TargetAuraMissingMine, D_RIP) }, "Rip at 5 CP" },
                { D_FEROCIOUS_BITE, Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 5), cond(C::PowerBelow, 0, 67),
                                                   cond(C::TargetAuraRemainingAtLeastMineMs, D_RIP, 4000),
                                                   cond(C::SelfAuraRemainingAtLeastMs, D_SAVAGE_ROAR, 4000) }, "Bite when Rip and Roar are safe" },
                { D_MANGLE_CAT,     Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, D_MANGLE_CAT, 1000) }, "keep the Mangle debuff" },
                { D_RAKE,           Aim::Victim, { cond(C::TargetAuraMissingMine, D_RAKE) },              "Rake" },
                { D_SHRED,          Aim::Victim, {},                                                      "Shred (core rejects it when not behind)" },
                { D_MANGLE_CAT,     Aim::Victim, {},                                                      "Mangle when Shred is not possible" },
            });
            // Bear: with enough enemies in front of you (AutoCast.Aoe.MinEnemies, default 4) it is ONLY Swipe, Swipe, Swipe (plus Maul first: it has no global cooldown and, once queued, is skipped so Swipe follows on the next tick): Lacerate, Mangle and the rest wait until fewer enemies are close, then the single-target list below takes over. Rage is spent as it comes in (BearDumpAbove, default 0).
            // (Demoralizing Roar is the exception: it stays in force in Swipe mode, it hits every enemy in range and costs one GCD only when it has run out.)
            Acts feralBearAoe = gate(cond(C::InBearForm),
            {
                { D_BASH,           Aim::Victim, { cond(C::TargetCasting) },                              "Bash (60 s cooldown): stuns a target that is casting a spell" },
                { D_MAUL,           Aim::Victim, { rageDumpBear, noQueued },                              "Maul first (also in Swipe mode): it is a next-swing ability with no global cooldown, and once it is queued this row is skipped and Swipe goes out on the next tick" },
                { D_ENRAGE,         Aim::Self,   { rageStarved },                                         "Enrage: the bear's Bloodrage, when rage is almost empty (also in Swipe mode)" },
                { D_DEMO_ROAR,      Aim::Self,   { cond(C::TargetAuraRemainingBelowAnyMs, D_DEMO_ROAR, 1500) }, "Demoralizing Roar upkeep (also in Swipe mode)" },
                { D_SWIPE_BEAR,     Aim::Self,   { cfgc(C::EnemiesNearTargetAtLeast, CN_AOE_MIN_ENEMIES) }, "AoE: Swipe, Swipe, Swipe while enough enemies are in front of you" },
            });
            Acts feralBear = gate(cond(C::InBearForm), gate(cfgc(C::EnemiesNearTargetBelow, CN_AOE_MIN_ENEMIES),
            {
                { D_FAERIE_FIRE_FERAL, Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE_FERAL, 0), cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE, 0) }, "Faerie Fire (Feral) ONLY when the target has neither Faerie Fire" },
                { D_LACERATE,       Aim::Victim, { cond(C::TargetAuraStacksAtLeastMine, D_LACERATE, 5), cond(C::TargetAuraRemainingBelowMs, D_LACERATE, 3000) }, "keep 5-stack Lacerate up (refresh before it falls off)" },
                { D_MANGLE_BEAR,    Aim::Victim, {},                                                      "Mangle (Bear)" },
                { D_LACERATE,       Aim::Victim, { cond(C::TargetAuraStacksBelowMine, D_LACERATE, 5) },   "build Lacerate stacks" },
                { D_LACERATE,       Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, D_LACERATE, 3000) }, "keep Lacerate up at any stack count" },
                { D_SWIPE_BEAR,     Aim::Self,   { rageDumpBear },                                        "Swipe: filler, spends the rage as it comes in" },
                { D_MAUL,           Aim::Victim, { rageDumpBear, noQueued },                              "Maul: spends the rage as it comes in" },
            }));
            P.push_back({ CLASS_DRUID, 1, "Druid / Cat Form + Bear Form", true, join({ feralShift, feralCat, feralBearAoe, feralBear }) });

            P.push_back({ CLASS_DRUID, 0, "Moonkin Form (or no form with an enemy selected)", false,
              {
                  { D_BARKSKIN,       Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_BARKSKIN_PCT) },            "Barkskin when your health is low (works in any form)" },
                  { D_NATURES_GRASP,  Aim::Self,   { cond(C::SelfAuraMissing, D_NATURES_GRASP) },                    "Nature's Grasp on yourself whenever it is missing (works in any form)" },
                  { D_FAERIE_FIRE,    Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE, 0), cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE_FERAL, 0) }, "Faerie Fire ONLY when the target has neither Faerie Fire" },
                  { D_INSECT_SWARM,   Aim::Victim, { cond(C::TargetAuraMissingMine, D_INSECT_SWARM) },      "Insect Swarm" },
                  { D_MOONFIRE,       Aim::Victim, { cond(C::SpellUnknown, D_STARFIRE), cond(C::TargetAuraMissingMine, D_MOONFIRE) }, "Moonfire (low level: before Starfire is learned)" },
                  { D_STARFIRE,       Aim::Victim, { cond(C::SelfAuraPresent, A_ECLIPSE_LUNAR) },           "Starfire in Lunar Eclipse" },
                  { D_WRATH,          Aim::Victim, { cond(C::SelfAuraPresent, A_ECLIPSE_SOLAR) },           "Wrath in Solar Eclipse" },
                  { D_WRATH,          Aim::Victim, {},                                                      "Wrath filler" },
              } });
            // Healing: with a FRIENDLY target selected (no form, or Tree of Life); an enemy selected in Tree of Life plays the same damage list as before.
            P.push_back({ CLASS_DRUID, 2, "Tree of Life (or no form with a friend selected)", false,
              {
                  { D_BARKSKIN,       Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_BARKSKIN_PCT) },            "Barkskin when your health is low (works in any form)" },
                  { D_NATURES_GRASP,  Aim::Self,   { cond(C::SelfAuraMissing, D_NATURES_GRASP) },                    "Nature's Grasp on yourself whenever it is missing (works in any form)" },
                  { D_FAERIE_FIRE,    Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE, 0), cond(C::TargetAuraRemainingBelowAnyMs, D_FAERIE_FIRE_FERAL, 0) }, "Faerie Fire ONLY when the target has neither Faerie Fire" },
                  { D_MOONFIRE,       Aim::Victim, { cond(C::TargetAuraMissingMine, D_MOONFIRE) },          "Moonfire" },
                  { D_INSECT_SWARM,   Aim::Victim, { cond(C::TargetAuraMissingMine, D_INSECT_SWARM) },      "Insect Swarm" },
                  { D_WRATH,          Aim::Victim, {},                                                      "Wrath filler" },
              },
              {
                  { D_BARKSKIN,       Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_BARKSKIN_PCT) },            "Barkskin when your health is low (works in any form)" },
                  { D_NATURES_GRASP,  Aim::Self,   { cond(C::SelfAuraMissing, D_NATURES_GRASP) },                    "Nature's Grasp on yourself whenever it is missing (works in any form)" },
                  { D_WILD_GROWTH,    Aim::Victim, { on(CF_HEAL_AOE_PULSE) },                               "pulse Wild Growth (on cooldown, whatever the selected friend's health)" },
                  { D_SWIFTMEND,      Aim::Victim, { on(CF_HEAL_SINGLE), emergency },                       "Swiftmend (needs a Rejuvenation / Regrowth on them)" },
                  { D_REGROWTH,       Aim::Victim, { on(CF_HEAL_SINGLE), emergency, cond(C::TargetAuraMissingMine, D_REGROWTH) }, "Regrowth: fast heal + HoT" },
                  { D_HEALING_TOUCH,  Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Healing Touch: big heal" },
                  { D_NOURISH,        Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraRemainingAtLeastMineMs, D_REJUVENATION, 1) }, "Nourish (boosted by your Rejuvenation)" },
                  { D_LIFEBLOOM,      Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraStacksBelowMine, D_LIFEBLOOM, 3) }, "Lifebloom: build to 3 stacks" },
                  { D_LIFEBLOOM,      Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraRemainingBelowMs, D_LIFEBLOOM, 1500) }, "Lifebloom: refresh before it blooms" },
                  { D_REJUVENATION,   Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraMissingMine, D_REJUVENATION) }, "Rejuvenation" },
              } });

            // ================================================================ HUNTER: one list; distance picks melee or ranged buttons
            // Auto Shot first, Hunter's Mark kept up, then melee reach (Mongoose Bite / Raptor Strike), then the ranged shots in the order of the three trees.
            // Ranged shots cannot be cast inside the dead zone, and the melee buttons only work in reach: the cast check sorts that out silently.
            P.push_back({ CLASS_HUNTER, 0, "Hunter / any spec (melee reach and ranged)", false,
              {
                  { H_AUTO_SHOT,      Aim::Victim, { cond(C::AutoShotIdle), cond(C::OutOfMeleeRange) },     "keep Auto Shot running (out of melee reach)" },
                  { H_HUNTERS_MARK,   Aim::Victim, { cond(C::TargetAuraRemainingBelowAnyMs, H_HUNTERS_MARK, 1500) }, "keep Hunter's Mark on the target" },
                  { H_MONGOOSE_BITE,  Aim::Victim, { cond(C::InMeleeRange) },                               "Mongoose Bite (the core only allows it right after a dodge)" },
                  { H_RAPTOR_STRIKE,  Aim::Victim, { cond(C::InMeleeRange), noQueued },                     "Raptor Strike (next swing)" },
                  { H_KILL_SHOT,      Aim::Victim, {},                                                      "Kill Shot (core limits it to <20% hp)" },
                  { H_EXPLOSIVE_SHOT, Aim::Victim, { cond(C::TargetAuraMissingMine, H_EXPLOSIVE_SHOT) },    "Explosive Shot when its DoT is down (Survival)" },
                  { H_SERPENT_STING,  Aim::Victim, { cond(C::TargetAuraMissingMine, H_SERPENT_STING) },     "Serpent Sting" },
                  { H_BLACK_ARROW,    Aim::Victim, {},                                                      "Black Arrow (Survival)" },
                  { H_CHIMERA_SHOT,   Aim::Victim, {},                                                      "Chimera Shot (Marksmanship)" },
                  { H_SILENCING_SHOT, Aim::Victim, {},                                                      "Silencing Shot (Marksmanship: the sim uses it on cooldown)" },
                  { H_AIMED_SHOT,     Aim::Victim, {},                                                      "Aimed Shot" },
                  { H_MULTI_SHOT,     Aim::Victim, {},                                                      "Multi-Shot" },
                  { H_ARCANE_SHOT,    Aim::Victim, {},                                                      "Arcane Shot" },
                  { H_STEADY_SHOT,    Aim::Victim, {},                                                      "Steady Shot" },
              } });

            // ================================================================ MAGE: the talent tree is the tiebreaker (every mage knows Fireball, Frostbolt and Arcane Blast).
            // (Evocation, a 4 minute cooldown, is not cast: see the big-cooldown tables.)
            P.push_back({ CLASS_MAGE, 0, "Mage / Arcane tree", false,
              {
                  { M_COUNTERSPELL,   Aim::Victim, { cond(C::TargetCasting) },                              "Counterspell (24 s cooldown): interrupts a target that is casting" },
                  { M_ARCANE_BLAST,   Aim::Victim, { cond(C::SelfAuraStacksBelow, A_ARCANE_BLAST_STACK, 4) }, "build Arcane Blast stacks" },
                  { M_ARCANE_MISSILES,Aim::Victim, { cond(C::SelfAuraPresent, A_MISSILE_BARRAGE) },          "Missiles on Missile Barrage" },
                  { M_ARCANE_BLAST,   Aim::Victim, { cond(C::PowerPctAtLeast, 0, 26) },                     "Arcane Blast while mana lasts" },
                  { M_ARCANE_MISSILES,Aim::Victim, {},                                                      "Missiles when low on mana" },
              } });
            // Fire: Scorch keeps Improved Scorch up (5 stacks, refreshed under 5 s) ONLY for a mage who knows the talent, otherwise it would spam Scorch for nothing.
            P.push_back({ CLASS_MAGE, 1, "Mage / Fire tree", false,
              {
                  { M_COUNTERSPELL,   Aim::Victim, { cond(C::TargetCasting) },                              "Counterspell (24 s cooldown): interrupts a target that is casting" },
                  { M_PYROBLAST,      Aim::Victim, { cond(C::SelfAuraPresent, A_HOT_STREAK) },              "Pyroblast on Hot Streak" },
                  { M_SCORCH,         Aim::Victim, { cond(C::SpellKnown, T_IMPROVED_SCORCH), cond(C::TargetAuraRemainingBelowAnyMs, A_IMPROVED_SCORCH, 5000) }, "Scorch: Improved Scorch debuff missing or about to run out (only with the talent)" },
                  { M_SCORCH,         Aim::Victim, { cond(C::SpellKnown, T_IMPROVED_SCORCH), cond(C::TargetAuraRemainingAtLeastMineMs, A_IMPROVED_SCORCH, 1), cond(C::TargetAuraStacksBelowMine, A_IMPROVED_SCORCH, 5) }, "Scorch: build my Improved Scorch to 5 stacks (only with the talent)" },
                  { M_LIVING_BOMB,    Aim::Victim, { cond(C::TargetAuraMissingMine, M_LIVING_BOMB) },       "Living Bomb" },
                  { M_FIRE_BLAST,     Aim::Victim, {},                                                      "Fire Blast (8 s cooldown, instant) whenever it is ready" },
                  { M_FIREBALL,       Aim::Victim, {},                                                      "Fireball" },
              } });
            P.push_back({ CLASS_MAGE, 2, "Mage / Frost tree", false,
              {
                  { M_COUNTERSPELL,   Aim::Victim, { cond(C::TargetCasting) },                              "Counterspell (24 s cooldown): interrupts a target that is casting" },
                  { M_DEEP_FREEZE,    Aim::Victim, { cond(C::SelfAuraPresent, A_FINGERS_OF_FROST) },        "Deep Freeze on Fingers of Frost" },
                  { M_FROSTFIRE_BOLT, Aim::Victim, { cond(C::SelfAuraPresent, A_BRAIN_FREEZE) },            "Frostfire Bolt on Brain Freeze" },
                  { M_FROSTBOLT,      Aim::Victim, {},                                                      "Frostbolt" },
              } });

            // ================================================================ DEATH KNIGHT: one list, talent buttons sort themselves out. Runes are checked by the core's cast validation.
            P.push_back({ CLASS_DEATH_KNIGHT, 0, "Death Knight / any spec", true,
              {
                  { K_ICY_TOUCH,      Aim::Victim, { cond(C::TargetAuraMissingMine, A_FROST_FEVER) },       "keep Frost Fever up" },
                  { K_PLAGUE_STRIKE,  Aim::Victim, { cond(C::TargetAuraMissingMine, A_BLOOD_PLAGUE) },      "keep Blood Plague up" },
                  { K_PESTILENCE,     Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, A_FROST_FEVER, 4000), cond(C::TargetAuraRemainingAtLeastMineMs, A_BLOOD_PLAGUE, 1) }, "Pestilence: refresh the diseases" },
                  { K_PESTILENCE,     Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, A_BLOOD_PLAGUE, 4000), cond(C::TargetAuraRemainingAtLeastMineMs, A_FROST_FEVER, 1) }, "Pestilence: refresh the diseases" },
                  { K_UNBREAKABLE_ARMOR, Aim::Self, { cond(C::SelfAuraMissing, K_UNBREAKABLE_ARMOR) },     "Unbreakable Armor on its 60 s cooldown (Frost)" },
                  { K_BONE_SHIELD,    Aim::Self,   { cond(C::SelfAuraMissing, K_BONE_SHIELD) },             "Bone Shield (60 s cooldown) whenever it is down (Blood / Unholy)" },
                  { K_RUNE_TAP,       Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_DK_DEF_PCT) },              "Rune Tap (60 s cooldown) when your health is low (Blood)" },
                  { K_VAMPIRIC_BLOOD, Aim::Self,   { cfgc(C::SelfHpBelowPct, CN_DK_DEF_PCT) },              "Vampiric Blood (60 s cooldown) when your health is low (Blood)" },
                  { K_FROST_STRIKE,   Aim::Victim, { cond(C::PowerAtLeast, 0, 100), cond(C::TargetAuraRemainingAtLeastMineMs, A_FROST_FEVER, 3000) }, "Frost Strike: runic power dump at the cap (Frost)" },
                  { K_HOWLING_BLAST,  Aim::Victim, { cond(C::SelfAuraPresent, A_FREEZING_FOG) },            "Howling Blast on Freezing Fog (Frost)" },
                  { K_OBLITERATE,     Aim::Victim, { cond(C::TargetAuraRemainingAtLeastMineMs, A_FROST_FEVER, 1500) }, "Obliterate (Frost)" },
                  { K_SCOURGE_STRIKE, Aim::Victim, {},                                                      "Scourge Strike (Unholy)" },
                  { K_HEART_STRIKE,   Aim::Victim, {},                                                      "Heart Strike (Blood)" },
                  { K_DEATH_STRIKE,   Aim::Victim, {},                                                      "Death Strike" },
                  { K_BLOOD_STRIKE,   Aim::Victim, {},                                                      "Blood Strike" },
                  { K_FROST_STRIKE,   Aim::Victim, { cond(C::TargetAuraRemainingAtLeastMineMs, A_FROST_FEVER, 3000) }, "Frost Strike filler (Frost)" },
                  { K_DEATH_COIL,     Aim::Victim, { cond(C::SpellUnknown, K_FROST_STRIKE), cond(C::PowerAtLeast, 0, 40) }, "Death Coil: runic power spender (anyone without Frost Strike)" },
                  { K_HORN_OF_WINTER, Aim::Self,   { cond(C::SelfAuraMissing, K_HORN_OF_WINTER) },          "keep Horn of Winter" },
              } });

            // ================================================================ ROGUE: one list. Mutilate needs two daggers and Backstab one, Envenom is an Assassination talent,
            // Hemorrhage a Subtlety talent: what you cannot cast is skipped.
            P.push_back({ CLASS_ROGUE, 0, "Rogue / any spec", true,
              {
                  { R_SLICE_AND_DICE, Aim::Self,   { cond(C::ComboPointsAtLeast, 0, 1), cond(C::SelfAuraRemainingBelowMs, R_SLICE_AND_DICE, 1000) }, "keep Slice and Dice up" },
                  { R_ENVENOM,        Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 4), cond(C::SelfAuraMissing, R_ENVENOM) }, "Envenom, buff down (Assassination)" },
                  { R_ENVENOM,        Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 4), cond(C::PowerAtLeast, 0, 85) },        "Envenom, energy capped (Assassination)" },
                  { R_RUPTURE,        Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 5), cond(C::TargetAuraMissingMine, R_RUPTURE),
                                                     cond(C::SelfAuraRemainingAtLeastMs, R_SLICE_AND_DICE, 4000) }, "keep Rupture up at 5 points" },
                  { R_EVISCERATE,     Aim::Victim, { cond(C::ComboPointsAtLeast, 0, 5), cond(C::SelfAuraRemainingAtLeastMs, R_SLICE_AND_DICE, 4000) }, "Eviscerate at 5 points" },
                  { R_MUTILATE,       Aim::Victim, { cond(C::ComboPointsBelow, 0, 4) },                     "Mutilate (Assassination, two daggers)" },
                  { R_BACKSTAB,       Aim::Victim, { cond(C::ComboPointsBelow, 0, 5) },                     "Backstab (dagger, from behind)" },
                  { R_HEMORRHAGE,     Aim::Victim, { cond(C::ComboPointsBelow, 0, 5) },                     "Hemorrhage (Subtlety, from the front)" },
                  { R_SINISTER_STRIKE,Aim::Victim, { cond(C::ComboPointsBelow, 0, 5) },                     "Sinister Strike" },
              } });

            // ================================================================ PALADIN: one list, seals / auras stay the player's job. The melee swing starts only in melee reach.
            P.push_back({ CLASS_PALADIN, 0, "Paladin / any spec", true,
              {
                  { P_HAMMER_OF_JUSTICE, Aim::Victim, { cond(C::TargetCasting) },                           "Hammer of Justice (60 s cooldown): stuns a target that is casting a spell" },
                  { P_HOLY_SHIELD,    Aim::Self,   {},                                                      "Holy Shield (Protection)" },
                  { P_SHIELD_OF_RIGHTEOUSNESS, Aim::Victim, {},                                             "Shield of Righteousness (needs a shield)" },
                  { P_HAMMER_OF_THE_RIGHTEOUS, Aim::Victim, {},                                             "Hammer of the Righteous (Protection)" },
                  { P_HAMMER_OF_WRATH,Aim::Victim, {},                                                      "Hammer of Wrath (core limits it to <20% hp)" },
                  { P_JUDGEMENT_OF_WISDOM, Aim::Victim, {},                                                 "Judgement (needs a seal up)" },
                  { P_CRUSADER_STRIKE,Aim::Victim, {},                                                      "Crusader Strike (Retribution)" },
                  { P_DIVINE_STORM,   Aim::Victim, {},                                                      "Divine Storm (Retribution)" },
                  { P_EXORCISM,       Aim::Victim, { cond(C::SelfAuraPresent, A_ART_OF_WAR) },              "Exorcism on an Art of War proc (talent rank 1)" },
                  { P_EXORCISM,       Aim::Victim, { cond(C::SelfAuraPresent, A_ART_OF_WAR_2) },            "Exorcism on an Art of War proc (talent rank 2)" },
                  { P_HOLY_SHOCK,     Aim::Victim, {},                                                      "Holy Shock (damages an enemy; Holy)" },
                  { P_CONSECRATION,   Aim::Self,   {},                                                      "Consecration" },
              },
              {
                  { P_LAY_ON_HANDS,   Aim::Victim, { on(CF_HEAL_SINGLE), cond(C::TargetHpBelowPct, 0, 15) }, "Lay on Hands: last resort (the core refuses it under Forbearance)" },
                  { P_HOLY_SHOCK,     Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Holy Shock: instant heal (own cooldown)" },
                  { P_FLASH_OF_LIGHT, Aim::Victim, { on(CF_HEAL_SINGLE), emergency },                       "Flash of Light: fast save" },
                  { P_HOLY_LIGHT,     Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Holy Light: big heal" },
                  { P_BEACON_OF_LIGHT,Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraMissingMine, P_BEACON_OF_LIGHT) }, "Beacon of Light on the one you are healing" },
                  { P_FLASH_OF_LIGHT, Aim::Victim, { on(CF_HEAL_SINGLE), topUp },                           "Flash of Light: small top-up" },
              } });

            // ================================================================ PRIEST: Shadowform -> the Shadow list; otherwise ONE damage + healing list for Discipline and Holy
            P.push_back({ CLASS_PRIEST, 0, "Priest / no form (damage on enemies, heals on friends)", false,
              {
                  { PR_SILENCE,        Aim::Victim, { cond(C::TargetCasting) },                              "Silence (45 s cooldown, Shadow talent: skipped without it): stops a target that is casting" },
                  { PR_SW_PAIN,       Aim::Victim, { cond(C::TargetAuraMissingMine, PR_SW_PAIN) },          "Shadow Word: Pain" },
                  { PR_HOLY_FIRE,     Aim::Victim, { cond(C::TargetAuraMissingMine, PR_HOLY_FIRE) },        "Holy Fire" },
                  { PR_PENANCE,       Aim::Victim, {},                                                      "Penance (Discipline)" },
                  { PR_MIND_BLAST,    Aim::Victim, {},                                                      "Mind Blast" },
                  { PR_SMITE,         Aim::Victim, {},                                                      "Smite filler" },
              },
              {
                  { PR_CIRCLE_OF_HEALING, Aim::Victim, { on(CF_HEAL_AOE_PULSE) },                           "pulse Circle of Healing (Holy; on cooldown, whatever the selected friend's health)" },
                  { PR_PRAYER_OF_HEALING, Aim::Victim, { on(CF_HEAL_AOE_PULSE) },                             "pulse Prayer of Healing (on cooldown / mana, whatever the selected friend's health)" },
                  { PR_POWER_WORD_SHIELD, Aim::Victim, { on(CF_HEAL_SINGLE), big, cond(C::TargetAuraRemainingBelowAnyMs, A_WEAKENED_SOUL, 500) }, "Power Word: Shield (not while Weakened Soul)" },
                  { PR_PENANCE,       Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Penance on a friend heals (Discipline)" },
                  { PR_FLASH_HEAL,    Aim::Victim, { on(CF_HEAL_SINGLE), emergency },                       "Flash Heal: fast save" },
                  { PR_GREATER_HEAL,  Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Greater Heal: big efficient heal" },
                  { PR_PRAYER_OF_MENDING, Aim::Victim, { on(CF_HEAL_SINGLE), topUp },                       "Prayer of Mending (own cooldown)" },
                  { PR_RENEW,         Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraMissingMine, PR_RENEW) }, "Renew" },
                  { PR_FLASH_HEAL,    Aim::Victim, { on(CF_HEAL_SINGLE), topUp },                           "Flash Heal: small top-up" },
              } });
            P.push_back({ CLASS_PRIEST, 2, "Priest / Shadowform", false,
              {
                  { PR_SILENCE,        Aim::Victim, { cond(C::TargetCasting) },                              "Silence (45 s cooldown, Shadow talent: skipped without it): stops a target that is casting" },
                  { PR_SW_PAIN,       Aim::Victim, { cond(C::TargetAuraMissingMine, PR_SW_PAIN) },          "Shadow Word: Pain" },
                  { PR_VAMPIRIC_TOUCH,Aim::Victim, { cond(C::TargetAuraMissingMine, PR_VAMPIRIC_TOUCH) },   "Vampiric Touch (refreshed before it drops, allowing for its cast time)" },
                  { PR_DEVOURING_PLAGUE, Aim::Victim, { cond(C::TargetAuraMissingMine, PR_DEVOURING_PLAGUE) }, "Devouring Plague" },
                  { PR_MIND_BLAST,    Aim::Victim, {},                                                      "Mind Blast" },
                  { PR_MIND_FLAY,     Aim::Victim, {},                                                      "Mind Flay" },
              } });

            // ================================================================ SHAMAN: one list; talent buttons sort themselves out, distance picks the melee or the ranged filler.
            // Totems are the player's job. (An Elemental shaman standing in melee reach does not Earth Shock: that button is gated on knowing Stormstrike.)
            P.push_back({ CLASS_SHAMAN, 0, "Shaman / any spec (damage on enemies, heals on friends)", true,
              {
                  { S_SHAMANISTIC_RAGE, Aim::Self, { cfgc(C::SelfHpBelowPct, CN_SHAMAN_RAGE_HP_PCT) },           "Shamanistic Rage when your health is low (Enhancement)" },
                  { S_SHAMANISTIC_RAGE, Aim::Self, { cfgc(C::PowerPctBelow, CN_SHAMAN_RAGE_MANA_PCT) },          "Shamanistic Rage when your mana is low (Enhancement)" },
                  { S_FLAME_SHOCK,    Aim::Victim, { cond(C::TargetAuraMissingMine, S_FLAME_SHOCK) },       "keep Flame Shock up" },
                  { S_LAVA_BURST,     Aim::Victim, { cond(C::TargetAuraRemainingAtLeastMineMs, S_FLAME_SHOCK, 2000) }, "Lava Burst while Flame Shock is up (Elemental)" },
                  { S_LIGHTNING_BOLT, Aim::Victim, { cond(C::SelfAuraStacksAtLeast, A_MAELSTROM_WEAPON, 5) }, "Lightning Bolt at 5 Maelstrom stacks (Enhancement)" },
                  { S_STORMSTRIKE,    Aim::Victim, { cond(C::TargetAuraMissingMine, S_STORMSTRIKE) },       "Stormstrike to apply its debuff (Enhancement)" },
                  { S_EARTH_SHOCK,    Aim::Victim, { cond(C::SpellKnown, S_STORMSTRIKE) },                  "Earth Shock (Enhancement)" },
                  { S_STORMSTRIKE,    Aim::Victim, {},                                                      "Stormstrike (Enhancement)" },
                  { S_LAVA_LASH,      Aim::Victim, {},                                                      "Lava Lash (Enhancement)" },
                  { S_LIGHTNING_BOLT, Aim::Victim, { cond(C::SpellUnknown, S_STORMSTRIKE) },                "Lightning Bolt filler (without Stormstrike)" },
                  { S_LIGHTNING_BOLT, Aim::Victim, { cond(C::OutOfMeleeRange) },                            "Lightning Bolt filler when out of melee reach" },
              },
              {
                  { S_SHAMANISTIC_RAGE, Aim::Self, { cfgc(C::SelfHpBelowPct, CN_SHAMAN_RAGE_HP_PCT) },           "Shamanistic Rage when your health is low (Enhancement)" },
                  { S_SHAMANISTIC_RAGE, Aim::Self, { cfgc(C::PowerPctBelow, CN_SHAMAN_RAGE_MANA_PCT) },          "Shamanistic Rage when your mana is low (Enhancement)" },
                  { S_CHAIN_HEAL,     Aim::Victim, { on(CF_HEAL_AOE_PULSE) },                               "pulse Chain Heal (whatever the selected friend's health)" },
                  { S_LESSER_HEALING_WAVE, Aim::Victim, { on(CF_HEAL_SINGLE), emergency },                  "Lesser Healing Wave: fast save" },
                  { S_HEALING_WAVE,   Aim::Victim, { on(CF_HEAL_SINGLE), big },                             "Healing Wave: big heal" },
                  { S_RIPTIDE,        Aim::Victim, { on(CF_HEAL_SINGLE), topUp },                           "Riptide (instant heal + HoT, own cooldown)" },
                  { S_EARTH_SHIELD,   Aim::Victim, { on(CF_HEAL_SINGLE), topUp, cond(C::TargetAuraMissingMine, S_EARTH_SHIELD) }, "Earth Shield" },
                  { S_LESSER_HEALING_WAVE, Aim::Victim, { on(CF_HEAL_SINGLE), topUp },                      "Lesser Healing Wave: small top-up" },
              } });

            // ================================================================ WARLOCK: the talent tree is the tiebreaker (Shadow Bolt and Incinerate are known by everyone).
            // Curses and pets are the player's job: casting a curse here could overwrite the one the player chose (one curse per target).
            P.push_back({ CLASS_WARLOCK, 0, "Warlock / Affliction tree", false,
              {
                  { L_LIFE_TAP,       Aim::Self,   { cond(C::PowerPctBelow, 0, 27) },                       "Life Tap when low on mana" },
                  { L_HAUNT,          Aim::Victim, { cond(C::TargetAuraRemainingBelowMs, L_HAUNT, 3000) },  "Haunt" },
                  { L_CORRUPTION,     Aim::Victim, { cond(C::TargetAuraMissingMine, L_CORRUPTION) },        "Corruption" },
                  { L_UNSTABLE_AFFLICTION, Aim::Victim, { cond(C::TargetAuraMissingMine, L_UNSTABLE_AFFLICTION) }, "Unstable Affliction" },
                  { L_DRAIN_SOUL,     Aim::Victim, { cond(C::TargetHpBelowPct, 0, 25) },                    "Drain Soul in the execute phase" },
                  { L_SHADOW_BOLT,    Aim::Victim, {},                                                      "Shadow Bolt" },
              } });
            P.push_back({ CLASS_WARLOCK, 1, "Warlock / Demonology tree", false,
              {
                  { L_LIFE_TAP,       Aim::Self,   { cond(C::PowerPctBelow, 0, 20) },                       "Life Tap when low on mana" },
                  { L_CORRUPTION,     Aim::Victim, { cond(C::TargetAuraMissingMine, L_CORRUPTION) },        "Corruption" },
                  { L_IMMOLATE,       Aim::Victim, { cond(C::TargetAuraMissingMine, L_IMMOLATE) },          "Immolate" },
                  { L_SOUL_FIRE,      Aim::Victim, { cond(C::SelfAuraPresent, A_DECIMATION) },              "Soul Fire on Decimation" },
                  { L_INCINERATE,     Aim::Victim, { cond(C::SelfAuraPresent, A_MOLTEN_CORE) },             "Incinerate on Molten Core" },
                  { L_SHADOW_BOLT,    Aim::Victim, {},                                                      "Shadow Bolt" },
              } });
            P.push_back({ CLASS_WARLOCK, 2, "Warlock / Destruction tree", false,
              {
                  { L_LIFE_TAP,       Aim::Self,   { cond(C::PowerPctBelow, 0, 20) },                       "Life Tap when low on mana" },
                  { L_IMMOLATE,       Aim::Victim, { cond(C::TargetAuraMissingMine, L_IMMOLATE) },          "Immolate" },
                  { L_CONFLAGRATE,    Aim::Victim, {},                                                      "Conflagrate" },
                  { L_CHAOS_BOLT,     Aim::Victim, {},                                                      "Chaos Bolt" },
                  { L_INCINERATE,     Aim::Victim, {},                                                      "Incinerate" },
              } });

            return P;
        }

        std::vector<Profile> const& All()
        {
            static std::vector<Profile> const profiles = Build();
            return profiles;
        }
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
