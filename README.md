# AutoCast for Azerothcore

A module for Azerothcore to automate combat rotations, performed on the server instead of the client.

**This is experiemental and my ability to test all classes is limited. Any help is appreciated to fine-tune this module.**

Gives automation abilities to players w/out anyone needing a hacked client to use it.

## Features

- **AutoCast** - let the game handle combat while you manage movement and heals
- **AutoFish** - go afk for a while and let the game keep casting your reel
- **AutoLoot** - quick loot bodies as you slay them w/out having to click

All features are configurable both in server config and on a per-player chat command setting.

## AutoCast

Will never move your character, never cast single-target healing spells, and never cast spells w/ cooldowns greater than 1 minute.

```
.autocast
.autocast [on|off|toggle]
.autocast debug [on|off|toggle|default]
.autocast help
```

See the [documentation](docs/) for more information about class rotations. The config allows AutoCast for healers but I found it best to let them do their own thing w/out it turned on.

**One potential problem for players is AutoCast competing for submitting casts into the queue.** AutoCast handles this by saving what the player sends and inserting it immediately into the next queue slot.

### AutoTarget

AutoCast will engage under any of the following conditions:

- You are in combat
- You select an enemy who is in combat
- You select a friend who is in combat

AutoTarget will change your target to nearest enemy under the following conditions:

- You are in combat
- You have no target
- You have a target who is dead

AutoTarget will only choose an enemy who is also in combat, so it will never pull adds.

Neither AutoCast nor AutoTarget will function if you are mounted or stealthed.

### Druid Friendly

Extra commands just for druids.

```
.autocast druid bearweave [on|off|toggle|default] // weave Cat <-> Bear by energy / rage
.autocast druid autoshift [on|off|toggle|default] // with a target and no form, enter Cat Form
.autocast druid bear [on|off|toggle|default] // AutoShift enters Bear Form instead of Cat Form
.autocast druid snareshift [on|off|toggle|default] // break snares w/ shapeshift
.autocast druid predatoryheal [on|off|toggle|default] // use Predatory Swiftness proc
```

## AutoFish

When you cast your rod the server will keep casting, until you move.

```
.autofish
.autofish [on|off|toggle|default]
```

## AutoLoot

When you kill a creature the server will loot it for you.

```
.autoloot [on|off|toggle]
.autoloot grey [on|off|toggle|default] // also grey items (default on)
.autoloot trade [on|off|toggle|default] // also trade materials (default on)
.autoloot all [on|off|toggle|default] // also every other item (default off)
```

## Warden Requirements

One feature of this module is AutoTarget which is used to automatically change targets as mobs die, etc.  This target shifting is a client-side command only made possible by injecting Lua code into the client via Warden.  So in order for that to work, you have to include the following settings in your ``worldserver.conf`` file:

| Setting | Value | Why |
|---|---|---|
| `Warden.Enabled` | `1` | Warden is the channel that carries the script. Off = retarget does nothing (log: "nothing sent: Warden is off"). |
| `Warden.NumLuaChecks` | `1` or more | The script rides in a Lua check slot of a Warden cycle; `0` means it is never loaded. |
| `warden_checks` table (world DB) | at least one Lua check row (the stock database has them) | The script is only loaded while the Lua check pool is not empty. |
| `Warden.NumMemChecks` | `0` (recommended) | A Warden packet is capped at 500 bytes. Checks that do not fit are carried over, and a cycle that starts with carried-over checks does NOT load the script, so retargets were skipped every other time with the defaults (3 memory + 7 other checks). |
| `Warden.NumOtherChecks` | `0` (recommended) | same reason |
| `Warden.ClientCheckFailAction` | `0` (recommended) | log only: a failed check never kicks or bans. |

## License

This module is released under the [GNU Affero General Public License v3.0](LICENSE) (AGPL-3.0), the same license most AzerothCore modules use. You may use, modify and share it, but if you run a modified version on a server you must make your changes available under the same license.

## External Links

- [WoWSims WotLK simulator](https://wowsims.github.io/wotlk/) - the rotation simulator the priority lists were ported from
- [WoWSims WotLK source code](https://github.com/wowsims/wotlk) - the repository, including the per-spec priority lists
- [AzerothCore](https://www.azerothcore.org/) - the server this module is written for
- [AzerothCore module guide](https://www.azerothcore.org/wiki/create-a-module) - how modules work
