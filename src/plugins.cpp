#include "pch.h"
#include "plugins.h"
#include "text.h"

namespace sfaf::plugins
{
    fs::path loadOrderFile()
    {
        // This runs inside DllMain (loader lock), so the folder comes from the environment:
        // SHGetKnownFolderPath may load shell32/COM and deadlock there.
        fs::path localAppData = text::environmentVariable(L"LOCALAPPDATA");

        if (localAppData.empty())
        {
            const auto userProfile = text::environmentVariable(L"USERPROFILE");
            if (userProfile.empty())
                return {};

            localAppData = fs::path(userProfile) / L"AppData" / L"Local";
        }

        return localAppData / L"Starfield" / L"Plugins.txt";
    }

    LoadOrder readLoadOrder()
    {
        LoadOrder order;
        order.file = loadOrderFile();

        if (order.file.empty())
            return order;

        std::ifstream in(order.file);
        if (!in)
            return order;

        order.fileFound = true;

        constexpr std::string_view utf8Bom = "\xEF\xBB\xBF";

        std::string rawLine;
        bool firstLine = true;
        while (std::getline(in, rawLine))
        {
            std::string_view view = rawLine;
            if (firstLine && view.starts_with(utf8Bom))
                view.remove_prefix(utf8Bom.size());
            firstLine = false;

            const auto line = text::trim(view);

            if (line.empty() || line.front() == '#')
                continue;

            if (line.front() != '*')
            {
                order.inactiveCount++;
                continue;
            }

            auto name = text::trim(std::string_view(line).substr(1));
            if (name.empty())
                continue;

            const bool duplicate = std::any_of(order.active.begin(), order.active.end(),
                [&name](const std::string& other) { return text::equalsIgnoreCase(other, name); });

            if (!duplicate)
                order.active.push_back(std::move(name));
        }

        return order;
    }

    Verdict evaluate(const LoadOrder& order, const std::string& allowedMod)
    {
        if (allowedMod.empty())
            return { false, "AllowedMod esta vacio en sfaf.cfg" };

        if (!order.fileFound)
            return { false, "no se encontro Plugins.txt (0 mods activos)" };

        if (order.active.empty())
            return { false, "no hay ningun mod activo en Plugins.txt" };

        if (order.active.size() > 1)
            return { false, std::format("hay {} mods activos y solo se permite 1 ({})", order.active.size(), allowedMod) };

        if (!text::equalsIgnoreCase(order.active.front(), allowedMod))
            return { false, std::format("el unico mod activo ({}) no coincide con AllowedMod ({})", order.active.front(), allowedMod) };

        return { true, std::format("{} es el unico mod activo", allowedMod) };
    }
}
