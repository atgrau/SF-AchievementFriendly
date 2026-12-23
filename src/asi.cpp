#include "pch.h"
#include "asi.h"
#include "log.h"
#include "text.h"

namespace sfaf::asi
{
    namespace
    {
        struct LoadedModule
        {
            std::string name;
            HMODULE handle;
        };

        fs::path folder;
        std::vector<LoadedModule> loaded;

        uint32_t reloadKey{};
        uint32_t reloadModifier{};
        std::atomic_bool reloadRequested = false;
        WNDPROC originalWndProc = nullptr;

        void loadAll()
        {
            std::error_code ec;
            if (!fs::is_directory(folder, ec))
            {
                logger::warn("[ASI] No existe la carpeta %s", text::toUtf8(folder.wstring()).c_str());
                return;
            }

            for (const auto& entry : fs::directory_iterator(folder, ec))
            {
                const auto extension = text::toLowerAscii(text::toUtf8(entry.path().extension().wstring()));
                if (extension != ".asi" && extension != ".dll")
                    continue;

                const auto name = text::toUtf8(entry.path().filename().wstring());

                if (GetModuleHandleW(entry.path().filename().c_str()))
                    logger::info("[ASI] Ya estaba cargado: %s", name.c_str());

                if (const HMODULE module = LoadLibraryW(entry.path().c_str()))
                {
                    loaded.push_back({ name, module });
                    logger::info("[ASI] Cargado: %s", name.c_str());
                }
                else
                {
                    logger::error("[ASI] No se pudo cargar %s (error %lu)", name.c_str(), GetLastError());
                }
            }
        }

        void unloadAll()
        {
            for (auto it = loaded.begin(); it != loaded.end();)
            {
                // a module that unloaded itself counts as unloaded
                MODULEINFO info{};
                const bool stillLoaded = GetModuleInformation(GetCurrentProcess(), it->handle, &info, sizeof(info));

                if (!stillLoaded || FreeLibrary(it->handle))
                {
                    logger::info("[ASI] Descargado: %s", it->name.c_str());
                    it = loaded.erase(it);
                }
                else
                {
                    logger::error("[ASI] No se pudo descargar %s (error %lu)", it->name.c_str(), GetLastError());
                    ++it;
                }
            }
        }

        // Window procedure placed in front of the game's one to catch the reload hotkey
        LRESULT CALLBACK hotkeyWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            if (message == WM_KEYDOWN && wParam == reloadKey &&
                (reloadModifier == 0 || (GetAsyncKeyState(static_cast<int>(reloadModifier)) & 0x8000)))
            {
                reloadRequested = true;
            }

            return CallWindowProcW(originalWndProc, window, message, wParam, lParam);
        }

        void run()
        {
            loadAll();

            while (true)
            {
                // the game window appears some time after the DLL is loaded
                if (!originalWndProc)
                {
                    if (const HWND window = FindWindowA("Starfield", "Starfield"))
                        originalWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(hotkeyWndProc)));
                }

                if (reloadRequested)
                {
                    logger::info("[ASI] Recargando");
                    unloadAll();
                    loadAll();
                    reloadRequested = false;
                }

                std::this_thread::sleep_for(100ms);
            }
        }
    }

    void start(const std::string& relativeFolder, uint32_t key, uint32_t modifier)
    {
        folder = fs::current_path() / text::widen(relativeFolder);
        reloadKey = key;
        reloadModifier = modifier;

        std::thread(run).detach();
    }
}
