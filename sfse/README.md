# SFAF: SFSE plugin

Source of the plugin. What it does and how to install and configure it is in the [main README](../README.md). What it uses from the game is in [docs/GAME.md](docs/GAME.md).

## Building

Visual Studio 2026 with "Desktop development with C++" (toolset v145). Nothing else is needed. With Visual Studio 2022, change `v145` to `v143` in `SFAF.vcxproj`.

    .\build.bat
    .\build.bat test "C:\Program Files (x86)\Steam\steamapps\common\Starfield"

The plugin is written to `build\SFAF.dll`. The second command also runs the tests. `Starfield.exe` is only read: it is neither run nor modified.

## Source

| File | What it does |
|---|---|
| `main.cpp` | Loads the plugin and joins the rest |
| `game.cpp` | Everything that depends on `Starfield.exe`: verifies it and redirects the calls |
| `filter.cpp` | Replacement of the check of the game |
| `policy.cpp` | Decides which plugins are authorized. Knows nothing about the game |
| `config.cpp` | Reads `SFAF.ini` |
| `catalog.cpp` | Finds the achievement friendly Creations in `ContentCatalog.txt` |
| `address_library.cpp`, `hash.cpp`, `log.cpp` | Address Library, SHA-256 and log |

If a plugin is both in `Data` and in `Documents\My Games\Starfield\Data`, there is no way to know which one the game loads. Its SHA-256 is not calculated then, and if the list requires it, it is rejected.

## Testing in the game

Use a new character and disposable saves. Restart the game after every change.

| # | Test | Expected |
|---|---|---|
| 1 | Only authorized mods: new game, save, load | Log: `Result: filter applied...`. Achievements are awarded |
| 2 | Enable a mod that is not in the list | Log: `[NO]` with its SHA-256. No achievements. The save is marked |
| 3 | Wrong SHA-256 (64 zeros) for a mod | Log: `[NO] ... its SHA-256 is different`. No achievements |
| 4 | Rename the INI | Log: `Hook: NOT installed. SFAF.ini: file not found...`. No achievements |
| 5 | Like 1, then run a console command that disables achievements, and save | The save is marked and gives no achievements, also after loading it again |
| 6 | Load a disposable save with an authorized mod disabled | The missing content warning appears as usual |
| 7 | Load a save that is not marked, with only authorized mods | No "achievements will be disabled" warning, and no question about different Creations if none is missing |

Do not load your good saves during tests 2, 3 and 4: saving would mark them.
