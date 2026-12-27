#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// %LocalAppData%\Starfield\ContentCatalog.txt, the list of Creations that the game itself maintains
namespace catalog
{
    using Files = std::vector<std::string>;

    // Files of every Creation marked "AchievementSafe": true. Nothing if the text is not valid.
    std::optional<Files> parse(std::string_view content);

    // Like parse(), but without files if the catalog is missing or not valid: then no Creation is safe
    Files load(const std::filesystem::path& file);
}
