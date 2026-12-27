#include "config.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace config
{
    namespace
    {
        char lower(char c)
        {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
        }

        std::string lower(std::string_view text)
        {
            std::string result(text);
            for (auto& c : result)
                c = lower(c);
            return result;
        }

        std::string_view trim(std::string_view text)
        {
            constexpr std::string_view blanks = " \t\r";
            const auto first = text.find_first_not_of(blanks);
            if (first == std::string_view::npos)
                return {};
            return text.substr(first, text.find_last_not_of(blanks) - first + 1);
        }

        std::optional<bool> readBool(std::string_view text)
        {
            if (sameName(text, "true"))
                return true;
            if (sameName(text, "false"))
                return false;
            return std::nullopt;
        }

        bool validName(std::string_view name)
        {
            if (name.size() < 5 || name.find_first_of("*?/\\:\"<>|") != std::string_view::npos)
                return false;

            const auto extension = name.substr(name.size() - 4);
            return sameName(extension, ".esm") || sameName(extension, ".esp") || sameName(extension, ".esl");
        }

        bool validSha256(std::string_view hash)
        {
            return hash.size() == 64 && hash.find_first_not_of("0123456789abcdef") == std::string_view::npos;
        }

        // These return what is wrong with the line, or an empty string

        std::string readGeneral(std::string_view key, std::string_view value, std::optional<bool>& active)
        {
            if (!sameName(key, "enabled"))
                return std::format("unknown key \"{}\" in [General]", key);
            if (active)
                return "\"enabled\" is repeated";
            active = readBool(value);
            return active ? "" : "\"enabled\" must be true or false";
        }

        std::string readMod(std::string_view name, std::string_view hash, std::vector<Mod>& mods)
        {
            if (!validName(name))
                return std::format("\"{}\" is not an exact file name (.esm, .esp or .esl, no wildcards)", name);

            Mod mod{ .file = std::string(name), .sha256 = lower(hash) };
            if (!mod.sha256.empty() && !validSha256(mod.sha256))
                return std::format("the SHA-256 of {} must have 64 hexadecimal digits", name);

            if (std::any_of(mods.begin(), mods.end(), [&](const Mod& other) { return sameName(other.file, mod.file); }))
                return std::format("{} is listed twice", name);

            mods.push_back(std::move(mod));
            return {};
        }
    }

    bool sameName(std::string_view a, std::string_view b)
    {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return lower(x) == lower(y); });
    }

    std::optional<Config> parse(std::string_view content, std::string& error)
    {
        if (content.starts_with("\xEF\xBB\xBF"))
            content.remove_prefix(3);

        Config config;
        std::optional<bool> active;
        std::string section;

        for (int number = 1; !content.empty(); number++)
        {
            const auto end = content.find('\n');
            const auto line = trim(content.substr(0, end));
            content.remove_prefix(end == std::string_view::npos ? content.size() : end + 1);

            if (line.empty() || line.front() == ';')
                continue;

            std::string problem;
            if (line.front() == '[' && line.back() == ']')
            {
                section = lower(trim(line.substr(1, line.size() - 2)));
                if (section != "general" && section != "mods")
                    problem = std::format("unknown section {}", line);
            }
            else
            {
                // a file name can contain '=', a value here cannot
                const auto equals = section == "mods" ? line.rfind('=') : line.find('=');
                const auto key = trim(line.substr(0, equals));
                const auto value = equals == std::string_view::npos ? std::string_view{} : trim(line.substr(equals + 1));

                if (section == "general")
                    problem = readGeneral(key, value, active);
                else if (section == "mods")
                    problem = readMod(key, value, config.mods);
                else
                    problem = "text before the first section";
            }

            if (!problem.empty())
            {
                error = std::format("line {}: {}", number, problem);
                return std::nullopt;
            }
        }

        if (!active)
        {
            error = "[General] needs enabled = true or false";
            return std::nullopt;
        }
        config.active = *active;
        return config;
    }

    std::optional<Config> load(const std::filesystem::path& file, std::string& error)
    {
        std::ifstream in(file, std::ios::binary);
        if (!in)
        {
            error = "file not found or not readable";
            return std::nullopt;
        }

        const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (in.bad())
        {
            error = "read error";
            return std::nullopt;
        }
        return parse(content, error);
    }
}
