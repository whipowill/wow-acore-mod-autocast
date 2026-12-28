// AutoCast: server-side combat rotation for a human player.
// Rules of the design: the module NEVER moves, faces or targets for the player. The player picks the target and
// controls movement; with a hostile target selected, the module decides which spell to cast each global cooldown.
// Toggle with the chat command  .autocast [on|off]   (no argument = show the state), default OFF.
// Auto fishing has its own command  .autofish [on|off], default ON.
// Both switches are remembered per character in the characters DB (table autocast_settings).
#include "AutoCast.h"
#include "Chat.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "Engine.h"
#include "GameTime.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ScriptMgr.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <algorithm>
#include <cctype>
#include <string>

using namespace AutoCast;

namespace
{
    // a std::string, not a char const*: DataMap takes a std::string, so a literal would be copied into a new temporary string on every call (every player, every update)
    std::string const STATE_KEY = "AutoCastState";

    bool ModuleEnabled() { return AC_OPT(bool, "AutoCast.Enable", false); }

    // Which list a player runs is decided by STATE, not by talent spec: class + stance / form + friend or enemy selected (distance is a condition
    // inside the lists). Spells you have not learned are simply skipped, so one list serves every spec. Only mages and warlocks (whose baseline
    // nukes are shared by all trees) still use the talent tree to choose. See docs/rotations/README.md.
    // freshTree = re-read the talents (twice a second and on commands); otherwise the cached tree is used, so the state-dependent choice below can be
    // re-evaluated on every tick for almost nothing.
    void RefreshProfile(Player* p, State& st, bool freshTree = true)
    {
        if (freshTree)
            st.rankCache.clear();                 // known spells / ranks are looked up again
        if (freshTree || st.tree == 255)
            st.tree = DetectTree(p);

        uint8 key = 0;
        switch (p->getClass())
        {
            case CLASS_DRUID:
                // Cat / Bear Form -> Feral lists, Moonkin Form -> Balance, Tree of Life -> Restoration. In no form (or another form): an enemy selected ->
                // the Balance ("moonkin") list, a friendly player selected -> the Restoration (heal) list. (With AutoCast.Druid.AutoShift on, a feral-spec
                // druid out of form keeps the Feral list, whose first rows put it into Cat / Bear Form.)
                switch (p->GetShapeshiftForm())
                {
                    case FORM_CAT: case FORM_BEAR: case FORM_DIREBEAR: key = 1; break;
                    case FORM_MOONKIN:                                 key = 0; break;
                    case FORM_TREE:                                    key = 2; break;
                    default:
                    {
                        Unit* sel = p->GetSelectedUnit();
                        bool const friendlyTarget = sel && !p->IsValidAttackTarget(sel) && p->IsFriendlyTo(sel);
                        if (friendlyTarget && st.tree == 2)      // heal lists only for a Restoration-spec druid (balance / feral never heal)
                            key = 2;
                        else
                            key = (st.tree == 1 && (st.flagOv[CF_DRUID_AUTOSHIFT] >= 0 ? st.flagOv[CF_DRUID_AUTOSHIFT] != 0 : AC_OPT(bool, "AutoCast.Druid.AutoShift", false))) ? 1 : 0;
                        break;
                    }
                }
                break;
            case CLASS_WARRIOR:
                // Battle Stance -> 0, Berserker -> 1, Defensive -> 2 (AutoCast never changes stance); no stance yet (under level 10): Battle's list
                switch (p->GetShapeshiftForm())
                {
                    case FORM_BERSERKERSTANCE: key = 1; break;
                    case FORM_DEFENSIVESTANCE: key = 2; break;
                    default:                   key = 0; break;
                }
                break;
            case CLASS_PRIEST:
                key = p->GetShapeshiftForm() == FORM_SHADOW ? 2 : 0;     // Shadowform -> the Shadow list, otherwise the damage + healing list
                break;
            case CLASS_MAGE:
            case CLASS_WARLOCK:
                key = st.tree == 255 ? 0 : st.tree;                       // the talent tree stays the tiebreaker for these two
                break;
            default:
                key = 0;                                                  // one list per class
                break;
        }
        st.profile = FindProfile(p->getClass(), key);
    }

    // remember both switches for this character (called after every change)
    void SaveSettings(Player* p, State const& st)
    {
        CharacterDatabase.Execute("REPLACE INTO autocast_settings (guid, combat, fish) VALUES ({}, {}, {})",
            p->GetGUID().GetCounter(), st.on ? 1 : 0, st.fishOptOut ? 0 : 1);
    }

    // the druid switches are all kept per character between sessions (table autocast_flags; `default` deletes the row, so the server config applies again)
    bool IsSavedFlag(CfgFlag f)
    {
        return f == CF_DRUID_AUTOSHIFT || f == CF_DRUID_PREFER_BEAR || f == CF_DRUID_BEARWEAVE || f == CF_DRUID_SNARESHIFT || f == CF_DRUID_PREDATORY_HEAL ||
               f == CF_AUTOLOOT || f == CF_AUTOLOOT_GREY || f == CF_AUTOLOOT_TRADE || f == CF_AUTOLOOT_ALL || f == CF_PET;
    }
    void SaveFlag(Player* p, CfgFlag f, int8 ov)
    {
        if (ov < 0)
            CharacterDatabase.Execute("DELETE FROM autocast_flags WHERE guid = {} AND flag = {}", p->GetGUID().GetCounter(), uint32(f));
        else
            CharacterDatabase.Execute("REPLACE INTO autocast_flags (guid, flag, val) VALUES ({}, {}, {})", p->GetGUID().GetCounter(), uint32(f), uint32(ov ? 1 : 0));
    }
}

State* AutoCast::FindState(Player* player) { return player->CustomData.Get<State>(STATE_KEY); }

class AutoCast_PlayerScript : public PlayerScript
{
public:
    AutoCast_PlayerScript() : PlayerScript("AutoCast_PlayerScript") { }

    void OnPlayerLogin(Player* p) override
    {
        State* st = p->CustomData.GetDefault<State>(STATE_KEY);
        // defaults (no saved row): combat rotation OFF (config AutoCast.DefaultOn), auto fishing ON
        st->on = ModuleEnabled() && AC_OPT(bool, "AutoCast.DefaultOn", false);
        st->fishOptOut = false;
        st->accMs = 0;
        RefreshProfile(p, *st);

        // saved choice from an earlier session (answers a moment later, off the world thread)
        ObjectGuid const guid = p->GetGUID();
        if (WorldSession* ses = p->GetSession())
            ses->GetQueryProcessor().AddCallback(CharacterDatabase.AsyncQuery(
                Acore::StringFormat("SELECT combat, fish FROM autocast_settings WHERE guid = {}", guid.GetCounter()))
                .WithCallback([guid](QueryResult result)
                {
                    if (!result)
                        return;
                    Player* player = ObjectAccessor::FindConnectedPlayer(guid);
                    if (!player)
                        return;
                    State* state = player->CustomData.GetDefault<State>(STATE_KEY);
                    Field* f = result->Fetch();
                    state->on = ModuleEnabled() && f[0].Get<uint8>() != 0;
                    state->fishOptOut = f[1].Get<uint8>() == 0;
                    RefreshProfile(player, *state);
                }));
        // saved druid switches (autocast_flags)
        if (WorldSession* ses = p->GetSession())
            ses->GetQueryProcessor().AddCallback(CharacterDatabase.AsyncQuery(
                Acore::StringFormat("SELECT flag, val FROM autocast_flags WHERE guid = {}", guid.GetCounter()))
                .WithCallback([guid](QueryResult result)
                {
                    if (!result)
                        return;
                    Player* player = ObjectAccessor::FindConnectedPlayer(guid);
                    if (!player)
                        return;
                    State* state = player->CustomData.GetDefault<State>(STATE_KEY);
                    do
                    {
                        Field* f = result->Fetch();
                        uint32 const flag = f[0].Get<uint8>();
                        if (flag < CF_COUNT && IsSavedFlag(CfgFlag(flag)))
                            state->flagOv[flag] = f[1].Get<uint8>() ? 1 : 0;
                    } while (result->NextRow());
                }));
    }

    // The PLAYER trumps AutoCast. Any spell the player casts by hand (also item spells, mounts, forms...) pauses the rotation for AutoCast.PlayerInputPauseMs,
    // so AutoCast never casts on top of what the player is doing. AutoCast's own casts, procs, triggered spells and the repeating Auto Shot do not count.
    void OnPlayerSpellCast(Player* p, Spell* spell, bool /*skipCheck*/) override
    {
        State* st = p->CustomData.Get<State>(STATE_KEY);
        if (!st || !st->on || st->casting)
            return;
        if (spell == st->ownSpell)
        {
            st->ownSpell = nullptr;                       // AutoCast's own long cast finishing
            if (ObjectGuid const target = spell->m_targets.GetUnitTargetGUID(); target && target != p->GetGUID())
            {
                st->openedTarget = target;                // the pull is over, even while the bolt is still in the air (Cond::Opening, Engine.cpp)
                st->openedAtMs = uint32(GameTime::GetGameTimeMS().count());
            }
            return;
        }
        if (spell->IsTriggered() || spell->IsAutoRepeat() || spell->GetSpellInfo()->IsPassive())
            return;
        st->pauseMs = AC_OPT(uint32, "AutoCast.PlayerInputPauseMs", 1000);
    }

    // a creature died and YOU got the kill credit (your own kill, or your pet's / bot's): auto loot remembers the corpse (AutoLoot.cpp)
    void OnPlayerCreatureKillCredit(Player* p, Creature* killed) override
    {
        if (!p || !killed || !ModuleEnabled())
            return;
        AutoLootNoteKill(p, *p->CustomData.GetDefault<State>(STATE_KEY), killed);
    }

    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!ModuleEnabled())
            return;

        State* st = p->CustomData.GetDefault<State>(STATE_KEY);
        FishTick(p, *st, diff);                 // auto fishing runs independently of the combat rotation
        AutoLootTick(p, *st, diff);             // so does auto loot (.autoloot)
        if (!st->on)
        {
            if (st->ourSwing)                   // switched off in a fight: nobody else would end the Auto Shot AutoCast started (the client does not know about it)
            {
                st->ourSwing = false;
                if (p->getClass() == CLASS_HUNTER && p->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
                    p->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
            }
            return;
        }
        PetTick(p, *st, diff);                  // a hunter's pet has its own rules and global cooldown (PetRotation.cpp)
        RetargetTick(p, *st, diff);             // part of AutoCast: needs AutoCast.Enable and .autocast on for this player

        // a held cast (see AutoCast_ServerScript): send it again as soon as the global cooldown / own cast is over, or after at most 1 s
        if (st->heldCast)
        {
            st->heldAgeMs += diff;
            SpellInfo const* si = sSpellMgr->GetSpellInfo(st->heldSpellId);
            bool const waiting = si && (p->GetGlobalCooldownMgr().GetGlobalCooldown(si) > 0 || (st->ownSpell && p->IsNonMeleeSpellCast(false, false, true)));
            if (!waiting || st->heldAgeMs > 1000)
            {
                if (AC_OPT(bool, "AutoCast.Debug", false))
                    LOG_INFO("module", "AutoCast: {} held cast {} ({}) SENT after {} ms ({})", p->GetName(), si ? si->SpellName[0] : "?", st->heldSpellId,
                        st->heldAgeMs, waiting ? "1 s limit reached" : "cooldown over");
                if (p->GetSession())
                {
                    st->replaying = true;
                    st->pauseMs = std::max<uint32>(st->pauseMs, 600);       // AutoCast stays out while the packet travels through the queue
                    p->GetSession()->QueuePacket(new WorldPacket(*st->heldCast));
                }
                st->heldCast.reset();
            }
        }

        st->specRefreshMs += diff;
        st->accMs += diff;
        uint32 const tick = std::max<uint32>(20, AC_OPT(uint32, "AutoCast.TickMs", 250));
        if (st->accMs < tick)
            return;                             // nothing else happens between ticks: no profile work, no config reads, no searches
        uint32 const elapsed = st->accMs;
        st->accMs = 0;

        // talents / spells are re-read twice a second; the stance / form / target dependent choice is re-made on every tick
        bool const freshTree = st->specRefreshMs >= 500 || !st->profile;
        if (freshTree)
            st->specRefreshMs = 0;
        RefreshProfile(p, *st, freshTree);

        Tick(p, *st, elapsed);
    }
};

// `.reload config` / startup: every cached option is read again once
class AutoCast_WorldScript : public WorldScript
{
public:
    AutoCast_WorldScript() : WorldScript("AutoCast_WorldScript") { }
    void OnAfterConfigLoad(bool /*reload*/) override { ++g_cfgGeneration; }

    // switches of deleted characters: their numbers can be given to new ones after a restart
    void OnStartup() override
    {
        for (char const* table : { "autocast_settings", "autocast_flags" })
            CharacterDatabase.DirectExecute("DELETE FROM {} WHERE guid NOT IN (SELECT guid FROM characters)", table);
    }
};

// The player's cast REQUEST arrives before the server decides whether it can start. A press that comes a few milliseconds before AutoCast's own spell ended
// the global cooldown is refused ("not ready") and the old pause (set only when a cast starts) never began, so AutoCast took the next slot and the player
// had to win a tiny window. Now every cast / item use / aura cancel packet pauses AutoCast at once, even when the server refuses it, so the next press gets in.
class AutoCast_ServerScript : public ServerScript
{
public:
    AutoCast_ServerScript() : ServerScript("AutoCast_ServerScript", { SERVERHOOK_CAN_PACKET_RECEIVE }) { }

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (!session)
            return true;
        uint16 const op = packet.GetOpcode();
        if (op == CMSG_PET_ACTION || op == CMSG_PET_CAST_SPELL)          // your own pet button: PetRotation.cpp must let it through
        {
            if (Player* hunter = session->GetPlayer(); hunter && hunter->getClass() == CLASS_HUNTER)
                if (State* st = FindState(hunter))
                {
                    WorldPacket pk(packet);
                    pk.rpos(0);
                    ObjectGuid pet;
                    uint32 action = 0;
                    pk >> pet;
                    if (op == CMSG_PET_CAST_SPELL)
                    {
                        uint8 castCount = 0;
                        pk >> castCount;
                    }
                    pk >> action;
                    PetPressed(*st, op == CMSG_PET_ACTION ? UNIT_ACTION_BUTTON_ACTION(action) : action);
                }
            return true;
        }
        if (op != CMSG_CAST_SPELL && op != CMSG_USE_ITEM && op != CMSG_CANCEL_AURA)
            return true;
        if (!ModuleEnabled())
            return true;
        Player* p = session->GetPlayer();
        if (!p)
            return true;
        State* st = p->CustomData.Get<State>(STATE_KEY);
        if (!st || !st->on)
            return true;
        st->pauseMs = std::max<uint32>(st->pauseMs, AC_OPT(uint32, "AutoCast.PlayerInputPauseMs", 1000));

        if (op != CMSG_CAST_SPELL)
            return true;
        if (st->replaying)                       // our own replay of a held cast: pass it on
        {
            st->replaying = false;
            return true;
        }
        // DUPLICATE FORM: casting the form you are already in CANCELS it. When AutoCast has just put the druid into a form and the player's own press of the same form
        // arrives a moment later (both sent the same shift), the second one would switch it straight off again: drop the player's duplicate. Only within
        // AutoCast.Druid.DuplicateFormMs of AutoCast's own cast, only for the same form (Bear and Dire Bear count as the same), and only while a form is on.
        if (uint32 const dupMs = AC_OPT(uint32, "AutoCast.Druid.DuplicateFormMs", 1000))
        {
            if (st->autoFormSpell && p->GetShapeshiftForm() != FORM_NONE && uint32(GameTime::GetGameTimeMS().count()) - st->autoFormAtMs <= dupMs)
            {
                WorldPacket pk(packet);
                pk.rpos(0);
                uint8 cnt = 0; uint32 pressed = 0;
                pk >> cnt >> pressed;
                SpellInfo const* ps = sSpellMgr->GetSpellInfo(pressed);
                if (ps && ps->HasAura(SPELL_AURA_MOD_SHAPESHIFT) && sSpellMgr->GetFirstSpellInChain(pressed) == sSpellMgr->GetFirstSpellInChain(st->autoFormSpell))
                {
                    if (AC_OPT(bool, "AutoCast.Debug", false))
                        LOG_INFO("module", "AutoCast: {} pressed {} right after AutoCast cast the same form: duplicate DROPPED (it would have cancelled the form)", p->GetName(),
                            ps->SpellName[0]);
                    return false;
                }
            }
        }
        // INTERRUPT: a press while AutoCast's OWN cast-time spell (Wrath, Starfire, a heal ...) is still being cast cancels that cast, so your spell goes in at once
        // instead of waiting for it (a held press is only kept for 1 s, so against a 2-3 s cast it was simply lost). Never your own casts, never the same spell you
        // pressed (spamming the key of the spell being cast must not restart it).
        if (AC_OPT(bool, "AutoCast.InterruptOwnCastOnPress", true) && st->ownSpell && p->IsNonMeleeSpellCast(false, false, true))
        {
            WorldPacket pk(packet);
            pk.rpos(0);
            uint8 cnt = 0; uint32 pressed = 0;
            pk >> cnt >> pressed;
            SpellInfo const* ps = sSpellMgr->GetSpellInfo(pressed);
            CurrentSpellTypes type = CURRENT_GENERIC_SPELL;
            Spell* cur = p->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            if (cur != st->ownSpell)
            {
                type = CURRENT_CHANNELED_SPELL;
                cur = p->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
            }
            if (ps && !ps->IsPassive() && cur && cur == st->ownSpell && cur->GetSpellInfo()->Id != pressed
                && sSpellMgr->GetFirstSpellInChain(cur->GetSpellInfo()->Id) != sSpellMgr->GetFirstSpellInChain(pressed))
            {
                if (AC_OPT(bool, "AutoCast.Debug", false))
                    LOG_INFO("module", "AutoCast: {} pressed {} ({}) while AutoCast was casting {} ({}): own cast INTERRUPTED", p->GetName(), ps->SpellName[0], pressed,
                        cur->GetSpellInfo()->SpellName[0], cur->GetSpellInfo()->Id);
                st->ownSpell = nullptr;
                p->InterruptSpell(type, false);
            }
        }
        // HOLD: a cast that arrives while the global cooldown (or AutoCast's own long cast) has only a moment left would be refused. Keep it and send it again the
        // moment the cooldown ends, so it goes in before AutoCast's next spell. The newest press replaces an older held one.
        if (!AC_OPT(bool, "AutoCast.HoldEarlyCasts", true))
            return true;
        WorldPacket tmp(packet);
        tmp.rpos(0);
        uint8 castCount = 0; uint32 spellId = 0;
        tmp >> castCount >> spellId;
        SpellInfo const* si = sSpellMgr->GetSpellInfo(spellId);
        if (!si || si->IsPassive())
            return true;
        uint32 const hold = AC_OPT(uint32, "AutoCast.HoldEarlyCasts.MaxMs", 700);
        uint32 const gcd = p->GetGlobalCooldownMgr().GetGlobalCooldown(si);
        bool const ownCast = st->ownSpell && p->IsNonMeleeSpellCast(false, false, true);
        if ((gcd == 0 || gcd > hold) && !ownCast)
            return true;                         // nothing to wait for (or too long to wait): the server answers as usual
        if (AC_OPT(bool, "AutoCast.Debug", false))
        {
            SpellInfo const* old = st->heldCast ? sSpellMgr->GetSpellInfo(st->heldSpellId) : nullptr;
            LOG_INFO("module", "AutoCast: {} pressed {} ({}) early: HELD ({} ms of {} left){}", p->GetName(), si->SpellName[0], spellId,
                ownCast ? uint32(0) : gcd, ownCast ? "own cast" : "global cooldown",
                old ? Acore::StringFormat(", replaces held {} ({})", old->SpellName[0], st->heldSpellId) : std::string());
        }
        st->heldCast = std::make_shared<WorldPacket>(packet);
        st->heldCast->rpos(0);
        st->heldSpellId = spellId;
        st->heldAgeMs = 0;
        return false;                            // swallowed for now: no "not ready" message, no pause of the client's own bar
    }
};

class AutoCast_CommandScript : public CommandScript
{
public:
    AutoCast_CommandScript() : CommandScript("AutoCast_CommandScript") { }

    Acore::ChatCommands::ChatCommandTable GetCommands() const override
    {
        static Acore::ChatCommands::ChatCommandTable commandTable =
        {
            { "autocast", HandleAutoCast, SEC_PLAYER, Acore::ChatCommands::Console::No },
            { "autofish", HandleAutoFish, SEC_PLAYER, Acore::ChatCommands::Console::No },
            { "autoloot", HandleAutoLoot, SEC_PLAYER, Acore::ChatCommands::Console::No },
        };
        return commandTable;
    }

    // .autofish [on|off]: enable/disable the auto-fishing feature for this player. The player still makes the first cast;
    // once they do, AutoCast collects the catch and recasts by itself (Fishing.cpp). Default ON.
    static bool FishCommand(ChatHandler* handler, Player* p, State& st, std::string arg)
    {
        arg.erase(0, arg.find_first_not_of(' '));
        if (arg == "on")        st.fishOptOut = false;
        else if (arg == "off")  { st.fishOptOut = true; st.fishing = false; st.fishAuto = false; }
        else if (arg == "toggle") { st.fishOptOut = !st.fishOptOut; if (st.fishOptOut) { st.fishing = false; st.fishAuto = false; } }
        else if (!arg.empty())
        {
            handler->PSendSysMessage("Usage: .autofish [on||off||toggle]   (no argument = show the current state)");
            return true;
        }
        st.fishAccMs = st.biteMs = st.idleMs = st.stuckMs = 0;
        if (arg == "on" || arg == "off" || arg == "toggle")
            SaveSettings(p, st);
        bool const fishOn = !st.fishOptOut;
        if (arg == "on" || arg == "off" || arg == "toggle")          // you changed it: just the new state
            handler->PSendSysMessage("AutoFish: {}", fishOn ? "ON" : "OFF");
        else                                                         // you only asked: the state and how to change it
            handler->PSendSysMessage("AutoFish is currently {}. Type {} to turn it {}.", fishOn ? "ON" : "OFF", fishOn ? ".autofish off" : ".autofish on", fishOn ? "off" : "on");
        return true;
    }

    static bool HandleAutoFish(ChatHandler* handler, char const* args)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;
        if (!ModuleEnabled())
        {
            handler->PSendSysMessage("AutoCast is disabled on this server.");
            return true;
        }
        return FishCommand(handler, p, *p->CustomData.GetDefault<State>(STATE_KEY), args ? args : "");
    }

    // .autoloot [on|off|toggle]            the master switch (gold, plus whatever is switched on below)
    // .autoloot grey|trade|all [on|off|toggle|default]   what else is taken: grey items, trade materials, everything. `default` = the server config value again.
    // All of them are SAVED per character (table autocast_flags); the config (AutoCast.AutoLoot.*) sets what a character starts with.
    static bool HandleAutoLoot(ChatHandler* handler, char const* args)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;
        if (!ModuleEnabled() || !AC_OPT(bool, "AutoCast.AutoLoot.Enable", true))
        {
            handler->PSendSysMessage("Auto loot is disabled on this server.");
            return true;
        }
        State* st = p->CustomData.GetDefault<State>(STATE_KEY);
        std::string a = args ? args : "";
        a.erase(0, a.find_first_not_of(' '));
        while (!a.empty() && a.back() == ' ')
            a.pop_back();
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return std::tolower(c); });

        struct Part { char const* word; CfgFlag flag; char const* key; char const* what; };
        static Part const PARTS[] =
        {
            { "grey",  CF_AUTOLOOT_GREY,  "AutoCast.AutoLoot.Grey",  "grey items" },
            { "trade", CF_AUTOLOOT_TRADE, "AutoCast.AutoLoot.Trade", "trade materials" },
            { "all",   CF_AUTOLOOT_ALL,   "AutoCast.AutoLoot.All",   "ALL items" },
        };
        Part master{ "", CF_AUTOLOOT, "AutoCast.AutoLoot.DefaultOn", "gold" };
        Part const* part = &master;
        std::string arg = a;
        for (Part const& pt : PARTS)
        {
            size_t const len = std::char_traits<char>::length(pt.word);
            if (a.rfind(pt.word, 0) == 0 && (a.size() == len || a[len] == ' '))
            {
                part = &pt;
                arg = a.size() > len ? a.substr(len) : "";
                arg.erase(0, arg.find_first_not_of(' '));
                break;
            }
        }

        bool const cfgOn = sConfigMgr->GetOption<bool>(part->key, part == &master);
        bool cur = st->flagOv[part->flag] >= 0 ? st->flagOv[part->flag] != 0 : cfgOn;
        if (arg == "on")            st->flagOv[part->flag] = 1;
        else if (arg == "off")      st->flagOv[part->flag] = 0;
        else if (arg == "toggle")   st->flagOv[part->flag] = cur ? 0 : 1;
        else if (arg == "default")  st->flagOv[part->flag] = -1;
        else if (!arg.empty())
        {
            handler->PSendSysMessage("Usage: .autoloot [on||off||toggle]   ||   .autoloot <grey||trade||all> [on||off||toggle||default]");
            return true;
        }
        if (arg == "on" || arg == "off" || arg == "toggle" || arg == "default")
            SaveFlag(p, part->flag, st->flagOv[part->flag]);
        cur = st->flagOv[part->flag] >= 0 ? st->flagOv[part->flag] != 0 : cfgOn;
        if (part == &master)
            handler->PSendSysMessage("Auto loot (gold and the items switched on below, from corpses near you): {}{}", cur ? "ON" : "OFF",
                st->flagOv[part->flag] >= 0 ? " (saved for this character)" : " (from the server config)");
        else
            handler->PSendSysMessage("Auto loot of {}: {}{}", part->what, cur ? "ON" : "OFF",
                st->flagOv[part->flag] >= 0 ? " (saved for this character)" : " (from the server config)");
        return true;
    }

    static bool HandleAutoCast(ChatHandler* handler, char const* args)
    {
        Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!p)
            return false;

        if (!ModuleEnabled())
        {
            handler->PSendSysMessage("AutoCast is disabled on this server.");
            return true;
        }

        State* st = p->CustomData.GetDefault<State>(STATE_KEY);
        std::string a = args ? args : "";

        // .autocast fish ... is kept as an alias of .autofish
        if (a.rfind("fish", 0) == 0)
            return FishCommand(handler, p, *st, a.size() > 4 ? a.substr(4) : "");

        // .autocast help: every option in one place
        if (a == "help" || a == "?")
        {
            handler->PSendSysMessage("AutoCast commands:");
            handler->PSendSysMessage("  .autocast [on||off||toggle]   turn the rotation on / off, or show whether it is on (remembered per character)");
            handler->PSendSysMessage("  .autocast debug [on||off||toggle]   show each spell AutoCast casts in your chat (not saved)");
            handler->PSendSysMessage("  .autocast pet [on||off||toggle||default]   hunter: AutoCast chooses your pet's abilities, whatever is set to autocast on the pet bar (SAVED per character)");
            handler->PSendSysMessage("  .autocast druid bearweave [on||off||toggle||default]   druid: weave cat <-> bear by energy / rage (SAVED per character)");
            handler->PSendSysMessage("  .autocast druid autoshift [on||off||toggle||default]   druid: enter Cat / Bear Form when you have a target and no form; stops below the mana floor (SAVED per character)");
            handler->PSendSysMessage("  .autocast druid bear [on||off||toggle||default]   druid: AutoShift enters Bear Form instead of Cat Form (SAVED per character)");
            handler->PSendSysMessage("  .autocast druid predatoryheal [on||off||toggle||default]   druid: on a Predatory Swiftness proc, leave the form for an instant Healing Touch on yourself while your health is low (SAVED per character)");
            handler->PSendSysMessage("  .autocast druid snareshift [on||off||toggle||default]   druid: when rooted / slowed, leave and re-enter the SAME form (breaks it); stops below the mana floor (SAVED per character)");
            handler->PSendSysMessage("  .autofish [on||off||toggle]   auto fishing (also .autocast fish ...)");
            handler->PSendSysMessage("  .autoloot [on||off||toggle]   take gold from corpses near you; .autoloot <grey||trade||all> [on||off||toggle||default] chooses the items (SAVED per character)");
            handler->PSendSysMessage("  'default' puts a druid switch back to the server config value; the config file sets what each one starts as.");
            handler->PSendSysMessage("  Your own key presses always pause AutoCast for a moment; a press that is a little early is held and sent right after the global cooldown.");
            return true;
        }

        // .autocast pet [on|off|toggle|default]: AutoCast chooses a hunter pet's abilities (PetRotation.cpp). SAVED per character.
        if (a == "pet" || a.rfind("pet ", 0) == 0)
        {
            std::string arg = a.size() > 3 ? a.substr(3) : "";
            arg.erase(0, arg.find_first_not_of(' '));
            int8& ov = st->flagOv[CF_PET];
            if (arg == "on")            ov = 1;
            else if (arg == "off")      ov = 0;
            else if (arg == "toggle")   ov = FlagIsOn(*st, CF_PET) ? 0 : 1;
            else if (arg == "default")  ov = -1;
            else if (!arg.empty())
            {
                handler->PSendSysMessage("Usage: .autocast pet [on||off||toggle||default]");
                return true;
            }
            if (!arg.empty())
                SaveFlag(p, CF_PET, ov);
            handler->PSendSysMessage("AutoCast for your hunter pet: {}{}", FlagIsOn(*st, CF_PET) ? "ON" : "OFF", st->on ? "" : " (AutoCast itself is off, so your pet bar works as usual)");
            return true;
        }

        // .autocast debug [on|off]: shows each spell AutoCast casts in your own chat (only what is cast, nothing else). Not saved; off at every login.
        if (a.rfind("debug", 0) == 0)
        {
            std::string arg = a.size() > 5 ? a.substr(5) : "";
            arg.erase(0, arg.find_first_not_of(' '));
            if (arg == "on")        st->chatDebug = true;
            else if (arg == "off")  st->chatDebug = false;
            else if (arg == "toggle") st->chatDebug = !st->chatDebug;
            else if (!arg.empty())
            {
                handler->PSendSysMessage("Usage: .autocast debug [on||off||toggle]");
                return true;
            }
            handler->PSendSysMessage("AutoCast debug: {}", st->chatDebug ? "ON" : "OFF");
            return true;
        }

        // .autocast druid bearweave|autoshift|bear|snareshift [on|off|toggle|default]: druid switches, SAVED per character (`default` deletes the saved value,
        // so the config value applies again). The old form without "druid" only prints where the commands went.
        bool viaDruid = false;
        if (a == "druid" || a.rfind("druid ", 0) == 0)
        {
            viaDruid = true;
            a = a.size() > 5 ? a.substr(5) : "";
            a.erase(0, a.find_first_not_of(' '));
            if (a.empty())
            {
                handler->PSendSysMessage("Usage: .autocast druid <bearweave||autoshift||bear||snareshift||predatoryheal> [on||off||toggle||default]   (.autocast help lists what each one does)");
                return true;
            }
        }
        {
            struct Sw { char const* word; CfgFlag flag; char const* key; char const* what; };
            static Sw const SW[] =
            {
                { "bearweave", CF_DRUID_BEARWEAVE,   "AutoCast.Druid.Bearweave",   "Bearweave (cat <-> bear by energy / rage)" },
                { "autoshift", CF_DRUID_AUTOSHIFT,   "AutoCast.Druid.AutoShift",   "AutoShift (enter Cat / Bear Form when you have a target and no form)" },
                { "bear",      CF_DRUID_PREFER_BEAR, "AutoCast.Druid.PreferBear",  "Prefer Bear (AutoShift enters Bear instead of Cat)" },
                { "snareshift", CF_DRUID_SNARESHIFT, "AutoCast.Druid.SnareShift",  "SnareShift (when rooted / slowed, leave your form and re-enter the same one)" },
                { "predatoryheal", CF_DRUID_PREDATORY_HEAL, "AutoCast.Druid.PredatoryHeal", "PredatoryHeal (on a Predatory Swiftness proc, leave the form for an instant self-heal)" },
            };
            for (Sw const& w : SW)
            {
                if (a.rfind(w.word, 0) != 0)
                    continue;
                std::string arg = a.substr(std::char_traits<char>::length(w.word));
                if (!arg.empty() && arg[0] != ' ')
                    continue;                                   // e.g. "bearweaveX": not this one
                if (!viaDruid)
                {
                    handler->PSendSysMessage("The druid switches are now under .autocast druid: use  .autocast druid {} [on||off||toggle||default]", w.word);
                    return true;
                }
                arg.erase(0, arg.find_first_not_of(' '));
                bool const cfgOn = sConfigMgr->GetOption<bool>(w.key, false)   /* runtime key: AC_OPT only takes a fixed one */;
                bool cur = st->flagOv[w.flag] >= 0 ? st->flagOv[w.flag] != 0 : cfgOn;
                if (arg == "on")            st->flagOv[w.flag] = 1;
                else if (arg == "off")      st->flagOv[w.flag] = 0;
                else if (arg == "toggle")   st->flagOv[w.flag] = cur ? 0 : 1;
                else if (arg == "default")  st->flagOv[w.flag] = -1;
                else if (!arg.empty())
                {
                    handler->PSendSysMessage("Usage: .autocast druid {} [on||off||toggle||default]", w.word);
                    return true;
                }
                bool const saved = IsSavedFlag(w.flag);
                if (saved && (arg == "on" || arg == "off" || arg == "toggle" || arg == "default"))
                    SaveFlag(p, w.flag, st->flagOv[w.flag]);
                cur = st->flagOv[w.flag] >= 0 ? st->flagOv[w.flag] != 0 : cfgOn;
                handler->PSendSysMessage("AutoCast {}: {}{}", w.what, cur ? "ON" : "OFF",
                    st->flagOv[w.flag] >= 0 ? (saved ? " (saved for this character)" : " (this session only)") : " (from the server config)");
                return true;
            }
        }

        if (a == "on")           st->on = true;
        else if (a == "off")     st->on = false;
        else if (a == "toggle")  st->on = !st->on;
        else if (!a.empty())
        {
            handler->PSendSysMessage("Usage: .autocast [on||off||toggle||debug||pet||druid||help]   (no argument = show the current state)   ||   auto fishing: .autofish [on||off||toggle]");
            return true;
        }

        RefreshProfile(p, *st);
        st->accMs = 0;
        if (st->on && !st->profile)
        {
            st->on = false;
            handler->PSendSysMessage("AutoCast: OFF (no rotation for your class yet)");
            SaveSettings(p, *st);
            return true;
        }
        if (a == "on" || a == "off" || a == "toggle")
            SaveSettings(p, *st);

        if (a == "on" || a == "off" || a == "toggle")                // you changed it: just the new state
            handler->PSendSysMessage("AutoCast: {}", st->on ? "ON" : "OFF");
        else                                                         // you only asked: the state and how to change it
            handler->PSendSysMessage("AutoCast is currently {}. Type {} to turn it {}.", st->on ? "ON" : "OFF", st->on ? ".autocast off" : ".autocast on", st->on ? "off" : "on");
        return true;
    }
};

void AddAutoCastPetScripts();    // PetRotation.cpp

void AddAutoCastScripts()
{
    AddAutoCastPetScripts();
    new AutoCast_PlayerScript();
    new AutoCast_WorldScript();
    new AutoCast_CommandScript();
    new AutoCast_ServerScript();
}
