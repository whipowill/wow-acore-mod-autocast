// AutoCast auto fishing (server side).
// Normal use: equip a fishing pole and cast into water YOURSELF. AutoCast notices your fishing channel, clicks the bobber
// when it bites (so the catch is collected) and recasts for you, until you move away, unequip the pole, or it cannot recast.
// The chat command only enables/disables the feature:  .autocast fish on | off
// It never moves, turns, or targets. The bite is the bobber's loot state READY, the same moment the splash plays; the click is
// GameObject::Use, identical to the client's right-click.
// The catch is collected server side (AutoCast.Fish.AutoLoot, default on), so the game's own Auto Loot setting does not matter. This includes catches from
// fish pools (schools), whose loot window belongs to the pool, not the bobber.
// Config: AutoCast.Fish.* (see AutoCast.conf.dist).
#include "Engine.h"
#include "Config.h"
#include "GameObject.h"
#include "Item.h"
#include "Log.h"
#include "ItemTemplate.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "Spell.h"
#include "StringFormat.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>

namespace AutoCast
{
    namespace
    {
        // Fishing skill ranks, best first: Grand Master, Master, Artisan, Expert, Journeyman, Apprentice
        constexpr uint32 FISHING_SPELLS[] = { 51294, 33095, 18248, 7732, 7731, 7620 };

        bool IsFishingSpell(uint32 id)
        {
            for (uint32 s : FISHING_SPELLS)
                if (s == id)
                    return true;
            return false;
        }

        uint32 BestFishingSpell(Player* p)
        {
            for (uint32 s : FISHING_SPELLS)
                if (p->HasSpell(s))
                    return s;
            return 0;
        }

        bool HasFishingPole(Player* p)
        {
            Item* it = p->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
            if (!it)
                return false;
            ItemTemplate const* t = it->GetTemplate();
            return t && t->Class == ITEM_CLASS_WEAPON && t->SubClass == ITEM_SUBCLASS_WEAPON_FISHING_POLE;
        }

        // one log line per step change while AutoCast.Debug = 1 (fishing runs 4 times a second: no spam)
        void Dbg(Player* p, State& st, uint8 code, std::string const& msg)
        {
            if (st.fishDbg == code || !AC_OPT(bool, "AutoCast.Debug", false))
                return;
            st.fishDbg = code;
            LOG_INFO("module", "AutoCast fish: {}: {}", p->GetName(), msg);
        }

        void Stop(State& st)
        {
            st.fishing = false;
            st.fishAuto = false;
            st.biteMs = st.idleMs = st.stuckMs = 0;
        }
    }

    namespace
    {
        // The loot window the bobber opens is only auto-looted by the game client when the CLIENT started the click (its Auto Loot option is tied to its own
        // click), so a server-side click leaves the catch sitting in the window. Do what the client would do: take every item and the money, then close it.
        // If the bags are full the window stays open (and fishing waits) so nothing is lost.
        // The window is NOT always the bobber's: when the bobber lands on a fish pool (school) the core opens the loot of the POOL object instead (Firefin Snapper
        // School, ...). So take whatever fishing object the player's open loot window belongs to.
        void AutoLootBobber(Player* p)
        {
            ObjectGuid const lootGuid = p->GetLootGUID();
            if (!lootGuid || !lootGuid.IsGameObject())
                return;                                  // no loot window (missed bite): nothing to take
            GameObject* go = ObjectAccessor::GetGameObject(*p, lootGuid);
            WorldSession* ses = p->GetSession();
            if (!go || !ses || (go->GetGoType() != GAMEOBJECT_TYPE_FISHINGNODE && go->GetGoType() != GAMEOBJECT_TYPE_FISHINGHOLE))
                return;

            // every slot this player can see: the normal items plus their own quest items (what the core counts for the player)
            uint32 const slots = go->loot.GetMaxSlotInLootFor(p);
            for (uint32 slot = 0; slot < slots; ++slot)
            {
                WorldPacket pkt(CMSG_AUTOSTORE_LOOT_ITEM, 1);
                pkt << uint8(slot);
                ses->HandleAutostoreLootItemOpcode(pkt);
            }
            if (go->loot.gold)
            {
                WorldPacket pkt(CMSG_LOOT_MONEY, 0);
                ses->HandleLootMoneyOpcode(pkt);
            }
            bool const done = go->loot.isLooted();
            if (AC_OPT(bool, "AutoCast.Debug", false))
                LOG_INFO("module", "AutoCast fish: {}: looted {} slots, gold left {}, unlooted items {} -> {}", p->GetName(), slots, go->loot.gold,
                    uint32(go->loot.unlootedCount), done ? "closing the window" : "LEFT OPEN (bags full?)");
            if (done)
            {
                WorldPacket pkt(CMSG_LOOT_RELEASE, 8);
                pkt << lootGuid;
                ses->HandleLootReleaseOpcode(pkt);
            }
        }
    }

    void FishTick(Player* p, State& st, uint32 diffMs)
    {
        st.fishAccMs += diffMs;
        uint32 const tick = std::max<uint32>(50, AC_OPT(uint32, "AutoCast.Fish.TickMs", 250));
        if (st.fishAccMs < tick)
            return;
        uint32 const el = st.fishAccMs;
        st.fishAccMs = 0;

        if (!p->IsAlive() || p->IsMounted() || p->IsInFlight())
        {
            st.biteMs = 0;
            return;
        }

        Spell* ch = p->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        bool const fishingNow = ch && ch->GetSpellInfo() && IsFishingSpell(ch->GetSpellInfo()->Id);

        // The player cast it themselves with a pole equipped: take over from here (unless they opted out).
        if (!st.fishing && fishingNow && !st.fishOptOut && AC_OPT(bool, "AutoCast.Fish.AutoEngage", true) && HasFishingPole(p))
        {
            st.fishing = true;
            st.fishAuto = true;
            st.idleMs = st.stuckMs = 0;
        }
        if (!st.fishing)
            return;
        Dbg(p, st, st.fishDbg == 0 ? 1 : st.fishDbg, "session started (you cast Fishing with a pole equipped)");

        // A session ends when the player walks off or puts the pole away .
        if (p->isMoving() || !HasFishingPole(p))
        {
            Stop(st);
            return;
        }
        if (p->IsInCombat())                              // pause, never fish through a fight
        {
            st.biteMs = 0;
            return;
        }

        // 1) currently fishing (channeling): watch the bobber, react once it bites
        if (fishingNow)
        {
            st.idleMs = st.stuckMs = 0;
            GameObject* bobber = ObjectAccessor::GetGameObject(*p, p->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT));
            if (bobber && bobber->GetGoType() == GAMEOBJECT_TYPE_FISHINGNODE && bobber->getLootState() == GO_READY)
            {
                st.biteMs += el;
                if (st.biteMs >= AC_OPT(uint32, "AutoCast.Fish.ReactMs", 600))
                {
                    st.biteMs = 0;
                    st.fishDbg = 0;
                    Dbg(p, st, 2, "bite: clicking the bobber");
                    bobber->Use(p);                      // same as the client's right-click on the bobber
                    if (AC_OPT(bool, "AutoCast.Fish.AutoLoot", true))
                        AutoLootBobber(p);
                }
            }
            else
                st.biteMs = 0;
            return;
        }
        st.biteMs = 0;

        // 2) not fishing: wait for the loot window and a short delay, then recast
        if (p->GetLootGUID() || p->IsNonMeleeSpellCast(false))
        {
            st.idleMs = st.stuckMs = 0;
            Dbg(p, st, 3, p->GetLootGUID() ? "waiting: a loot window is still open (not recasting until it closes)" : "waiting: a spell is being cast");
            return;
        }
        st.idleMs += el;
        if (st.idleMs < AC_OPT(uint32, "AutoCast.Fish.RecastDelayMs", 2000))
            return;

        uint32 const spellId = HasFishingPole(p) ? BestFishingSpell(p) : 0;
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        // The probe gets NO unit target: Fishing aims at a point in the water in front of you, and probing it with yourself as the target makes the core
        // fail the minimum-range check (SpellCastResult 128 = too close) every time. Whether there is water in front is only known when the real cast starts.
        if (!info || !ProbeCast(p, info, nullptr))
        {
            Dbg(p, st, 5, !spellId ? "cannot recast: no Fishing spell known / no pole equipped" : !info ? "cannot recast: spell data missing" :
                Acore::StringFormat("cannot recast Fishing ({}): the core's check says SpellCastResult {} (255 = OK; other numbers: SpellCastResult in SharedDefines.h)", spellId, ProbeCastResult(p, info, nullptr)));
            st.stuckMs += el;
            // a session gives up when it can no longer recast (player turned away from the water)
            if (st.stuckMs >= AC_OPT(uint32, "AutoCast.Fish.GiveUpMs", 10000))
                Stop(st);
            return;
        }

        st.casting = true;                               // our own cast, not player input
        SpellCastResult const cr = p->CastSpell(p, spellId, TRIGGERED_NONE);
        st.casting = false;
        st.ownSpell = nullptr;
        st.idleMs = 0;
        if (cr == SPELL_CAST_OK)
            st.stuckMs = 0;
        else
        {
            // refused at the real cast (typically: no water in front of you). Count it, and give the session up after AutoCast.Fish.GiveUpMs of this.
            st.stuckMs += std::max<uint32>(AC_OPT(uint32, "AutoCast.Fish.RecastDelayMs", 2000), 250);
            if (st.stuckMs >= AC_OPT(uint32, "AutoCast.Fish.GiveUpMs", 10000))
                Stop(st);
        }
        st.fishDbg = 0;
        Dbg(p, st, 6, Acore::StringFormat("recast Fishing ({}) -> result {} (255 = accepted)", spellId, uint32(cr)));
    }
}
