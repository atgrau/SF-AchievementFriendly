#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace config
{
    struct Mod
    {
        std::string file;
        std::string sha256;  // lowercase, empty when any content is accepted
    };

    struct Config
    {
        bool active{};
        std::vector<Mod> mods;
    };

    // Plugin names are compared without case (ASCII only: any other character must match exactly)
    bool sameName(std::string_view a, std::string_view b);

    // Strict on purpose: anything unexpected makes the whole file invalid.
    std::optional<Config> parse(std::string_view content, std::string& error);

    std::optional<Config> load(const std::filesystem::path& file, std::string& error);
}
