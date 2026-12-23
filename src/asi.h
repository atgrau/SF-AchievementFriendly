#pragma once

// Optional loader for .asi/.dll mods, disabled by default (AsiLoader in sfaf.cfg).
namespace sfaf::asi
{
    // Loads every .asi/.dll in folder (relative to the game folder) from a background
    // thread, and loads them again when reloadKey (+ reloadModifier, if not 0) is pressed
    void start(const std::string& folder, uint32_t reloadKey, uint32_t reloadModifier);
}
