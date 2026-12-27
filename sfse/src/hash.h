#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace hash
{
    // Lowercase hexadecimal SHA-256 of a file, or nothing if it cannot be read completely
    std::optional<std::string> sha256(const std::filesystem::path& file);
}
