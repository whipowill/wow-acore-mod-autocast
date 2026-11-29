// AutoCast auto retarget (client side, delivered through Warden).
// While the player is in combat and has no target, or a dead enemy selected, the server queues a tiny Lua payload through WardenPayloadMgr
// and the client runs it as secure code, so it may change the target in combat (an addon cannot). The payload selects the nearest enemy that
// is ALREADY in combat (never an idle one); if there is none it clears the target. The server itself never sets the target.
// A feature of AutoCast: only called while AutoCast.Enable = 1 and .autocast is on for the player.
// Needs: Warden.Enabled = 1, a Windows (or Wine) client that answers Warden, and AutoCast.Retarget.Enable = 1.
// Rate: one forced Warden cycle per AutoCast.Retarget.IntervalMs at most, and none while an earlier cycle is still unanswered.
#include "Engine.h"
#include "Log.h"
#include "Player.h"
#include "Unit.h"
#include "Warden.h"
#include "WardenPayloadMgr.h"
#include "World.h"
#include "WorldSession.h"
#include <algorithm>

namespace AutoCast
{
    namespace
    {
        // payload ids 9101..9104 (9000-9999 is the range WardenPayloadMgr suggests for module payloads): 9101 + (debug ? 1 : 0) + (startattack ? 2 : 0)
        constexpr uint16 PAYLOAD_BASE = 9101;

        // HARD LIMIT 255 bytes per payload: WardenWin writes the length as ONE byte, so longer text corrupts the packet (the 512 in WardenPayloadMgr.h is the whole packet).
        // UnitExists is not needed: with no target every call below returns nil / false.
        // Tab-style picking (up to 8 tries, stops at the first living attackable enemy already in combat); no enemy found -> ClearTarget.
        // attack: StartAttack() (the /startattack macro command) after a successful pick.
        // debug: prints "rt>NAME" (the target it ended up with) in the chat frame; nothing when no enemy was found.
        std::string BuildLua(bool attack, bool debug)
        {
            std::string lua =
                "local T='target'"
                "local function o()return not UnitIsDead(T)and UnitCanAttack('player',T)and UnitAffectingCombat(T)end "
                "for i=1,8 do if o()then break end TargetNearestEnemy()end ";
            std::string body;
            if (attack)
                body += "StartAttack()";
            if (debug)
                body += "print('rt>'..UnitName(T))";                        // only when a target was found; "nothing found" prints nothing
            lua += body.empty() ? "if not o()then ClearTarget()end" : "if o()then " + body + " else ClearTarget()end";
            return lua;
        }
    }

    void RetargetTick(Player* p, State& st, uint32 diffMs)
    {
        if (!AC_OPT(bool, "AutoCast.Retarget.Enable", false))
            return;

        // START ATTACK ON A TARGET THAT IS ALREADY IN COMBAT, even when you are not yet: you have a living hostile target that is
        // in combat with anyone (whoever it is) and you are not swinging at it -> start the melee swing (server side, same as /startattack; it never moves or turns you, and the swing
        // only lands once you are in reach). Melee profiles only (a druid only in Cat / Bear Form), never in stealth or on a mount, never a friend, not beyond
        // AutoCast.DisengageRange. AutoCast.Retarget.StartAttack = 0 turns it off.
        st.retargetAtkMs += diffMs;
        if (st.retargetAtkMs >= 250)
        {
            st.retargetAtkMs = 0;
            if (AC_OPT(bool, "AutoCast.Retarget.StartAttack", true) && st.profile && st.profile->meleeAutoAttack && p->IsAlive() && !p->IsMounted() && !p->IsInFlight()
                && !p->HasStealthAura())
            {
                bool const formOk = p->getClass() != CLASS_DRUID || p->GetShapeshiftForm() == FORM_CAT || p->GetShapeshiftForm() == FORM_BEAR
                    || p->GetShapeshiftForm() == FORM_DIREBEAR;
                Unit* target = p->GetSelectedUnit();
                if (formOk && target && target->IsAlive() && target->IsInCombat() && p->IsValidAttackTarget(target)
                    && p->GetDistance(target) <= AC_OPT(float, "AutoCast.DisengageRange", 40.0f)
                    && !(p->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && p->GetVictim() == target))
                {
                    p->Attack(target, true);
                    st.ourSwing = true;                 // so the rotation's disengage ends this swing when the target is gone
                    if (AC_OPT(bool, "AutoCast.Debug.Retarget", false))
                        LOG_INFO("module", "AutoCast retarget: {} started attacking {} (it is in combat)", p->GetName(), target->GetName());
                }
            }
        }

        st.retargetMs += diffMs;
        if (st.retargetMs < AC_OPT(uint32, "AutoCast.Retarget.IntervalMs", 1500))
            return;

        if (!p->IsInCombat() || !p->IsAlive())
            return;

        // same rule as the rotation and the swing start above: no retarget while mounted, in flight or in stealth
        if (p->IsMounted() || p->IsInFlight() || p->HasStealthAura())
            return;

        Unit* sel = p->GetSelectedUnit();
        if (sel && (sel->IsAlive() || p->IsFriendlyTo(sel)))
            return;                                     // a living enemy, or a friend the player picked on purpose: leave it

        bool const dbg = AC_OPT(bool, "AutoCast.Debug.Retarget", false);
        // why nothing was sent, logged once per change of reason (debug only), so a missed retarget can be explained from Server.log
        auto skip = [&](uint8 why, char const* text)
        {
            if (dbg && st.retargetWhy != why)
                LOG_INFO("module", "AutoCast retarget: {} needs a target but nothing sent: {}", p->GetName(), text);
            st.retargetWhy = why;
        };

        WorldSession* ses = p->GetSession();
        if (!ses || !sWorld->getBoolConfig(CONFIG_WARDEN_ENABLED))
        {
            skip(1, "Warden is off");                   // GetWarden() is a null dereference when Warden is off
            return;
        }
        Warden* w = ses->GetWarden();
        if (!w || !w->IsInitialized())
        {
            skip(2, "Warden not initialized for this client yet");
            return;
        }
        if (w->IsCheckInProgress())
        {
            skip(3, "a Warden check is still waiting for the client's answer");
            return;                                     // try again next tick; never interrupt a running cycle
        }

        st.retargetMs = 0;
        st.retargetWhy = 0;
        // after a pick, also start the melee swing (/startattack) for melee profiles; AutoCast.Retarget.StartAttack = 0 turns it off
        bool const attack = AC_OPT(bool, "AutoCast.Retarget.StartAttack", true) && st.profile && st.profile->meleeAutoAttack;
        uint16 const id = PAYLOAD_BASE + (dbg ? 1 : 0) + (attack ? 2 : 0);
        WardenPayloadMgr* mgr = w->GetPayloadMgr();
        if (!mgr->GetPayloadById(id))
        {
            std::string const lua = BuildLua(attack, dbg);
            if (lua.size() > 255 || !mgr->RegisterPayload(lua, id))
                return;                                 // never send a payload the packet format cannot carry
        }
        // a cycle that still had leftover checks from the 500 byte packet cap does not load queued payloads (WardenWin::RequestChecks), so a payload can
        // wait in the queue: never queue a second copy, or stale retargets pile up and fire later
        auto const& queued = mgr->QueuedPayloads;
        bool const alreadyQueued = std::find(queued.begin(), queued.end(), id) != queued.end();
        if (!alreadyQueued)
            mgr->QueuePayload(id, true);
        if (dbg)
            LOG_INFO("module", "AutoCast retarget: {} in combat, selected {} -> payload {} {} (queue length {})", p->GetName(), sel ? "a dead enemy" : "nothing",
                id, alreadyQueued ? "was already queued" : "queued", mgr->GetPayloadCountInQueue());
        w->ForceChecks();
    }
}
