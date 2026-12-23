#include "pch.h"
#include "game.h"
#include "memory.h"
#include "patch.h"

namespace sfaf::game
{
    bool isStarfield()
    {
        constexpr std::string_view marker = "$CannotTravelToAnUnknownBody";
        return memory::findBytes(marker.data(), marker.size()) != nullptr;
    }

    bool allowAchievementsWithMods(MissingList& missing)
    {
        // Before awarding, the routine that logs "Achievement %d awarded" runs a function three
        // times to ask whether the session is modded. That function answers "modded" with
        // "mov byte ptr [rax], 1" (C6 00 01); three NOPs make it always answer "not modded".
        auto modChecks = CodePatch(
            "Comprobacion de mods para logros",
            { { "C6 00 01 48 8B 06 0F B6 08 33 C0" } },
            { 0x90, 0x90, 0x90 });

        if (!modChecks.found())
        {
            missing.push_back("Comprobacion de mods para logros");
            return false;
        }

        return modChecks.apply();
    }

    void setModsWarningText(const std::string& text, MissingList& missing)
    {
        auto loadVanillaSave = TextPatch("Aviso al cargar partida sin mods", std::string_view("$LoadVanillaSaveWithMods"));
        if (loadVanillaSave.found())
            loadVanillaSave.apply(text);
        else
            missing.push_back("Aviso al cargar partida sin mods");

        auto newGame = TextPatch("Aviso de partida nueva con mods", std::wstring_view(L"$ConfirmNew_Mods"));
        if (newGame.found())
            newGame.apply(text);
        else
            missing.push_back("Aviso de partida nueva con mods");
    }

    void setConsoleWarningText(const std::string& text, MissingList& missing)
    {
        auto consoleWarning = TextPatch("Aviso de la consola", std::string_view("$UsingConsoleMayDisableAchievements"));
        if (consoleWarning.found())
            consoleWarning.apply(text);
        else
            missing.push_back("Aviso de la consola");
    }

    void keepRunningInBackground(MissingList& missing)
    {
        // A flag is compared with 0 ("cmp byte ptr [flag], 0") right before the code that pauses
        // the game when its window loses focus. Comparing it with 0xFF, a value it never holds,
        // makes the following jne always jump past that code.
        auto backgroundCheck = CodePatch(
            "Pausa en segundo plano",
            {
                { "80 3D ? ? ? ? 00 0F 85 ? ? ? ? 45 84 F6", 6 }, // Steam
                { "80 3D ? ? ? ? 00 75 ? 45 84 F6 75 ? C6 45", 6 }, // Game Pass
            },
            { 0xFF });

        if (!backgroundCheck.found())
        {
            missing.push_back("Pausa en segundo plano");
            return;
        }

        backgroundCheck.apply();
    }
}
