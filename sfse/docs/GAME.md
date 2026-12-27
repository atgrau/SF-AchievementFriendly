# What SFAF uses from Starfield.exe

Verified by disassembling Starfield 1.16.244.0 (Steam). The IDs belong to Address Library
(`versionlib-1-16-244-0.bin`). All of this lives in [src/game.cpp](../src/game.cpp).

## The check (ID 46785)

`uint32_t f(BSTArray<TESFile*>* plugins, uint8_t** result)`. It walks a list of plugins and writes `1`
to `**result` at the first one that counts as a mod. It skips the official plugins, the ones in
`Starfield.ccc` and the blueprint ones. Callers run it three times, with the lists at
`+0x1580`, `+0x1590` and `+0x15A0` of `TESDataHandler` (ID 937572), and stop if it does not return 1.

It also skips everything when the Creations manager (ID 938100) has `1` at `+0x5C`. The game puts `1` there
if every active Creation is achievement friendly and `2` if any other mod is active. With `2` the achievement
friendly Creations count as mods too, so SFAF recognizes them with `AchievementSafe` in
`%LocalAppData%\Starfield\ContentCatalog.txt`, which the game maintains.

## Redirected calls (9 routines, 27 calls)

| ID | What it does |
|---|---|
| 117359 | Awards an achievement. It first looks at the mark of the current game and at the console variable |
| 46374 | General "is this a modded session?" query, used by saving, loading and telemetry |
| 84770, 87568, 99449, 102949 | Write the modded mark of the current game (`+0x112E`, bit 4) |
| 98257 | Validates a save before loading it. If the save is not marked and there are mods, it shows `$LoadVanillaSaveWithMods` ("achievements will be disabled"). Version and missing content are separate flags and stay as they are |
| 98694 | Marks the current character as modded (bit 32 of its ID) for its next saves. The mark of the current game and the console variable also set it, and that does not change |
| 98372 | Reads the plugin list of a save. Files that are missing are detected first, without this check. Only with mods it also compares the list and its order with the loaded one, and offers to load the current or the saved one |

The mark matters because the game computes it with this same check, and it blocks achievements. SFAF
never writes or clears it.

## Calls left alone (1 routine, 3 calls)

- ID 114106: new game. If there are mods, it rebuilds the list of active plugins.

## Console

Commands set another global variable (ID 896994) to 1. SFAF neither reads nor writes it.

## After a game update

The plugin patches nothing on any other version. To port it, verify the IDs, the call offsets and the
bytes of the function again, change the version in `src/game.h` and run
`build.bat test "<game folder>"`.
