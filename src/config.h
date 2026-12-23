#pragma once

namespace sfaf
{
    struct Settings
    {
        std::string allowedMod;
        bool showConsole{};
        bool showInGameMessage{};
        bool runInBackground{};
        bool asiLoader{};
        std::string asiFolder;
        uint32_t asiReloadKey{};
        uint32_t asiReloadModifier{};
    };

    // Reads sfaf.cfg. Settings missing from the file (or left empty) take their default
    // value and are written back, together with their explanation, so the file is
    // always complete after the first run.
    Settings loadSettings(const fs::path& file);
}
