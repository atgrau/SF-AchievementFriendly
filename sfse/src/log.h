#pragma once

#include <filesystem>
#include <format>
#include <string_view>

namespace logger
{
    // Overwrites the log of the previous session. If it cannot be opened, nothing is logged.
    void open(const std::filesystem::path& file);

    void write(std::string_view line);

    template <class... Args>
    void line(std::format_string<Args...> format, Args&&... args)
    {
        write(std::format(format, std::forward<Args>(args)...));
    }
}
