#include "address_library.h"

#include <fstream>

bool AddressLibrary::load(const std::filesystem::path& file, uint32_t major, uint32_t minor, uint32_t build, std::string& error)
{
#pragma pack(push, 1)
    struct Header
    {
        uint32_t format;
        uint32_t version[4];
        char name[64];
        uint32_t pointerSize;
        uint32_t dataFormat;
        uint32_t count;
    };
#pragma pack(pop)
    static_assert(sizeof(Header) == 96);

    offsets_.clear();

    std::ifstream in(file, std::ios::binary);
    Header header{};
    if (!in || !in.read(reinterpret_cast<char*>(&header), sizeof(header)))
    {
        error = "Address Library not found: " + file.filename().string();
        return false;
    }

    std::error_code failure;
    const auto size = std::filesystem::file_size(file, failure);
    if (failure || header.format != 5 || header.dataFormat != 0 || size != sizeof(header) + uint64_t{ header.count } * 4)
    {
        error = "unsupported Address Library format";
        return false;
    }

    if (header.version[0] != major || header.version[1] != minor || header.version[2] != build)
    {
        error = "the Address Library is for another game version";
        return false;
    }

    offsets_.resize(header.count);
    if (!in.read(reinterpret_cast<char*>(offsets_.data()), std::streamsize{ header.count } * 4))
    {
        offsets_.clear();
        error = "the Address Library is truncated";
        return false;
    }
    return true;
}
