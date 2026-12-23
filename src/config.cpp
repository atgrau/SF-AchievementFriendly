#include "pch.h"
#include "config.h"
#include "log.h"
#include "text.h"
#include "version.h"

namespace sfaf
{
    namespace
    {
        // File format: "Key: value" lines, each one preceded by its "# comment" lines
        class ConfigFile
        {
        public:
            explicit ConfigFile(fs::path path)
                : path_(std::move(path))
            {
                read();
            }

            std::string getString(const char* key, std::string_view fallback, const char* comment)
            {
                return entry(key, fallback, comment).value;
            }

            bool getBool(const char* key, bool fallback, const char* comment)
            {
                const auto& value = entry(key, fallback ? "true" : "false", comment).value;
                const auto lower = text::toLowerAscii(value);

                if (lower == "true" || lower == "1")
                    return true;

                if (lower == "false" || lower == "0")
                    return false;

                logger::warn("[Config] Valor no valido en %s: \"%s\", se usa %s", key, value.c_str(), fallback ? "true" : "false");
                return fallback;
            }

            // Decimal, or hexadecimal with a 0x prefix
            uint32_t getUInt(const char* key, uint32_t fallback, const char* comment)
            {
                const auto& value = entry(key, std::to_string(fallback), comment).value;

                std::string_view digits = value;
                int base = 10;
                if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X'))
                {
                    digits.remove_prefix(2);
                    base = 16;
                }

                uint32_t result{};
                const auto [end, failure] = std::from_chars(digits.data(), digits.data() + digits.size(), result, base);

                if (failure != std::errc{} || end != digits.data() + digits.size())
                {
                    logger::warn("[Config] Valor no valido en %s: \"%s\", se usa %u", key, value.c_str(), fallback);
                    return fallback;
                }

                return result;
            }

            void saveIfChanged()
            {
                if (!changed_)
                    return;

                std::ofstream out(path_, std::ios::trunc);
                if (!out)
                {
                    logger::error("[Config] No se pudo escribir %s", text::toUtf8(path_.wstring()).c_str());
                    return;
                }

                bool first = true;
                for (const auto& item : entries_)
                {
                    if (!first)
                        out << '\n';
                    first = false;

                    std::string_view comment = item.comment;
                    while (!comment.empty())
                    {
                        const auto end = comment.find('\n');
                        out << "# " << comment.substr(0, end) << '\n';
                        comment = end == std::string_view::npos ? std::string_view{} : comment.substr(end + 1);
                    }

                    out << item.key << ": " << item.value << '\n';
                }

                changed_ = false;
            }

        private:
            struct Entry
            {
                std::string key;
                std::string value;
                std::string comment;
            };

            // The returned reference is only valid until the next call
            Entry& entry(const char* key, std::string_view fallback, const char* comment)
            {
                const auto it = std::find_if(entries_.begin(), entries_.end(),
                    [key](const Entry& item) { return item.key == key; });

                if (it == entries_.end())
                {
                    changed_ = true;
                    return entries_.emplace_back(Entry{ key, std::string(fallback), comment });
                }

                if (it->value.empty())
                {
                    changed_ = true;
                    it->value = fallback;
                }

                if (it->comment.empty())
                    it->comment = comment;

                return *it;
            }

            void read()
            {
                std::ifstream in(path_);
                if (!in)
                    return;

                std::string comment;
                std::string rawLine;
                while (std::getline(in, rawLine))
                {
                    const auto line = text::trim(rawLine);

                    if (line.empty())
                        continue;

                    if (line.front() == '#')
                    {
                        if (!comment.empty())
                            comment += '\n';
                        comment += text::trim(std::string_view(line).substr(1));
                        continue;
                    }

                    const auto colon = line.find(':');
                    if (colon == std::string::npos)
                    {
                        // a broken line must not stop the game: report it and keep going
                        logger::error("[Config] Linea no valida en %s: \"%s\"", text::toUtf8(path_.wstring()).c_str(), line.c_str());

                        const auto message = std::format(
                            "Linea no valida en {}:\n\n\"{}\"\n\nSe ignora. Formato esperado: Clave: valor",
                            text::toUtf8(path_.filename().wstring()), line);
                        MessageBoxA(nullptr, message.c_str(), version::name, MB_ICONWARNING);

                        comment.clear();
                        continue;
                    }

                    Entry item{ text::trim(line.substr(0, colon)), text::trim(line.substr(colon + 1)), std::move(comment) };
                    comment.clear();

                    logger::info("[Config] %s: %s", item.key.c_str(), item.value.c_str());
                    entries_.push_back(std::move(item));
                }
            }

            fs::path path_;
            std::vector<Entry> entries_;
            bool changed_{};
        };
    }

    Settings loadSettings(const fs::path& file)
    {
        ConfigFile config(file);
        Settings settings;

        settings.allowedMod = text::trim(config.getString("AllowedMod", "MiModUnico.esm",
            "Nombre del UNICO plugin (.esm/.esp) con el que se mantienen los logros (no distingue mayusculas/minusculas)\n"
            "SFAF solo actua si es el unico plugin activo (linea con *) en %LocalAppData%\\Starfield\\Plugins.txt\n"
            "Con 0 plugins activos, con mas de 1 o si no coincide, SFAF no aplica ningun parche de logros y el juego funciona de forma nativa\n"
            "Ejecutar comandos de consola sigue desactivando los logros y marcando la partida aunque SFAF este activo"));

        settings.showInGameMessage = config.getBool("ShowInGameMessage", false,
            "Cambia el aviso que aparece la primera vez que abres la consola del juego (~)\n"
            "por un mensaje de SFAF que indica si el bypass esta ACTIVO o DESACTIVADO y por que");

        settings.showConsole = config.getBool("ShowConsole", false,
            "Abre una ventana con el log en tiempo real (tambien se guarda en sfaf.log)");

        settings.runInBackground = config.getBool("RunInBackground", true,
            "Evita que el juego se pause al cambiar a otra ventana (no afecta a los logros)");

        settings.asiLoader = config.getBool("AsiLoader", false,
            "Carga los .asi/.dll de la carpeta AsiFolder al iniciar el juego");

        settings.asiFolder = text::trim(config.getString("AsiFolder", "SFAF ASI",
            "Carpeta, relativa a la del juego, de la que se cargan los .asi/.dll"));

        settings.asiReloadKey = config.getUInt("AsiReloadKey", VK_F11,
            "Tecla para recargar los .asi/.dll (codigo de tecla virtual, 122 = F11)\n"
            "Codigos: https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes");

        settings.asiReloadModifier = config.getUInt("AsiReloadModifier", VK_LSHIFT,
            "Tecla que hay que mantener pulsada junto a AsiReloadKey (160 = Shift izquierdo, 0 = ninguna)");

        config.saveIfChanged();
        return settings;
    }
}
