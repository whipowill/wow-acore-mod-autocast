# AutoCast: design notes (2026-11-26)

## 1. Goal and hard rules
A server-side module that **controls combat only**: which spell to cast and when, "perfectly optimized".
It **never** moves, faces, picks or changes the target on the SERVER (druid shapeshifting is the one allowed extra, see §5d; the optional client-side retarget is §5e). The player selects the target and drives movement.
A chat command turns it on and off per player (`.autocast`).

## 2. Why server-side, not an addon
The 3.3.5 client only allows spell casting from a hardware event (keypress/click). Addon code cannot loop and cast.
The usual client workarounds are an external key-presser (an AutoHotkey script) or injecting into the
client (DLL bots such as C-Rotation), which are outside the sandbox. A module sidesteps the rule because the server casts.
An addon can still be the UI later (button/status), talking to the module through chat/addon messages.

## 3. What exists already (searched 2026-11-26)
- No ready-made "auto-rotation for a human player" AzerothCore module was found.
- `mod-playerbots` / NpcBots: AI for *bots*. NpcBots' class AIs (`src/server/game/AI/NpcBots/bot_<class>_ai.cpp`) are hand-written,
  `Rand() < N` probabilistic, written for a `Creature` and for "good enough", not optimal. Useful as plumbing reference
  (`bot_ai::doCast` does LOS/interrupt checks, rank lookup via `GetSpell()`), not as the rotation source.
- Eluna forum: `player:CastSpell` from Lua works but one thread reports no client cast bar; same code path as the C++ call here
  (`Unit::CastSpell -> Spell::prepare`). To verify in testing (see §7).
- **wowsims/wotlk** (Go, open source, https://github.com/wowsims/wotlk): a WotLK combat simulator with per-spec **Action Priority
  Lists (APL)** presets (JSON). This is the best available source of *optimal* priorities for 3.3.5 specs. SimulationCraft's APL model
  (also used by Hekili/HeroRotation) is the same idea.
- Client-side helpers (Ovale, Hekili-style, RotaCast) only suggest the next spell; they cannot cast.

## 4. Architecture (as built)
```
OnPlayerUpdate(player, diff)  ──every TickMs──►  Engine::Tick
    uses: player->GetSelectedUnit()   (READ ONLY: never sets a target)
    1. bail: dead / mounted / flying / already casting or channeling
    2. victim = selected unit, must be alive + attackable
    3. optional melee auto-attack (player->Attack(selected)); only when already in melee range
    4. profile = (class, talent tree with most points)   (refreshed every 2 s, handles respec/dual spec)
    5. walk the profile's action list in order; first action whose conditions hold AND which the core would accept wins
         - rank: highest known rank of the base spell (SpellMgr chain)
         - castability: HasSpellCooldown, GCD, cast-time-while-moving skip, then a throwaway Spell::CheckCast
           (so a failed attempt never spams the player with red error text/sound)
    6. player->CastSpell(target, spellId)   — one decision per tick
```
A profile is **data**: `{class, tree, name, meleeAutoAttack, [Action{spell, aim, conditions[], note}]}`.
Conditions (Engine.h): target hp %, own hp %, main-power amount, self/target aura present/missing/stacks/time left,
combo points. `EnemiesNearTargetAtLeast` (AoE) is declared but **not implemented** (always false).

## 5. "Perfectly optimized": what that actually takes
A flat priority list is only as good as its conditions. Real optimality depends on gear (haste/crit breakpoints), talents, glyphs,
fight length and target count. Plan:
1. Treat wowsims APL presets as ground truth per spec. Write a converter (`tools/apl2profile`, one-off script, output = `Profiles.cpp`
   entries or a data file) so profiles are regenerated, not hand-typed.
2. Extend the condition set only as the APLs require (cooldown remaining, DoT clip windows, pooling for a proc, "cast X if Y will be
   ready within N ms", haste-dependent GCD, trinket/cooldown use, AoE target counts).
3. Do not hand-invent priorities. Where the sim has none, leave the spec without a profile (the command says so and stays OFF).
4. Cooldown *usage* (Heroism/trinkets/major CDs) is a policy choice (burst on boss vs always); expose as config before adding.

### 5b. What is ported (2026-11-26, sources read from wowsims/wotlk master by subagents; reports are paraphrased, not verbatim)
All 10 classes. Tree order is the talent UI order. Healing specs have only an opt-in AoE pulse (§5d); Subtlety Rogue, Holy Paladin and Discipline Priest are NOT from the sim (it has no list): hand-written standard builds, ids marked [mem] to verify in game (added 2026-11-26). Every class/tree now has a profile (30).
| Class / spec | Source | Left out of the port |
|---|---|---|
| Warrior Arms / Fury / Prot | `ui/warrior/apls/{arms,fury}.apl.json`, `ui/protection_warrior/apls/default.apl.json` | stance dancing (Rend/Overpower sequences), Cleave/AoE, cooldowns/potions/trinkets, prepull, HS swing-timer gating (Arms) |
| Druid Feral (Cat + Bear, one profile) | `sim/druid/feral/rotation.go` (hard-coded), `ui/feral_tank_druid/apls/default.apl.json` | Omen/clearcast, Berserk, FF timing, energy pooling, Rip/Roar clip math (thresholds instead), Bear "wait for Mangle" holds |
| Druid Balance | `ui/balance_druid/apls/p4_starfire_glyph.apl.json` | Moonfire eclipse-fishing branch (needs Eclipse ICD state), Force of Nature, items |
| Hunter BM / MM / SV | `ui/hunter/apls/{bm,mm,sv}.apl.json` | aspect swaps (player's job), Explosive Trap weaving (needs placement), cooldowns, Explosive Shot R3 downrank |
| Mage Arcane / Fire / Frost | `ui/mage/apls/{arcane,fire,frost}.apl.json` | Improved Scorch refresh (would spam Scorch without the talent), Fire Blast/Scorch end-of-fight, cooldowns |
| Death Knight Blood / Frost / Unholy | `ui/deathknight/apls/{blood_dps,frost_uh_pesti,unholy_dw_ss}.apl.json` | presences, Blood Tap, Dancing Rune Weapon, Gargoyle/Army/ERW, Unholy Frenzy, AoE (DnD, Blood Boil); several sim conditions were unreadable; **Blood tank list was not read**, a tanking Blood DK gets the DPS list |
| Rogue Assassination / Combat | `ui/rogue/apls/{mutilate,combat}.apl.json` | Vanish/Cold Blood/Blade Flurry/Killing Spree/Adrenaline/Tricks (cooldown policy), openers; Subtlety has no sim list |
| Paladin Ret / Prot | `ui/retribution_paladin/apls/default.apl.json`, `ui/protection_paladin/apls/default.apl.json` | seals/auras (player's job), cooldown waits, an unnamed spell 67485 in the Ret list |
| Priest Shadow | `ui/shadow_priest/apls/default.apl.json` | Shadow Weaving stack gating on SW:P, Shadowfiend/Dispersion/Inner Focus, channel clipping, end-of-fight dumps |
| Shaman Elemental / Enhancement | `ui/elemental_shaman/apls/default.apl.json`, `ui/enhancement_shaman/apls/phase_3.apl.json` | all totems, Bloodlust, Elemental Mastery, Feral Spirit, Chain Lightning (AoE) |
| Warlock Affliction / Demonology / Destruction | `ui/warlock/apls/{affliction,demo,destro}.apl.json` | **curses** (a curse here could overwrite the one the player chose), pets, Metamorphosis, Infernal, Curse of Doom |
Spell names are NOT in the sim files, only ids; names in the rotation files (`rotations/*.json`; until 2026-11-28 they were the C++ lists in `Profiles.cpp`) are mine. On 2026-11-26 EVERY id in them was checked against the game's own `Spell.dbc` (the id exists, with the expected name and rank); ids tagged `/*dbc*/` did not come from the sim files. What a spell actually does in game, and whether the order plays well, is still a matter of testing.
(healing pulses, druid forms/Healing Touch, Predatory Swiftness, Auto Shot) and need checking in game. Cooldowns/potions/trinkets are deliberately never used (the player presses those).
Not read: the "+ Sunder" warrior variants, Balance P3/Focus Glyph, Enhancement WF/FT variants, `sim/warrior/*`, tank DK/paladin variants beyond the default.
The sim's Heroic Strike/Maul/Cleave are "queue on next swing"; how the core treats re-casting one that is already queued is untested.

### 5c-pre. Targets and what a "selected target" means
**It never starts a fight (design rule, 2026-11-26):** `AutoCast.OnlyInCombat` defaults to 1, so nothing happens until the player is already in combat; the player pulls by hand.
This also holds back druid auto-shift into a form and a healer's first pulse until combat starts.
The module only acts when the player has a valid target selected: a hostile target runs the profile's rotation, a friendly target runs its healing pulse (if any).
Self-only actions (form changes, buffs) also wait for a selected target. It never selects or changes a target.

### 5d. Druid form management and healer pulses (2026-11-26)
Requirement: druids need rage/energy management and shifting handled (modelled on a NoShift-style druid addon), and AoE-heal healers should be able to
"pulse" on a selected friendly target (a typical keyboard rotation just spams Wild Growth). Both are **config switches** (`AutoCast.Druid.*`, `AutoCast.Heal.AoePulse`), all in `conf/AutoCast.conf.dist`.
This amends the earlier rule "never moves/targets/shapeshifts": shapeshifting is now allowed, config-gated, for the feral profile only.
- **AutoShift** (default off): feral druid with a hostile target but no form enters Cat (or Bear with `PreferBear`, switch `.autocast bear`).
- **Bearweave** (default off): cat -> bear at energy <= 30, bear -> cat at rage <= 15, never leaving a form before `MinFormMs`. The numbers come from the NoShift README macro
  ("energy > 30 blocks", "rage > 15 blocks"); that README also has a line "energy < 90" in the bear->cat half that I could not map to a server-side rule, so it is NOT used. **Needs confirmation of the weave intent.**
- **PredatoryHeal** (default off): on a Predatory Swiftness proc below `BelowPct` health, cancel the form and cast Healing Touch on self (the addon's "Predatory Strikes" macro).
- NoShift's other macro, **powershifting** (reshift into the current form for Wolfshead Helm energy), is NOT implemented: casting the form you are already in toggles it off, and I have not worked out the core's behaviour. NoShift's "never during GCD / while stunned" rules are satisfied by the core's cast validation.
- Not implemented: breaking snares/roots by shifting.
- **AoE pulses** (since 2026-11-28 they run at all times while the player is in combat: from the selected friend, else from the player; `PulseProfile` / pulse block in `Engine.cpp`): Druid Restoration = Wild Growth, Priest Holy = Circle of Healing then Prayer of Healing, Shaman Restoration = Chain Heal. Holy Paladin/Discipline have none. The player selects whom; the module just pulses on cooldown.

## 5e. Auto retarget (client side, through Warden; amends the "never targets" rule, 2026-11-28)
The server still never sets a target. Two separate parts live in `RetargetTick` (`src/Retarget.cpp`), both behind `AutoCast.Retarget.Enable` (dist default 0, live config 1):
1. **Server-side swing start (every 250 ms, no Warden needed):** melee profiles (a druid only in Cat / Bear), alive, not mounted / stealthed, with a living hostile target that is in combat with anyone, within `AutoCast.DisengageRange`, and not already swinging at it -> `p->Attack(target, true)` (= `/startattack`; never moves or turns). `AutoCast.Retarget.StartAttack = 0` turns it off. `Engaged()` (Engine.cpp) uses the same switch so the rotation of ANY profile starts on such a target.
2. **Client-side pick (Warden):** only when the player is **alive, in combat, and not mounted / in flight / stealthed** AND has no target or a dead enemy selected (a living enemy, or a friend, is never replaced). At most one try per `AutoCast.Retarget.IntervalMs` (1500) and never while a Warden check is unanswered. The server queues a Lua payload with
`WardenPayloadMgr` (ids 9101..9104 = 9101 + 1 with `AutoCast.Debug.Retarget` chat output + 2 with `StartAttack()` for melee profiles, built by `BuildLua`; 206 / 233 / 221 / 246 bytes of the 255 allowed) and calls `ForceChecks()`.
The client runs `TargetNearestEnemy()` up to 8 times, keeps the first target that is alive, attackable and already in combat, else `ClearTarget()` (so it never starts a fight). Debug output is `rt>NAME` only when a target was found; "nothing found" prints nothing.
There is no server-side auto target any more (`PickAutoTarget` / `AutoCast.AutoTarget*` were removed): when your target dies the fight ends (`disengage`) until you or this retarget pick another.
Hard limits found in the core (`WardenWin.cpp`): a payload is written with a ONE-BYTE length, so max **255 bytes**; a packet is capped at 500 bytes and a cycle that starts with
carried-over checks does not load queued payloads, hence `Warden.NumMemChecks = 0` and `Warden.NumOtherChecks = 0`. Needs `Warden.Enabled = 1`, `Warden.NumLuaChecks >= 1`, a Lua row in `warden_checks`
(table in `README.md`, section "Recommendations"). It is skipped (and, with `AutoCast.Debug.Retarget = 1`, logged once per reason) when Warden is off, not initialized for that client yet,
or a check is still waiting for the client's answer. Known limit: the Tab-style call can miss mobs behind you / off screen. Ideas not done: pick the enemy a party member or bot
is targeting; focus first (players do that with a macro); retarget also out of combat.

## 5c. Alternative considered: a client-side DLL (idea, 2026-11-26)
Possible on a private server (the client can call its own protected casting functions once injected), and it would see exact client state, but:
needs reverse-engineered offsets for build 12340 and a Windows toolchain; each friend must install it; breaks on client patches;
and the rotation logic is the same either way. The profile data here is deliberately separate from the executor, so it could drive a DLL/AHK later.
Server-side stays the plan unless the cast-bar/auto-attack tests in §7 fail.

### 5e. Auto fishing (2026-11-26)
`src/Fishing.cpp`. Searched first: no AzerothCore server-side auto-fishing module exists (only client addons like Fishermans Friend and screen-reading bots like jsbots/AutoFish, WoWFishBot).
**Behaviour (2026-11-26): the player casts into the water; AutoCast auto-engages on seeing the player's own Fishing channel (pole equipped), collects each bite and recasts; it disengages on movement, pole removed, or 10 s unable to recast (`AutoCast.Fish.AutoEngage/GiveUpMs`). The chat command `.autofish on|off|status` (alias `.autocast fish ...`) only enables/disables the feature (owner, 2026-11-26); there is no self-casting mode.**
Design: cast Fishing (best known rank 7620/7731/7732/18248/33095/51294) when a pole is equipped, no combat, and the core's own check allows it (facing fishable water);
detect the bite as the bobber's loot state READY (what the core sets when it plays the splash); after `ReactMs` call `GameObject::Use` (identical to the client's click);
recast after `RecastDelayMs`. Loot goes to the client the normal way (`SendLoot`): turn on the game's **Auto Loot** option, otherwise the loot window stays open and fishing waits for it.
Server-side looting (taking the items without the client) is NOT implemented. Lures/bait, fishing hats and junk filtering are not handled. Untested: whether the server-started channel shows the bobber/cast bar correctly (same open question as §7).

## 6. Next steps (in order)
1. Compile it into your AzerothCore build (`modules/` folder, re-run cmake).
2. Test the plumbing with the DEMO Fury profile on a test character (§7).
3. Write the APL converter and generate first real profiles for the classes you play.
4. AoE awareness (grid search for enemies near target), interrupts/dispels as optional config, ranged-class `Shoot`/Auto Shot handling.
5. Optional addon: status icon + toggle button that sends `.autocast`.

## 7. Known risks / things to verify FIRST (nothing here has been compiled)
- `Spell` is created on the heap only for `CheckCast`; confirm `CheckCast`/`m_targets` are accessible and that constructing/deleting a
  probe `Spell` has no side effects (spell mods, cooldown start). If not, replace with explicit checks (power, range, LOS, aura state).
- Does a server-initiated `CastSpell` on a Player show the cast bar and animation for cast-time spells? (Eluna reports no bar; C++ may differ.)
- Auto-attack: `Unit::Attack` from the server vs the client's own swing start; check the client shows "attacking" and that it doesn't fight the client's toggle.
- Facing/range failures are expected and just skipped; confirm no error spam reaches the client.
- Anti-cheat/fairness: server-side casting is invisible to Warden but is automation; fine for a private server; the operator's call.
- Performance: a tick per online player every 100 ms; trivial for a small server, revisit if many players enable it.
