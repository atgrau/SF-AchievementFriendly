#pragma once

#include "address_library.h"
#include "policy.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Everything that depends on Starfield.exe (see docs/GAME.md)
namespace game
{
    inline constexpr uint32_t versionMajor = 1;
    inline constexpr uint32_t versionMinor = 16;
    inline constexpr uint32_t versionBuild = 244;

    struct PluginArray  // BSTArray<TESFile*>
    {
        uint32_t size;
        uint32_t capacity;
        void** data;
    };
    static_assert(sizeof(PluginArray) == 0x10);

    // Adds "modded" (1) to **result if a plugin of the array counts as a mod.
    // Returns 0 when the caller must not look at more arrays.
    using ModCheck = uint32_t (*)(PluginArray* plugins, uint8_t** result);

    struct Addresses
    {
        ModCheck check{};
        uint8_t** dataHandler{};
        std::array<uint8_t*, 27> calls{};
    };

    // Finds and verifies everything without writing anything
    std::optional<Addresses> resolve(uint8_t* base, const AddressLibrary& library, std::string& error);

    // Redirects the calls to "target". "stub" is executable memory near the game (stubSize bytes).
    // All or nothing: if one write fails, the previous ones are undone.
    inline constexpr size_t stubSize = 14;
    bool redirect(const Addresses& addresses, uint8_t* stub, ModCheck target, std::string& error);

    // Every loaded plugin, asking the game's own function about each one.
    // Nothing if the plugin lists cannot be read safely.
    std::optional<std::vector<policy::Plugin>> loadedPlugins(const Addresses& addresses);
}
