#pragma once

namespace sfaf::text
{
    // Removes leading and trailing whitespace (including the \r of CRLF files)
    std::string trim(std::string_view value);

    std::string toLowerAscii(std::string value);

    // UTF-8 to UTF-16; bytes that are not valid UTF-8 are read with the ANSI code page
    std::wstring widen(std::string_view value);

    // UTF-16 to UTF-8
    std::string toUtf8(std::wstring_view value);

    // Case-insensitive comparison with the same rules Windows uses for file names
    bool equalsIgnoreCase(std::string_view a, std::string_view b);

    // Empty when the environment variable does not exist
    std::wstring environmentVariable(const wchar_t* name);
}
