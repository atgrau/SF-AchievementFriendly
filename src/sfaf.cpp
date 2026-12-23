#include "pch.h"
#include "sfaf.h"
#include "asi.h"
#include "config.h"
#include "game.h"
#include "log.h"
#include "memory.h"
#include "plugins.h"
#include "text.h"
#include "version.h"

namespace sfaf
{
    namespace
    {
        // both live in the game folder (the working directory of the game)
        constexpr const char* configFile = "sfaf.cfg";
        constexpr const char* logFile = "sfaf.log";

        void logLoadOrder(const plugins::LoadOrder& order)
        {
            const auto file = text::toUtf8(order.file.wstring());

            if (!order.fileFound)
            {
                logger::warn("[Plugins] No se encontro %s", file.empty() ? "Plugins.txt" : file.c_str());
                return;
            }

            logger::info("[Plugins] %s: %zu activos, %zu inactivos", file.c_str(), order.active.size(), order.inactiveCount);

            for (const auto& name : order.active)
                logger::info("[Plugins] Activo: %s", name.c_str());
        }

        // Returns true if the bypass ended up applied
        bool enableBypass(const Settings& settings, game::MissingList& missing)
        {
            if (!game::allowAchievementsWithMods(missing))
            {
                logger::error("[Bypass] No se pudo aplicar el parche principal: bypass NO aplicado, el juego funciona de forma nativa");

                if (settings.showInGameMessage)
                {
                    game::setConsoleWarningText(std::format(
                        "{} {}: ERROR, firma no encontrada.\n"
                        "Bypass selectivo NO aplicado: los logros funcionan de forma nativa.",
                        version::name, version::number), missing);
                }

                return false;
            }

            // those popups would say that achievements are going to be disabled, which is no
            // longer true for the allowed mod
            game::setModsWarningText(std::format(
                "{} {}: bypass selectivo ACTIVO para {}.\n"
                "Los logros siguen activos con este mod.",
                version::name, version::number, settings.allowedMod), missing);

            // otherwise the game's own console warning stays: it is still accurate, because
            // console commands keep disabling achievements
            if (settings.showInGameMessage)
            {
                game::setConsoleWarningText(std::format(
                    "{} {}: bypass selectivo ACTIVO para {}.\n"
                    "Los logros siguen activos con este mod.\n"
                    "ATENCION: ejecutar cualquier comando de consola desactivara los logros y marcara la partida.",
                    version::name, version::number, settings.allowedMod), missing);
            }

            return true;
        }

        void reportMissingSignatures(const game::MissingList& missing, const std::string& bypassState)
        {
            if (missing.empty())
                return;

            auto message = std::format(
                "{} {}\nEjecutable: {}\n\n"
                "No se han encontrado estas firmas (puede que una actualizacion del juego las haya cambiado):\n",
                version::name, version::number, memory::processName());

            for (const auto& name : missing)
                message += std::format("  - {}\n", name);

            message += std::format("\nBypass selectivo: {}", bypassState);

            MessageBoxA(nullptr, message.c_str(), version::name, MB_ICONWARNING);
        }
    }

    void start()
    {
        // vcruntime140_1.dll is also loaded by other programs in the game folder
        if (!game::isStarfield())
            return;

        logger::open(logFile);

        const auto settings = loadSettings(configFile);

        if (settings.showConsole)
            logger::openConsole(std::format("{} - {} {}", version::name, version::fullName, version::number).c_str());

        logger::info("%s %s (%s) cargado en %s", version::name, version::number, version::fullName, memory::processName().c_str());

        // decide before touching any game memory
        const auto order = plugins::readLoadOrder();
        logLoadOrder(order);
        logger::info("[Bypass] AllowedMod: %s", settings.allowedMod.c_str());

        const auto verdict = plugins::evaluate(order, settings.allowedMod);

        game::MissingList missing;
        std::string bypassState;

        if (verdict.allowed)
        {
            logger::info("[Bypass] Bypass selectivo ACTIVO: %s", verdict.reason.c_str());

            if (enableBypass(settings, missing))
            {
                bypassState = std::format("ACTIVO para {}", settings.allowedMod);
                logger::info("[Bypass] Logros habilitados con %s. everModded no se modifica: un comando de consola desactivara los logros y marcara la partida", settings.allowedMod.c_str());
            }
            else
            {
                bypassState = "NO aplicado (no se encontro la firma principal)";
            }
        }
        else
        {
            bypassState = std::format("DESACTIVADO ({})", verdict.reason);
            logger::warn("[Bypass] Bypass selectivo DESACTIVADO: %s", verdict.reason.c_str());
            logger::warn("[Bypass] No se aplica ningun parche de logros y everModded no se modifica: el juego funciona de forma nativa");

            if (settings.showInGameMessage)
            {
                game::setConsoleWarningText(std::format(
                    "{} {}: bypass selectivo DESACTIVADO.\n"
                    "Motivo: {}.\n"
                    "El juego funciona de forma nativa: los mods y la consola desactivan los logros.",
                    version::name, version::number, verdict.reason), missing);
            }
        }

        // unrelated to achievements, so it does not depend on the verdict
        if (settings.runInBackground)
            game::keepRunningInBackground(missing);

        reportMissingSignatures(missing, bypassState);

        if (settings.asiLoader)
            asi::start(settings.asiFolder, settings.asiReloadKey, settings.asiReloadModifier);

        logger::info("Inicializacion completada");
    }
}
