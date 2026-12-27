#include "address_library.h"
#include "catalog.h"
#include "config.h"
#include "filter.h"
#include "game.h"
#include "hash.h"
#include "log.h"
#include "sfse_api.h"

#include <Windows.h>
#include <ShlObj.h>

#include <map>

namespace fs = std::filesystem;

namespace
{
    constexpr const char* version = "1.0.0";

    // Filled in by SFSEPlugin_Load, before any other function here runs
    bool canJudge{};
    bool applied{};

    fs::path modulePath(HMODULE module)
    {
        std::wstring buffer(32768, L'\0');
        buffer.resize(GetModuleFileNameW(module, buffer.data(), static_cast<DWORD>(buffer.size())));
        return buffer;
    }

    fs::path pluginFolder()
    {
        HMODULE self{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&pluginFolder), &self);
        return modulePath(self).parent_path();
    }

    // Documents\My Games\Starfield
    fs::path userFolder()
    {
        PWSTR documents{};
        fs::path folder;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &documents)))
            folder = fs::path(documents) / L"My Games" / L"Starfield";
        CoTaskMemFree(documents);
        return folder;
    }

    // Each file is read once per session
    std::optional<std::string> hashPlugin(const std::string& name)
    {
        static std::map<std::string, std::optional<std::string>> cache;
        if (const auto known = cache.find(name); known != cache.end())
            return known->second;

        // The game can also load plugins from the user folder. If the file is in both places there is
        // no way to know which one is loaded, so there is no hash.
        std::vector<fs::path> found;
        for (const auto& folder : { modulePath(nullptr).parent_path(), userFolder() })
        {
            std::error_code ignored;
            const auto file = folder / L"Data" / name;
            if (!folder.empty() && fs::is_regular_file(file, ignored))
                found.push_back(file);
        }

        return cache[name] = found.size() == 1 ? hash::sha256(found.front()) : std::nullopt;
    }

    // The game can rewrite the catalog during the session, so it is read again when it changes
    catalog::Files safeCreations()
    {
        static const auto file = [] {
            PWSTR local{};
            fs::path path;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &local)))
                path = fs::path(local) / L"Starfield" / L"ContentCatalog.txt";
            CoTaskMemFree(local);
            return path;
        }();
        static fs::file_time_type lastTime{};
        static catalog::Files files;

        std::error_code failure;
        const auto time = fs::last_write_time(file, failure);
        if (failure)
            return {};
        if (time != lastTime)
        {
            files = catalog::load(file);
            lastTime = time;
        }
        return files;
    }

    // Returns why the filter cannot be applied, or an empty string
    std::string start(const SFSEInterface* sfse, const fs::path& folder)
    {
        std::string configError;
        auto config = config::load(folder / L"SFAF.ini", configError);
        if (config)
            logger::line("SFAF.ini: {} mod(s) in the list", config->mods.size());

        const bool active = config && config->active;

        if (sfse->runtimeVersion != sfse::packVersion(game::versionMajor, game::versionMinor, game::versionBuild))
            return std::format("only game version {}.{}.{} is supported", game::versionMajor, game::versionMinor, game::versionBuild);

        std::string error;
        AddressLibrary library;
        const auto file = std::format(L"versionlib-{}-{}-{}-0.bin", game::versionMajor, game::versionMinor, game::versionBuild);
        if (!library.load(folder / file, game::versionMajor, game::versionMinor, game::versionBuild, error))
            return error;

        const auto addresses = game::resolve(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)), library, error);
        if (!addresses)
            return error;

        filter::prepare(*addresses, std::move(config), hashPlugin, safeCreations);
        canJudge = true;

        if (!configError.empty())
            return "SFAF.ini: " + configError;
        if (!active)
            return "enabled = false in SFAF.ini";

        const auto* trampoline = static_cast<SFSETrampolineInterface*>(sfse->QueryInterface(sfse::interfaceTrampoline));
        auto* stub = trampoline ? static_cast<uint8_t*>(trampoline->AllocateFromBranchPool(sfse->GetPluginHandle(), game::stubSize)) : nullptr;
        if (!stub)
            return "SFSE did not provide memory for the hook";

        if (!game::redirect(*addresses, stub, &filter::check, error))
            return error;

        applied = true;
        return {};
    }

    void onMessage(SFSEMessage* message)
    {
        if (message && message->type == sfse::messagePostPostDataLoad && canJudge)
            filter::dataLoaded(applied);
    }
}

extern "C" __declspec(dllexport) SFSEPluginVersionData SFSEPlugin_Version = {
    .dataVersion = 1,
    .pluginVersion = 1,
    .name = "SFAF",
    .author = "SFAF",
    // Lets SFSE load it with other game versions, so that the log can say why the filter is not
    // applied. The supported version is checked in start().
    .addressIndependence = sfse::addressLibraryV2,
    .structureIndependence = sfse::layout_1_14_70,
    .compatibleVersions = { sfse::packVersion(game::versionMajor, game::versionMinor, game::versionBuild) },
};

extern "C" __declspec(dllexport) bool SFSEPlugin_Load(const SFSEInterface* sfse)
{
    try
    {
        logger::open(userFolder() / L"SFSE" / L"Logs" / L"SFAF.log");

        const auto text = [](uint32_t packed) { return std::format("{}.{}.{}", packed >> 24, (packed >> 16) & 0xFF, (packed >> 4) & 0xFFF); };
        logger::line("SFAF {} - game {}, SFSE {}", version, text(sfse->runtimeVersion), text(sfse->sfseVersion));

        // before hooking: without this message the plugins could never be judged
        const auto* messaging = static_cast<SFSEMessagingInterface*>(sfse->QueryInterface(sfse::interfaceMessaging));
        const bool listening = messaging && messaging->RegisterListener(sfse->GetPluginHandle(), "SFSE", &onMessage);

        const auto problem = listening ? start(sfse, pluginFolder()) : std::string("SFSE messages are not available");
        if (problem.empty())
            logger::write("Hook: installed");
        else
            logger::line("Hook: NOT installed. {}", problem);
    }
    catch (const std::exception& failure)
    {
        logger::line("Hook: error while starting: {}", failure.what());
    }
    return true;
}
