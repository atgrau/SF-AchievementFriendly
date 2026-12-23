#pragma once

// Everything that depends on Starfield.exe itself: signatures, strings and patch bytes.
// After a game update this is the file to check (see docs/SIGNATURES.md).
namespace sfaf::game
{
    // Names of the signatures that were not found, for the final report
    using MissingList = std::vector<std::string>;

    // True when the DLL has been loaded by Starfield and not by some other program
    // that happens to share the folder
    bool isStarfield();

    // Stops the game from treating the session as modded because of the loaded plugins.
    // everModded (set by console commands) is not touched and still blocks achievements.
    bool allowAchievementsWithMods(MissingList& missing);

    // Text of the popups shown when loading a vanilla save or starting a new game with mods
    void setModsWarningText(const std::string& text, MissingList& missing);

    // Text of the popup shown the first time the console is opened
    void setConsoleWarningText(const std::string& text, MissingList& missing);

    // Keeps the game running when its window loses focus
    void keepRunningInBackground(MissingList& missing);
}
