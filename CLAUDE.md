# CLAUDE.md: notes for Claude sessions working on the AutoCast module

(The maintainer edits `README.md` themselves: do NOT edit it without being asked. Keep notes here.)

## Workflow
- Never commit or push.
- `conf/AutoCast.conf.dist` is the documented config; keep it in step with the `AC_OPT` / `NumOpt` keys in `src/`.
- **The rotations are data, not code:** `rotations/<class>.json` (read by `src/Profiles.cpp` at server start, no compile needed; format in `rotations/README.md`). Edit those, not C++. After a change run `python3 rotations/validate.py` (must say 0 errors) and `python3 docs/rotations/generate.py` (regenerates the per-class pages in `docs/rotations/`). Adding a new `Cond` / `CfgFlag` / `CfgNum` in `Engine.h` also needs its name added to the tables at the top of `Profiles.cpp` (a `static_assert` fails the build if you forget) and to `rotations/validate.py`.
- Edit with small scripts that assert each anchor text occurs exactly once; check brace / paren balance after editing a .cpp. Relative paths: run from this folder.
- Changes are only known to work once compiled and played: do not claim a change works from reading the code.

## Rules
- The server never moves, faces or targets for the player. Exception: retarget asks the CLIENT (Warden Lua) to pick a target.
- The maintainer reports "it works / it doesn't" and will not read logs or run diagnostics in combat. All `status` commands were removed on purpose: do not add them back.
- Answer a question with an answer. Do not change code on a hypothesis ("maybe the issue is ...") or a question: ask first. Several of these were reverted.
- Never mention the reagent bank / `.deposit` in docs or chat text: the option is called "trade" (trade materials).
- Druid switch commands live under `.autocast druid <switch>`; all switches are saved per character; config entries are only the starting defaults (decided, leave it).
- Chat text: WoW chat treats `|` as an escape (`|t`, `|h`, `|c` ...). A literal pipe in any `PSendSysMessage` must be `||`.

## Gotchas
- `CfgFlag` (Engine.h) numbers are stored in the characters DB (`autocast_flags.flag`): ONLY APPEND, never delete or reorder (0 AutoShift, 1 PreferBear, 2 Bearweave, 3 PredatoryHeal, 4 AoePulse, 5 SingleTarget, 6 SnareShift, 7-10 AutoLoot master / grey / trade / all). The `FLAGS` table in Engine.cpp must match entry for entry; same for `CfgNum` and the `NUMS` table.
- `AC_OPT(T, "key", def)` is a lambda with a static: the key must be a literal. For a runtime key use `sConfigMgr->GetOption<T>(key, def)`.
- Decided against a `.retarget` chat command (2026-11-28, owner: a design mistake): it would run through Warden, so it cannot be instant, and a client macro does the same job faster. Do not add it back.
- Retarget.cpp has TWO parts: a server-side `p->Attack()` swing start (250 ms, needs no Warden) and the Warden Lua pick (only alive + in combat + no target / dead enemy). See `docs/DESIGN.md` §5e. `AutoCast.Retarget.Enable` is the master switch for both.
- Healing is mostly OFF by default: `AutoCast.Heal.SingleTarget = 0` and `Druid.PredatoryHeal = 0`; only `Heal.AoePulse = 1` is on. The README must not say "never heals": healer lists exist, they are config-gated.
- Warden payload (Retarget.cpp): at most 255 bytes (one-byte length, see WardenWin.cpp), a packet is capped at 500 bytes and a cycle that starts with carried-over checks does not load queued payloads, hence `Warden.NumMemChecks = 0`, `Warden.NumOtherChecks = 0`. Needs `Warden.Enabled = 1`, `NumLuaChecks >= 1`, a Lua row in `warden_checks`.
- Casting the form you are already in CANCELS it. SnareShift / bearweave remove the form aura and cast at once; the duplicate-press guard drops the player's own press for the same form for `AutoCast.Druid.DuplicateFormMs`.
- Druid in no form with an enemy selected is on the Balance list unless AutoShift is on and the Feral tree is detected (`RefreshProfile` in AutoCast.cpp).
- `Engaged()` (Engine.cpp) decides when the rotation may start: own combat, attacking the target, target in combat with you, a hostile target in combat with anyone (`Retarget.StartAttack`), a friend in combat (`EngageWhenFriendInCombat`). The healer AoE pulse (`PulseProfile` block in `Tick`) runs whenever the player is in combat, from the selected friend or from self, no health check.
- Loot: `.autoloot` remembers corpses you got kill credit for and loots them once within 5 yards, via SendLoot + the core handlers (AutoFish does the same), never in combat or stealth. Range-free "pull" was offered and declined.
- Spell ids checked against the client Spell.dbc: Cat Form 768, Bear Form 5487, Dire Bear Form 9634.

## Open items
- Bearweave (now its own block in `Tick`, like SnareShift, 3 s `WaitMs`, mana floor `ShiftMinManaPct`): never seen working.
- AutoShift "sometimes does nothing": the mana floor was removed; other causes possible (switch off after a relog before saving existed, Feral tree not detected, no hostile target, 1 s pause).
- "Does AutoCast block my own casts?": answered: works fine. The client sends a new cast mid-cast as an interrupt (it does not block it), and `InterruptOwnCastOnPress` / `HoldEarlyCasts` handle the server side. No /stopcasting macro or addon needed. Debug lines (HELD / SENT / INTERRUPTED / duplicate DROPPED) stay available with `AutoCast.Debug = 1`.
- Healer pulse, duplicate-form guard, `.autoloot` (does the loot window flash?): untested.
- Offered, not decided: retarget also when you are out of combat with a dead target selected; `AutoCast.PlayerInputPauseMs` 1000 -> ~400.
- `AutoCast.Debug = 1` and `AutoCast.Debug.Retarget = 1` are noisy (retarget has its own switch): leave both at 0 for normal play.
- SKIP IMMUNE (2026-12-25, `WastedOnImmune` / `TargetIsImmune`, `AutoCast.SkipImmune.Enable`): a row aimed at the enemy is skipped when the core says the target is immune to the spell, or, for a "keep it up" row, to all its auras, or, for a pure damage spell, to that damage. Also covers harmful self-aimed rows (Consecration); area spells pass with 2+ enemies near; Auto Shot / Shoot are exempt. Found with Serpent Sting. NO-REPEAT stays as the net for resists and scripted refusals. Not compiled or played yet.
- NO-REPEAT (Engine.cpp, `AutoCast.NoRepeat.*`): a "keep it up" row (any `TargetAuraMissingMine` / `TargetAuraRemainingBelowMs` / `TargetAuraRemainingBelowAnyMs` condition) that fired at a target and whose aura did not show waits `HoldMs`, doubling each miss up to `MaxMs`, per target and row (`State::RefreshTry`, row identity = the `Action` address, so profiles must stay alive: they are static). `seen` is set from the same aura lookup the conditions use. Found with Demoralizing Roar on Shattered Halls mobs that never take it. Stack rows (`TargetAuraStacks*`) are NOT guarded on purpose: stacking casts are meant to repeat.
- OPENER (`Cond::Opening`, `AutoCast.Opener.Enable`, 2026-12-24): cast-time spell first when nobody is in combat yet. `State::openedTarget` / `openedAtMs` stop a second opener while the first bolt flies (set when an own cast completes, or at once for instants). Rows: priest, mage (Fire), warlock (Affliction, Demonology), druid (caster), shaman (not Enhancement), paladin (Exorcism). Not compiled or played yet.
- TRAVEL ASPECTS (2026-12-27, owner's request; `Tick`, `AutoCast.Hunter.CancelTravelAspects`): a hunter's own Cheetah / Pack is removed on every tick in combat, before all pauses (stealth, casting, player input). Does not put another aspect on. Not compiled or played yet.
- PRIEST SHIELD (2026-12-24): Power Word: Shield on yourself, first row of both priest lists, `PRIEST_SHIELD_PCT`, same pattern as Barkskin. Not compiled or played yet.
- HUNTER'S MARK (`Cond::TargetWorthIt`, 2026-12-25, owner's request): only the "nearly dead" and "trivial" half of `DebuffWorthIt`, for debuffs that help against any target. Not compiled or played yet.
- DEBUFF CHECKS (`Cond::DebuffWorthIt`, Engine.cpp, `AutoCast.Debuff.*`): Demoralizing Roar (druid), Demoralizing Shout and Thunder Clap (warrior) have it in `when`. Skips casters (creature `unit_class` mage / priest / warlock, or a player of those classes), targets under `MinTargetHpPct`, targets `TrivialLevels`+ below you; always true with `EnemiesAlways`+ enemies near. Not compiled or played yet (2026-12-12). Faerie Fire (Feral) (cat and bear rows) has it too since 2026-12-19 (owner's request): no point spending a global on a trivial or dying mob. Moonkin / Tree Faerie Fire (770), Sunder, Rend, Lacerate, Mangle are NOT gated on purpose (they help against any target).
