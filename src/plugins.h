#pragma once

// Selective policy: achievements are only kept when the configured mod is the one and
// only active plugin in the game's load order.
namespace sfaf::plugins
{
    struct LoadOrder
    {
        fs::path file;
        bool fileFound{};

        // active plugins in load order, without duplicates
        std::vector<std::string> active;
        size_t inactiveCount{};
    };

    // %LocalAppData%\Starfield\Plugins.txt
    fs::path loadOrderFile();

    // Active plugins are the lines that start with '*'; '#' comments and empty lines are skipped
    LoadOrder readLoadOrder();

    struct Verdict
    {
        bool allowed{};
        std::string reason;
    };

    Verdict evaluate(const LoadOrder& order, const std::string& allowedMod);
}
