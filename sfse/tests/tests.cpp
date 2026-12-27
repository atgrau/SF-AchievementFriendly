// Usage: tests.exe [game folder]
// With the game folder, the addresses are also checked against the real Starfield.exe, which is only
// mapped in memory (never executed nor written).
#include "../src/address_library.h"
#include "../src/catalog.h"
#include "../src/config.h"
#include "../src/filter.h"
#include "../src/game.h"
#include "../src/hash.h"
#include "../src/log.h"
#include "../src/policy.h"

#include <Windows.h>

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
    int failures = 0;

    void expect(bool ok, const std::string& what)
    {
        std::cout << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
        failures += !ok;
    }

    // "error" is a reference: it is printed after evaluating "ok"
    void expect(bool ok, const std::string& what, const std::string& error)
    {
        expect(ok, error.empty() ? what : what + ": " + error);
    }

    fs::path temporary(const char* name) { return fs::temp_directory_path() / name; }

    std::string readAll(const fs::path& file)
    {
        std::ifstream in(file, std::ios::binary);
        return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    }

    void testConfig()
    {
        std::cout << "config\n";
        const std::string on = "[General]\nenabled = true\n";
        const std::string hash(64, 'A');
        std::string error;

        const auto rejected = [&](const std::string& text, const char* what) {
            error.clear();
            const bool ok = !config::parse(text, error) && !error.empty();
            expect(ok, std::string("rejected: ") + what, error);
        };

        const auto good = config::parse("; comment\r\n" + on + "[MODS]\r\nA.esm = " + hash + "\r\n b.ESP \r\nc=d.esm=\r\n;x.esm", error);
        expect(good && good->active, "valid file");
        expect(good && good->mods.size() == 3 && good->mods[1].file == "b.ESP" && good->mods[1].sha256.empty() && good->mods[2].file == "c=d.esm", "mods with and without \"=\"");
        expect(good && good->mods[0].sha256 == std::string(64, 'a'), "sha256 without case");
        expect(config::parse("\xEF\xBB\xBF" + on, error).has_value(), "UTF-8 BOM");
        const auto off = config::parse("[General]\nenabled = false\n", error);
        expect(off && !off->active, "enabled = false");
        rejected(on + "[Menu]\nshow = true\n", "unknown section");

        error.clear();
        const auto shipped = config::load("dist/SFAF.ini", error);
        expect(shipped && shipped->active && shipped->mods.empty(), "dist/SFAF.ini authorizes nothing", error);

        expect(!config::load("does-not-exist.ini", error), "missing file");
        rejected("", "empty file");
        rejected("enabled = true\n", "no section");
        rejected("[General\nenabled = true\n", "broken section");
        rejected("[General]\nenabled = yes\n", "enabled is not a boolean");
        rejected(on + "enabled = false\n", "enabled repeated");
        rejected(on + "unknown = true\n", "unknown key");
        rejected(on + "[Mod]\nA.esm\n", "unknown section");
        rejected(on + "[Mods]\n*.esm\n", "wildcard");
        rejected(on + "[Mods]\nA\n", "no extension");
        rejected(on + "[Mods]\n..\\A.esm\n", "path");
        rejected(on + "[Mods]\nA.esm = 123\n", "short sha256");
        rejected(on + "[Mods]\nA.esm ; note\n", "comment after a name");
        rejected(on + "[Mods]\nA.esm\na.ESM\n", "duplicate");
    }

    void testHash()
    {
        std::cout << "hash\n";
        const auto file = temporary("SFAF-test.bin");
        std::ofstream(file, std::ios::binary) << "abc";
        expect(hash::sha256(file) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of \"abc\"");
        std::ofstream(file, std::ios::binary | std::ios::trunc).flush();
        expect(hash::sha256(file) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 of an empty file");
        fs::remove(file);
        expect(!hash::sha256(file), "missing file");
    }

    void testPolicy()
    {
        std::cout << "policy\n";
        const std::string right(64, 'a');
        config::Config config;
        config.active = true;
        config.mods = { { "Mine.esm", "" }, { "Hashed.esm", right } };

        const auto allowed = [&](std::vector<policy::Plugin> plugins, std::optional<std::string> hash = std::nullopt, bool withConfig = true) {
            return policy::judge(plugins, withConfig ? &config : nullptr, [&](const std::string&) { return hash; }).allAllowed;
        };
        expect(allowed({ { "Starfield.esm", false }, { "MINE.esm", true } }), "only allowed, without case");
        expect(!allowed({ { "Mine.esm", true }, { "Other.esm", true } }), "one not allowed");
        expect(!allowed({ { "Mine.esm.esm", true } }), "similar name");
        expect(!allowed({ { "Starfield.esm", false } }), "nothing counts: nothing to change");
        expect(allowed({ { "Hashed.esm", true } }, right), "right hash");
        expect(!allowed({ { "Hashed.esm", true } }, std::string(64, 'b')), "wrong hash");
        expect(!allowed({ { "Hashed.esm", true } }), "hash not available");
        expect(!allowed({ { "Mine.esm", true } }, right, false), "no configuration");
        expect(allowed({ { "Creation.esm", true, true }, { "Mine.esm", true } }), "achievement friendly Creation next to an allowed mod");
        expect(!allowed({ { "Creation.esm", true, true }, { "Other.esm", true } }), "achievement friendly Creation next to a mod that is not allowed");
    }

    void testCatalog()
    {
        std::cout << "catalog\n";
        const auto good = catalog::parse(R"({"ContentCatalog":{"Version":"1.1"},"TM_1":{"AchievementSafe":true,"Files":["a.esm","a - main.ba2"]},"TM_2":{"AchievementSafe":false,"Files":["b.esm"]},"TM_3":{"Files":["c.esm"]}})");
        expect(good && *good == catalog::Files{ "a.esm", "a - main.ba2" }, "only Creations marked as safe");
        expect(!catalog::parse("{\"TM_1\":{\"AchievementSafe\":true,"), "truncated catalog");
        expect(catalog::load("does-not-exist.txt").empty(), "missing catalog");

        char local[MAX_PATH]{};
        GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH);
        const auto real = fs::path(local) / "Starfield" / "ContentCatalog.txt";
        if (fs::exists(real))
            expect(!catalog::load(real).empty(), "catalog of this computer");
    }

    // A game made of a check function and a data handler with the same layout as the real one.
    // The first byte of each fake TESFile says whether it counts as a mod.
    int checkCalls = 0;
    uint32_t fakeCheck(game::PluginArray* plugins, uint8_t** result)
    {
        checkCalls++;
        for (uint32_t i = 0; i < plugins->size; i++)
        {
            if (*static_cast<uint8_t*>(plugins->data[i]) != 0)
                **result = 1;
            if (**result != 0)
                return 0;
        }
        return 1;
    }

    struct FakeGame
    {
        std::vector<uint8_t> handler = std::vector<uint8_t>(0x1740);
        uint8_t* handlerPointer = handler.data();
        std::vector<std::unique_ptr<uint8_t[]>> files;
        std::vector<void*> lists[3];

        void add(int list, const char* name, bool counts)
        {
            auto file = std::make_unique<uint8_t[]>(0x240);
            file[0] = counts;
            strcpy_s(reinterpret_cast<char*>(file.get() + 0x38), 260, name);
            lists[list].push_back(file.get());
            files.push_back(std::move(file));
            const game::PluginArray array{ static_cast<uint32_t>(lists[list].size()), 0, lists[list].data() };
            std::memcpy(handler.data() + 0x1580 + list * 0x10, &array, sizeof(array));
        }

        // the same sequence as every caller in the game
        bool modded(bool before = false)
        {
            uint8_t value = before;
            uint8_t* result = &value;
            for (int i = 0; i < 3; i++)
            {
                if (filter::check(reinterpret_cast<game::PluginArray*>(handlerPointer + 0x1580 + i * 0x10), &result) != 1)
                    break;
            }
            return value != 0;
        }
    };

    void testFilter()
    {
        std::cout << "filter\n";
        config::Config config;
        config.active = true;
        config.mods = { { "Mine.esm", "" }, { "Small.esm", "" } };

        FakeGame fake;
        game::Addresses addresses;
        addresses.check = &fakeCheck;
        addresses.dataHandler = &fake.handlerPointer;

        int hashes = 0;
        catalog::Files safe;
        filter::prepare(addresses, config, [&](const std::string&) { hashes++; return std::optional<std::string>("hash"); }, [&] { return safe; });

        fake.add(0, "Starfield.esm", false);
        expect(!fake.modded(), "no mods");
        fake.add(0, "Mine.esm", true);
        fake.add(1, "Small.esm", true);
        expect(fake.modded(), "before the data is loaded nothing changes");

        filter::dataLoaded(true);
        checkCalls = 0;
        expect(!fake.modded(), "allowed mods in two lists");
        expect(checkCalls > 0, "the original function is called");
        expect(fake.modded(true), "a result that was already \"modded\" is kept");

        fake.add(2, "Other.esm", true);
        expect(fake.modded(), "a mod that is not allowed, in the last list");
        expect(fake.modded() && hashes == 1, "files are hashed once");

        safe = { "OTHER.esm" };
        expect(!fake.modded(), "judged again when the catalog marks it as achievement friendly");
        safe.clear();
        expect(fake.modded(), "and when it stops doing it");

        auto* valid = fake.handlerPointer;
        const game::PluginArray broken{ 5, 5, reinterpret_cast<void**>(0x10) };
        std::vector<uint8_t> unreadable(0x1740);
        std::memcpy(unreadable.data() + 0x1590, &broken, sizeof(broken));
        fake.handlerPointer = unreadable.data();
        expect(!game::loadedPlugins(addresses), "unreadable lists are detected");
        fake.handlerPointer = nullptr;
        expect(!game::loadedPlugins(addresses), "no data handler");
        fake.handlerPointer = valid;
    }

    void testRealGame(const fs::path& folder)
    {
        std::cout << "real game\n";
        const auto exe = folder / "Starfield.exe";
        auto* module = LoadLibraryExW(exe.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        expect(module != nullptr, "Starfield.exe mapped");
        if (!module)
            return;
        auto* base = reinterpret_cast<uint8_t*>(module);

        std::string error;
        AddressLibrary library;
        const auto bin = folder / "Data/SFSE/Plugins/versionlib-1-16-244-0.bin";
        expect(!AddressLibrary{}.load(bin, 1, 16, 242, error), "Address Library of another version", error);
        expect(!AddressLibrary{}.load(folder / "none.bin", 1, 16, 244, error), "no Address Library", error);
        expect(!game::resolve(base, AddressLibrary{}, error), "empty Address Library", error);
        error.clear();
        expect(library.load(bin, 1, 16, 244, error), "Address Library", error);

        const auto addresses = game::resolve(base, library, error);
        expect(addresses.has_value(), "function and 27 calls found", error);
        if (!addresses)
            return;

        auto* check = reinterpret_cast<uint8_t*>(addresses->check);
        const auto patch = [](uint8_t* at, std::initializer_list<uint8_t> bytes) {
            DWORD old{};
            VirtualProtect(at, bytes.size(), PAGE_EXECUTE_READWRITE, &old);
            std::copy(bytes.begin(), bytes.end(), at);
        };
        patch(check + 0x6F, { 0x90, 0x90, 0x90 });
        expect(!game::resolve(base, library, error), "old DLL detected", error);
        patch(check + 0x6F, { 0xC6, 0x00, 0x01 });
        patch(check, { 0xE9 });
        expect(!game::resolve(base, library, error), "changed function detected", error);
        patch(check, { 0x40 });
        patch(addresses->calls[26], { 0x90 });
        expect(!game::resolve(base, library, error), "changed call detected", error);
        patch(addresses->calls[26], { 0xE8 });

        // calls to the check in the whole code section
        const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto* text = IMAGE_FIRST_SECTION(nt);
        const auto countCalls = [&](const uint8_t* target) {
            int count = 0;
            for (auto* p = base + text->VirtualAddress; p < base + text->VirtualAddress + text->Misc.VirtualSize - 5; p++)
            {
                int32_t distance;
                std::memcpy(&distance, p + 1, 4);
                count += *p == 0xE8 && p + 5 + distance == target;
            }
            return count;
        };
        expect(countCalls(check) == 30, "30 calls before");

        uint8_t farAway[game::stubSize];
        const auto distance = std::abs(farAway - check);
        if (distance > INT32_MAX)
            expect(!game::redirect(*addresses, farAway, &fakeCheck, error) && countCalls(check) == 30, "memory too far", error);

        uint8_t* stub = nullptr;
        for (uintptr_t at = reinterpret_cast<uintptr_t>(base) + nt->OptionalHeader.SizeOfImage; !stub && at < reinterpret_cast<uintptr_t>(base) + 0x60000000; at += 0x10000)
            stub = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(at & ~uintptr_t{ 0xFFFF }), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        expect(stub != nullptr, "memory near the game");
        if (!stub)
            return;

        expect(game::redirect(*addresses, stub, &fakeCheck, error), "calls redirected");
        expect(countCalls(stub) == 27 && countCalls(check) == 3, "27 calls redirected and 3 intact");

        uint8_t value = 0;
        uint8_t* result = &value;
        game::PluginArray empty{};
        expect(reinterpret_cast<game::ModCheck>(stub)(&empty, &result) == 1, "the stub reaches the replacement");
    }
}

int main(int argc, char** argv)
{
    const auto log = temporary("SFAF-test.log");
    logger::open(log);

    testConfig();
    testHash();
    testPolicy();
    testCatalog();
    testFilter();
    if (argc > 1 && argv[1][0] != '\0')
        testRealGame(argv[1]);
    else
        std::cout << "real game: SKIPPED (no game folder given)\n";

    std::cout << "\nlog written by the filter tests:\n" << readAll(log);
    std::cout << "\n" << (failures ? std::to_string(failures) + " FAILED" : "all passed") << "\n";
    return failures != 0;
}
