#include "pch.h"
#include "memory.h"
#include "log.h"

namespace sfaf::memory
{
    namespace
    {
        struct Image
        {
            uint8_t* base{};
            size_t size{};
        };

        Image mainImage()
        {
            const HMODULE module = GetModuleHandleW(nullptr);

            MODULEINFO info{};
            if (!module || !GetModuleInformation(GetCurrentProcess(), module, &info, sizeof(info)))
                return {};

            return { static_cast<uint8_t*>(info.lpBaseOfDll), info.SizeOfImage };
        }

        struct Signature
        {
            std::vector<uint8_t> bytes;
            std::vector<bool> known;
        };

        Signature parseSignature(std::string_view text)
        {
            Signature signature;

            while (!text.empty())
            {
                const auto start = text.find_first_not_of(' ');
                if (start == std::string_view::npos)
                    break;
                text.remove_prefix(start);

                const auto token = text.substr(0, text.find(' '));
                text.remove_prefix(token.size());

                if (token == "?" || token == "??")
                {
                    signature.bytes.push_back(0);
                    signature.known.push_back(false);
                    continue;
                }

                uint8_t value{};
                const auto [end, failure] = std::from_chars(token.data(), token.data() + token.size(), value, 16);
                if (failure != std::errc{} || end != token.data() + token.size())
                {
                    logger::error("[Memoria] Firma mal formada: \"%.*s\"", static_cast<int>(token.size()), token.data());
                    return {};
                }

                signature.bytes.push_back(value);
                signature.known.push_back(true);
            }

            return signature;
        }

        uint8_t* findBytesFrom(const Image& image, size_t start, const void* data, size_t size)
        {
            if (!image.base || size == 0 || size > image.size)
                return nullptr;

            const auto* needle = static_cast<const uint8_t*>(data);
            const auto* searchEnd = image.base + image.size - size + 1;

            for (auto* p = image.base + start; p < searchEnd; ++p)
            {
                p = static_cast<uint8_t*>(std::memchr(p, needle[0], static_cast<size_t>(searchEnd - p)));
                if (!p)
                    return nullptr;

                if (std::memcmp(p, needle, size) == 0)
                    return p;
            }

            return nullptr;
        }

        // 48 8D /r with mod=00 rm=101: lea r64, [rip+disp32], 7 bytes long
        uint8_t* findRipLeaTo(const Image& image, const uint8_t* target)
        {
            constexpr size_t leaSize = 7;
            const auto targetAddress = reinterpret_cast<uintptr_t>(target);

            for (size_t i = 0; i + leaSize < image.size; ++i)
            {
                const uint8_t* instruction = image.base + i;

                if (instruction[0] != 0x48 || instruction[1] != 0x8D || (instruction[2] & 0xC7) != 0x05)
                    continue;

                int32_t displacement{};
                std::memcpy(&displacement, instruction + 3, sizeof(displacement));

                if (reinterpret_cast<uintptr_t>(instruction) + leaSize + displacement == targetAddress)
                    return image.base + i;
            }

            return nullptr;
        }
    }

    std::string processName()
    {
        char buffer[MAX_PATH];
        if (!GetModuleBaseNameA(GetCurrentProcess(), GetModuleHandleW(nullptr), buffer, MAX_PATH))
            return "?";

        return buffer;
    }

    uintptr_t offsetInProcess(const void* address)
    {
        return reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    }

    uint8_t* findPattern(std::string_view text)
    {
        const auto image = mainImage();
        const auto signature = parseSignature(text);
        const size_t size = signature.bytes.size();

        if (!image.base || size == 0 || size > image.size)
            return nullptr;

        for (size_t i = 0; i + size <= image.size; ++i)
        {
            const uint8_t* candidate = image.base + i;

            size_t j = 0;
            while (j < size && (!signature.known[j] || candidate[j] == signature.bytes[j]))
                ++j;

            if (j == size)
                return image.base + i;
        }

        return nullptr;
    }

    uint8_t* findBytes(const void* data, size_t size)
    {
        return findBytesFrom(mainImage(), 0, data, size);
    }

    uint8_t* findReferenceTo(const void* data, size_t size)
    {
        const auto image = mainImage();

        for (auto* occurrence = findBytesFrom(image, 0, data, size);
             occurrence;
             occurrence = findBytesFrom(image, static_cast<size_t>(occurrence - image.base) + 1, data, size))
        {
            if (auto* instruction = findRipLeaTo(image, occurrence))
                return instruction;
        }

        return nullptr;
    }

    bool write(void* address, const void* data, size_t size)
    {
        if (!address || !data || size == 0)
            return false;

        DWORD oldProtection{};
        if (!VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &oldProtection))
        {
            logger::error("[Memoria] VirtualProtect fallo en %p (error %lu)", address, GetLastError());
            return false;
        }

        std::memcpy(address, data, size);
        FlushInstructionCache(GetCurrentProcess(), address, size);

        VirtualProtect(address, size, oldProtection, &oldProtection);
        return true;
    }

    void* allocateNear(const void* target, size_t size)
    {
        // VirtualAlloc reserves on 64 KB boundaries; walk outwards from target, alternating
        // below and above, while the distance still fits in a signed 32-bit displacement
        constexpr int64_t step = 0x10000;
        constexpr int64_t maxDistance = 0x7FFF0000;
        const auto origin = reinterpret_cast<int64_t>(target);

        for (int64_t distance = 0; distance < maxDistance; distance += step)
        {
            for (const int64_t candidate : { origin - distance, origin + distance })
            {
                if (candidate <= 0)
                    continue;

                if (void* memory = VirtualAlloc(reinterpret_cast<void*>(candidate), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))
                    return memory;
            }
        }

        return nullptr;
    }
}
