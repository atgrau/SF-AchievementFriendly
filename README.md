# Achievement Friendly (SFAF)

![Achievement Friendly 1.0](images/title_1.0.png)

**[Website](https://atgrau.github.io/SF-AchievementFriendly/)** · **[Nexus Mods](https://www.nexusmods.com/starfield/mods/19349)** · **[Download 1.0](https://github.com/atgrau/SF-AchievementFriendly/releases/tag/v1.0)**

Keeps Starfield achievements enabled with the mods **you authorize**, one by one, in a configurable list. With anything else, the game disables them as always.

## Not a blanket unlocker

Achievement enablers usually remove the check of the game, so everything passes. SFAF keeps the check and only answers for the mods in your list:

| What is active | Achievements |
|---|---|
| Only mods in your list | Enabled |
| Achievement friendly Creations, alone or with mods in your list | Enabled |
| Any mod that is not in your list, even a single one | Disabled by the game |
| Console commands that the game penalizes | Disabled by the game |
| A save already marked as modded | Disabled by the game |

The list is empty when you install it: nothing is authorized until you write its name.

SFAF cannot know what a mod does. It trusts your list, so authorize only mods that you consider fair.

### What it does not touch

- **Console commands.** Their detection is not intercepted. A command that disables achievements in the base game still does, and still marks the save.
- **Saves already marked as modded.** They are not cleaned or repaired.
- **The missing content warning** when you load a save that needs a mod you no longer have.
- **Achievements themselves.** It does not unlock any: you still have to earn them.
- **Files of the game.** Changes are made in memory, and removing the mod removes them.

If something is not as expected (another game version, a missing or wrong configuration file, a plugin list that cannot be read), SFAF does nothing and the game decides.

## Requirements

- Starfield **1.16.244** on Steam. With any other version it does nothing, and the log says so.
- [Starfield Script Extender (SFSE)](https://sfse.silverlock.org/) 0.2.21.
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256), with the file for 1.16.244.

## Installation

1. Download the [latest release](https://github.com/atgrau/SF-AchievementFriendly/releases/latest) and install it with a mod manager, or copy its `SFSE` folder to the game's `Data` folder.
2. Remove any other achievement enabler. They let every mod pass, so your list would have no effect.
3. Write your mods in `Data\SFSE\Plugins\SFAF.ini`.
4. Start the game with `sfse_loader.exe`.

## Configuration

```ini
[General]
enabled = true

[Mods]
OutOfStock.esm
FastTravelRestrictions.esm
AnotherMod.esm = <SHA-256 of the file>
```

- One mod per line, with its exact file name and extension. Upper and lower case are the same. There are no wildcards.
- Every active mod that the game counts must be in the list.
- Achievement friendly Creations do not need to be there: SFAF recognizes them with the catalog of the game.
- The SHA-256 is optional. With it, only that exact version of the file is authorized, and an update has to be authorized again.
- The file is read once, when the game starts. With any error in it, no mod is authorized.

Like the game, SFAF only looks at plugins (`.esm`, `.esp`, `.esl`). Mods without one, such as loose textures or other SFSE plugins, do not count for either.

## Log

`Documents\My Games\Starfield\SFSE\Logs\SFAF.log` shows what was decided about each plugin, and why:

```
SFAF 1.0.0 - game 1.16.244, SFSE 0.2.21
SFAF.ini: 1 mod(s) in the list
Hook: installed
[OK] sfta01.esm - achievement friendly Creation
[OK] OutOfStock.esm - in the list
[NO] Other.esm - not in the list
     sha256 = "..."
Result: 1 plugin(s) not allowed, the game's answer is not changed
```

If everything is authorized, the last line is `Result: filter applied, ...`.

## Uninstallation

Remove `SFAF.dll` and `SFAF.ini`. From then on, the game treats your mods as always: playing and saving with them marks the save as modded.

## Technical overview

The game asks one function whether the active plugins count as mods. SFAF redirects 27 of the 30 calls to it. The original function always runs first, and its "modded" answer only changes to "not modded" when every plugin behind it is authorized. The marks for console commands and modded saves are kept elsewhere, and SFAF never writes them.

When everything is authorized, the game also skips the "achievements will be disabled" warning and the question about a different mod order when loading a save.

Details, with the addresses and what each call does: [sfse/docs/GAME.md](sfse/docs/GAME.md).

## Building from source

See [sfse/README.md](sfse/README.md).

## Project structure

```
sfse/       SFSE plugin: source, tests, default configuration and technical notes
images/     Mod page images
docs/       Website
release/    Packaged release
```

## Credits

- [SFAE - Starfield Achievement Enabler](https://github.com/server-imp/SFAE), by server-imp (MIT), the starting point of the first version.
- SunBeam, for the [research](https://fearlessrevolution.com/viewtopic.php?f=29&t=25679) behind SFAE.
- The SFSE team, and meh321 for Address Library.

## License

[MIT](LICENSE).
