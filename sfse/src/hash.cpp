#include "hash.h"

#include <Windows.h>
#include <bcrypt.h>

#include <format>
#include <memory>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace hash
{
    std::optional<std::string> sha256(const std::filesystem::path& file)
    {
        // the game may keep its plugins open
        const HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return std::nullopt;
        const std::unique_ptr<void, decltype(&CloseHandle)> closeFile(handle, &CloseHandle);

        BCRYPT_HASH_HANDLE state{};
        if (!BCRYPT_SUCCESS(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &state, nullptr, 0, nullptr, 0, 0)))
            return std::nullopt;
        const std::unique_ptr<void, decltype(&BCryptDestroyHash)> destroyHash(state, &BCryptDestroyHash);

        std::vector<UCHAR> buffer(1 << 20);
        for (;;)
        {
            DWORD read{};
            if (!ReadFile(handle, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr))
                return std::nullopt;
            if (read == 0)
                break;
            if (!BCRYPT_SUCCESS(BCryptHashData(state, buffer.data(), read, 0)))
                return std::nullopt;
        }

        UCHAR digest[32];
        if (!BCRYPT_SUCCESS(BCryptFinishHash(state, digest, sizeof(digest), 0)))
            return std::nullopt;

        std::string text;
        for (const auto byte : digest)
            text += std::format("{:02x}", byte);
        return text;
    }
}
