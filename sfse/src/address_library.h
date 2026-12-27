#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Reader for "Address Library for SFSE Plugins", format 5 (the one used since 1.16)
class AddressLibrary
{
public:
    bool load(const std::filesystem::path& file, uint32_t major, uint32_t minor, uint32_t build, std::string& error);

    // Offset from the start of Starfield.exe, 0 if the ID does not exist
    uint32_t offset(uint32_t id) const { return id < offsets_.size() ? offsets_[id] : 0; }

private:
    std::vector<uint32_t> offsets_;
};
