// AutoCast auto loot (.autoloot): takes the gold and the wanted items from corpses of mobs YOU killed, once you are within normal loot distance of them,
// without opening the loot window. A corpse is remembered when you get kill credit for it (your own kill, or your pet's / bot's): nothing is scanned for, and
// no corpse of anybody else is ever touched. It uses the game's own loot code (open the loot, store the items, take the money, close it), exactly as if the player
// clicked the corpse: loot rights, group loot rules, gold splitting and the NpcBots gold share all behave as usual; what it cannot take stays in the corpse.
// What is taken (each part is a per-character switch, saved; the config sets the starting values): gold always, grey (Poor quality) items (.autoloot grey),
// trade materials = trade goods and gems that stack (.autoloot trade), everything (.autoloot all, default off).
// Once a second, never in combat, never in stealth. A corpse stays on the list for two minutes; every wanted corpse in range is looted in one pass.
#include "Engine.h"
#include "Creature.h"
#include "GameTime.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "LootMgr.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>

namespace AutoCast
{
    namespace
    {
        constexpr uint32 KEEP_MS = 120000;       // how long a kill stays on the list
        constexpr uint32 RETRY_MS = 30000;       // after a corpse was looted but something is left (items we do not want, full bags): look again after this
        constexpr size_t MAX_LIST = 40;          // kills remembered at most
        constexpr uint32 MAX_PER_PASS = 10;      // corpses looted in one pass

        bool Wanted(ItemTemplate const* t, bool all, bool grey, bool trade)
        {
            if (!t)
                return false;
            if (all)
                return true;
            if (grey && t->Quality == ITEM_QUALITY_POOR)
                return true;
            // trade materials: the same things the stacking trade goods / gems are (cloth, leather, herbs, ore, gems, ...); not unique items
            return trade && (t->Class == ITEM_CLASS_TRADE_GOODS || t->Class == ITEM_CLASS_GEM) && t->GetMaxStackSize() != 1;
        }

        // game time in ms wraps after ~49 days of uptime: compare through the signed difference
        bool Reached(uint32 now, uint32 t) { return int32(now - t) >= 0; }
    }

    void AutoLootNoteKill(Player* p, State& st, Creature* killed)
    {
        if (!AC_OPT(bool, "AutoCast.AutoLoot.Enable", true) || !FlagIsOn(st, CF_AUTOLOOT) || !killed || killed->IsPet())
            return;
        if (st.autoLootKills.size() >= MAX_LIST)
            st.autoLootKills.erase(st.autoLootKills.begin());               // the oldest goes
        uint32 const now = uint32(GameTime::GetGameTimeMS().count());
        st.autoLootKills.push_back({ killed->GetGUID().GetRawValue(), now + KEEP_MS, now });
        (void)p;
    }

    void AutoLootTick(Player* p, State& st, uint32 diffMs)
    {
        st.autoLootMs += diffMs;
        if (st.autoLootMs < 1000)                        // once a second
            return;
        st.autoLootMs = 0;
        if (st.autoLootKills.empty())
            return;
        if (!AC_OPT(bool, "AutoCast.AutoLoot.Enable", true) || !FlagIsOn(st, CF_AUTOLOOT))
        {
            st.autoLootKills.clear();
            return;
        }

        WorldSession* ses = p->GetSession();
        if (!ses || !p->IsAlive() || p->IsInCombat() || p->HasStealthAura() || p->IsMounted() || p->IsInFlight() || p->GetLootGUID()
            || p->IsNonMeleeSpellCast(false, false, true))
            return;                                      // never in combat, in stealth (opening loot would break it), while a loot window of yours is open, mounted, or mid-cast

        bool const all = FlagIsOn(st, CF_AUTOLOOT_ALL);
        bool const grey = FlagIsOn(st, CF_AUTOLOOT_GREY);
        bool const trade = FlagIsOn(st, CF_AUTOLOOT_TRADE);
        uint32 const now = uint32(GameTime::GetGameTimeMS().count());
        float const range = INTERACTION_DISTANCE - 0.5f;

        uint32 looted = 0;
        for (auto it = st.autoLootKills.begin(); it != st.autoLootKills.end();)
        {
            ObjectGuid const guid(it->guid);
            Creature* c = Reached(now, it->expiresMs) ? nullptr : ObjectAccessor::GetCreature(*p, guid);
            if (!c || c->IsAlive() || !c->HasDynamicFlag(UNIT_DYNFLAG_LOOTABLE))
            {
                it = st.autoLootKills.erase(it);         // too old, despawned, already looted, or not lootable (any more)
                continue;
            }
            if (!Reached(now, it->retryMs) || looted >= MAX_PER_PASS || !c->IsWithinDistInMap(p, range))
            {
                ++it;                                    // not close enough yet (or not its turn): keep it
                continue;
            }

            // is there anything on it we would take? (no loot window is opened for a corpse with nothing wanted)
            Loot& loot = c->loot;
            bool wantsSomething = loot.gold > 0;
            for (LootItem const& li : loot.items)
                if (!li.is_looted && Wanted(sObjectMgr->GetItemTemplate(li.itemid), all, grey, trade))
                {
                    wantsSomething = true;
                    break;
                }
            if (!wantsSomething)
            {
                it = st.autoLootKills.erase(it);
                continue;
            }

            p->SendLoot(guid, LOOT_CORPSE);              // sets up the per-player loot rights; opens the loot for us
            if (p->GetLootGUID() != guid)
            {
                it = st.autoLootKills.erase(it);         // no loot rights after all (or not allowed right now)
                continue;
            }

            uint32 taken = 0;
            uint32 const goldBefore = loot.gold;
            for (uint32 slot = 0; slot < loot.items.size() && slot < 255; ++slot)
            {
                LootItem const& li = loot.items[slot];
                if (li.is_looted || !Wanted(sObjectMgr->GetItemTemplate(li.itemid), all, grey, trade))
                    continue;
                WorldPacket pkt(CMSG_AUTOSTORE_LOOT_ITEM, 1);
                pkt << uint8(slot);
                ses->HandleAutostoreLootItemOpcode(pkt);
                ++taken;
            }
            if (loot.gold)
            {
                WorldPacket pkt(CMSG_LOOT_MONEY, 0);
                ses->HandleLootMoneyOpcode(pkt);
            }
            bool const fullyLooted = loot.isLooted();
            std::string const name = c->GetName();
            WorldPacket rel(CMSG_LOOT_RELEASE, 8);       // closes the window we opened, and updates the corpse (no more sparkle when it is empty)
            rel << guid;
            ses->HandleLootReleaseOpcode(rel);
            ++looted;

            if (AC_OPT(bool, "AutoCast.Debug", false))
                LOG_INFO("module", "AutoCast autoloot: {} took {} item slots and {} copper from {} ({})", p->GetName(), taken, goldBefore, name,
                    fullyLooted ? "corpse empty" : "something left");
            if (fullyLooted)
                it = st.autoLootKills.erase(it);
            else
            {
                it->retryMs = now + RETRY_MS;            // something stays in it: look again only after a while
                ++it;
            }
        }
    }
}
