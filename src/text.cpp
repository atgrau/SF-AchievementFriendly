#include "pch.h"
#include "text.h"

namespace sfaf::text
{
    std::string trim(std::string_view value)
    {
        constexpr std::string_view whitespace = " \t\r\n\f\v";

        const auto first = value.find_first_not_of(whitespace);
        if (first == std::string_view::npos)
            return {};

        const auto last = value.find_last_not_of(whitespace);
        return std::string(value.substr(first, last - first + 1));
    }

    std::string toLowerAscii(std::string value)
    {
        for (auto& c : value)
        {
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        }

        return value;
    }

    std::wstring widen(std::string_view value)
    {
        if (value.empty())
            return {};

        const int inputLength = static_cast<int>(value.size());

        for (const UINT codePage : { CP_UTF8, CP_ACP })
        {
            const DWORD flags = codePage == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0;

            const int length = MultiByteToWideChar(codePage, flags, value.data(), inputLength, nullptr, 0);
            if (length <= 0)
                continue;

            std::wstring result(static_cast<size_t>(length), L'\0');
            MultiByteToWideChar(codePage, flags, value.data(), inputLength, result.data(), length);
            return result;
        }

        return {};
    }

    std::string toUtf8(std::wstring_view value)
    {
        if (value.empty())
            return {};

        const int inputLength = static_cast<int>(value.size());

        const int length = WideCharToMultiByte(CP_UTF8, 0, value.data(), inputLength, nullptr, 0, nullptr, nullptr);
        if (length <= 0)
            return {};

        std::string result(static_cast<size_t>(length), '\0');
        WideCharToMultiByte(CP_UTF8, 0, value.data(), inputLength, result.data(), length, nullptr, nullptr);
        return result;
    }

    bool equalsIgnoreCase(std::string_view a, std::string_view b)
    {
        const auto wideA = widen(a);
        const auto wideB = widen(b);

        return CompareStringOrdinal(
            wideA.c_str(), static_cast<int>(wideA.size()),
            wideB.c_str(), static_cast<int>(wideB.size()),
            TRUE) == CSTR_EQUAL;
    }

    std::wstring environmentVariable(const wchar_t* name)
    {
        const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
        if (size == 0)
            return {};

        std::wstring value(size, L'\0');

        const DWORD written = GetEnvironmentVariableW(name, value.data(), size);
        if (written == 0 || written >= size)
            return {};

        value.resize(written);
        return value;
    }
}
