#pragma once

#include "catalog.h"
#include "config.h"
#include "game.h"

#include <optional>

// Joins the game and the policy
namespace filter
{
    // Must be called before the game calls are redirected to check()
    // safeCreations: files of the achievement friendly Creations, asked for on every decision
    void prepare(const game::Addresses& addresses, std::optional<config::Config> config, policy::Hasher hasher,
        std::function<catalog::Files()> safeCreations);

    // The game has loaded its plugins: from now on they can be judged. Writes the report to the log.
    // "applied": the calls are redirected to check()
    void dataLoaded(bool applied);

    // Replaces the game's check: always calls it, and only changes a "modded" answer to "not modded"
    // when every plugin that causes it is allowed
    uint32_t check(game::PluginArray* plugins, uint8_t** result);
}
