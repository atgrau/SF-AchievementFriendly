#include "game.h"

#include <Windows.h>

#include <cstring>
#include <format>
#include <limits>

namespace game
{
    namespace
    {
        constexpr uint32_t idModCheck = 46785;
        constexpr uint32_t idDataHandler = 937572;

        // Routines that ask whether the loaded plugins are mods, and the offsets of their 3 calls.
        // One other routine asks the same and is left alone on purpose (see docs/GAME.md).
        struct Routine
        {
            uint32_t id;
            uint32_t calls[3];
        };
        constexpr Routine routines[] = {
            { 117359, { 0x0C9, 0x0DF, 0x0F5 } },  // awards an achievement
            { 46374, { 0x050, 0x063, 0x076 } },   // "is this a modded session?", used when saving and loading
            { 84770, { 0x133, 0x149, 0x15F } },   // these four write the modded mark of the current game
            { 87568, { 0x57A, 0x58F, 0x5A4 } },
            { 99449, { 0x417, 0x430, 0x449 } },
            { 102949, { 0x152, 0x168, 0x17E } },
            { 98257, { 0x0B5, 0x0CB, 0x0E1 } },   // "achievements will be disabled" warning before loading a save
            { 98694, { 0x063, 0x079, 0x08F } },   // marks the current character as modded for its next saves
            { 98372, { 0x343, 0x358, 0x36D } },   // compares the mod order of a save with the loaded one. Missing files are detected apart.
        };

        // The whole check function. -1: bytes that depend on where other things are.
        constexpr int xx = -1;
        constexpr int checkBytes[] = {
            0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x01, 0x48, 0x8B, 0xF2, 0x85, 0xC0, 0x0F, 0x84, 0xA3,
            0x00, 0x00, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x8B, 0x59, 0x08, 0x48, 0x89, 0x6C, 0x24,
            0x38, 0x48, 0x8D, 0x2C, 0xC3, 0x48, 0x3B, 0xDD, 0x74, 0x77, 0x48, 0x89, 0x7C, 0x24, 0x40, 0x90,
            0x48, 0x8B, 0x3B, 0x48, 0x85, 0xFF, 0x74, 0x3A, 0x0F, 0xB6, 0x87, 0x18, 0x02, 0x00, 0x00, 0xFE,
            0xC8, 0x3C, 0xFD, 0x77, 0x2D, 0x48, 0x8D, 0x4F, 0x38, 0xE8, xx, xx, xx, xx, 0x84, 0xC0,
            0x75, 0x20, 0x48, 0x8B, 0x05, xx, xx, xx, xx, 0x83, 0x78, 0x5C, 0x01, 0x74, 0x13, 0x8B,
            0x87, 0xB8, 0x01, 0x00, 0x00, 0xC1, 0xE8, 0x0B, 0xA8, 0x01, 0x75, 0x06, 0x48, 0x8B, 0x06, 0xC6,
            0x00, 0x01, 0x48, 0x8B, 0x06, 0x0F, 0xB6, 0x08, 0x33, 0xC0, 0x84, 0xC9, 0x0F, 0x94, 0xC0, 0x84,
            0xC9, 0x75, 0x09, 0x48, 0x83, 0xC3, 0x08, 0x48, 0x3B, 0xDD, 0x75, 0xA4, 0x48, 0x8B, 0x7C, 0x24,
            0x40, 0x48, 0x8B, 0x5C, 0x24, 0x30, 0x48, 0x8B, 0x6C, 0x24, 0x38, 0x48, 0x83, 0xC4, 0x20, 0x5E,
            0xC3, 0x48, 0x8B, 0x5C, 0x24, 0x30, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x6C, 0x24, 0x38,
            0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x20, 0x5E,
            0xC3,
        };

        // "mov byte ptr [rax], 1", the instruction that the old proxy DLL (SFAF) replaces with NOPs
        constexpr size_t oldPatchOffset = 0x6F;

        constexpr size_t arrayOffsets[] = { 0x1580, 0x1590, 0x15A0 };  // in TESDataHandler
        constexpr size_t fileNameOffset = 0x38;                        // in TESFile
        constexpr size_t fileNameSize = 260;
        constexpr size_t maxPlugins = 8192;

        bool matchesCheck(const uint8_t* code)
        {
            for (size_t i = 0; i < std::size(checkBytes); i++)
            {
                if (checkBytes[i] != xx && code[i] != checkBytes[i])
                    return false;
            }
            return true;
        }

        bool inside(const uint8_t* base, uint32_t offset, size_t size)
        {
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            return offset != 0 && uint64_t{ offset } + size <= nt->OptionalHeader.SizeOfImage;
        }

        uint8_t* callTarget(const uint8_t* call)
        {
            int32_t distance;
            std::memcpy(&distance, call + 1, sizeof(distance));
            return const_cast<uint8_t*>(call) + 5 + distance;
        }

        bool writeDistance(uint8_t* call, int32_t distance)
        {
            DWORD protection{};
            if (!VirtualProtect(call + 1, sizeof(distance), PAGE_EXECUTE_READWRITE, &protection))
                return false;
            std::memcpy(call + 1, &distance, sizeof(distance));
            VirtualProtect(call + 1, sizeof(distance), protection, &protection);
            FlushInstructionCache(GetCurrentProcess(), call, 5);
            return true;
        }

        struct RawPlugin
        {
            char name[fileNameSize];
            bool counts;
        };

        // No C++ objects here: __try does not allow them
        bool readPlugins(const Addresses& addresses, RawPlugin* out, size_t& count)
        {
            __try
            {
                uint8_t* handler = *addresses.dataHandler;
                if (!handler)
                    return false;

                count = 0;
                for (const auto offset : arrayOffsets)
                {
                    const auto* array = reinterpret_cast<PluginArray*>(handler + offset);
                    for (uint32_t i = 0; i < array->size; i++)
                    {
                        void* file = array->data[i];
                        if (!file)
                            continue;
                        if (count == maxPlugins)
                            return false;

                        auto& plugin = out[count++];
                        std::memcpy(plugin.name, static_cast<char*>(file) + fileNameOffset, fileNameSize);
                        if (plugin.name[0] == '\0' || !std::memchr(plugin.name, '\0', fileNameSize))
                            return false;

                        // a list with only this plugin
                        PluginArray single{ 1, 1, &file };
                        uint8_t modded = 0;
                        uint8_t* result = &modded;
                        addresses.check(&single, &result);
                        plugin.counts = modded != 0;
                    }
                }
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }
    }

    std::optional<Addresses> resolve(uint8_t* base, const AddressLibrary& library, std::string& error)
    {
        const auto checkOffset = library.offset(idModCheck);
        const auto handlerOffset = library.offset(idDataHandler);
        if (!inside(base, checkOffset, std::size(checkBytes)) || !inside(base, handlerOffset, sizeof(void*)))
        {
            error = "the Address Library does not have the expected IDs";
            return std::nullopt;
        }

        auto* check = base + checkOffset;
        if (std::memcmp(check + oldPatchOffset, "\x90\x90\x90", 3) == 0)
        {
            error = "the old DLL (vcruntime140_1.dll in the game folder) is still active, remove it";
            return std::nullopt;
        }
        if (!matchesCheck(check))
        {
            error = "the game function is not the expected one (another mod may have changed it)";
            return std::nullopt;
        }

        Addresses addresses;
        addresses.check = reinterpret_cast<ModCheck>(check);
        addresses.dataHandler = reinterpret_cast<uint8_t**>(base + handlerOffset);

        size_t next = 0;
        for (const auto& routine : routines)
        {
            const auto start = library.offset(routine.id);
            for (const auto offset : routine.calls)
            {
                if (!inside(base, start, offset + 5) || base[start + offset] != 0xE8 || callTarget(base + start + offset) != check)
                {
                    error = std::format("call {:X} of ID {} is not the expected one", offset, routine.id);
                    return std::nullopt;
                }
                addresses.calls[next++] = base + start + offset;
            }
        }
        static_assert(std::size(routines) * 3 == std::tuple_size_v<decltype(addresses.calls)>);
        return addresses;
    }

    bool redirect(const Addresses& addresses, uint8_t* stub, ModCheck target, std::string& error)
    {
        std::array<int32_t, std::tuple_size_v<decltype(addresses.calls)>> distances;
        for (size_t i = 0; i < distances.size(); i++)
        {
            const auto distance = stub - (addresses.calls[i] + 5);
            if (distance < std::numeric_limits<int32_t>::min() || distance > std::numeric_limits<int32_t>::max())
            {
                error = "the memory given by SFSE is too far from the game";
                return false;
            }
            distances[i] = static_cast<int32_t>(distance);
        }

        // jmp qword ptr [rip+0], followed by the address
        constexpr uint8_t jump[] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
        static_assert(sizeof(jump) + sizeof(target) == stubSize);
        std::memcpy(stub, jump, sizeof(jump));
        std::memcpy(stub + sizeof(jump), &target, sizeof(target));
        FlushInstructionCache(GetCurrentProcess(), stub, stubSize);

        for (size_t i = 0; i < distances.size(); i++)
        {
            if (writeDistance(addresses.calls[i], distances[i]))
                continue;

            while (i-- > 0)
                writeDistance(addresses.calls[i], static_cast<int32_t>(reinterpret_cast<uint8_t*>(addresses.check) - (addresses.calls[i] + 5)));
            error = "the game memory could not be written";
            return false;
        }
        return true;
    }

    std::optional<std::vector<policy::Plugin>> loadedPlugins(const Addresses& addresses)
    {
        std::vector<RawPlugin> raw(maxPlugins);
        size_t count = 0;
        if (!readPlugins(addresses, raw.data(), count))
            return std::nullopt;

        std::vector<policy::Plugin> plugins;
        plugins.reserve(count);
        for (size_t i = 0; i < count; i++)
            plugins.push_back({ raw[i].name, raw[i].counts });
        return plugins;
    }
}
