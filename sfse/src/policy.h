#pragma once

#include "config.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

// Decides which plugins are allowed. Knows nothing about the game.
namespace policy
{
    struct Plugin
    {
        std::string name;
        bool counts{};  // the game treats the session as modded because of it
        bool safe{};    // Creation that the game marks as achievement friendly
    };

    struct Judged
    {
        std::string name;
        bool counts{};
        bool safe{};
        bool allowed{};
        std::string reason;
        std::string sha256;  // only of rejected plugins
    };

    struct Verdict
    {
        bool allAllowed{};  // at least one plugin counts and every one that counts is allowed
        std::vector<Judged> plugins;
    };

    using Hasher = std::function<std::optional<std::string>(const std::string& name)>;

    // Without a config nothing is allowed
    Verdict judge(const std::vector<Plugin>& plugins, const config::Config* config, const Hasher& hasher);
}
