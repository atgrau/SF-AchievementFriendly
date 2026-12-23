#include "pch.h"
#include "log.h"
#include "version.h"

#include <share.h>

namespace sfaf::logger
{
    namespace
    {
        std::mutex mutex;
        FILE* file = nullptr;
        bool console = false;

        void write(const char* level, const char* format, va_list args)
        {
            char message[2048];
            vsnprintf(message, sizeof(message), format, args);

            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);

            char line[2200];
            snprintf(line, sizeof(line), "[%s] [%s] %02d:%02d:%02d %s\n",
                version::name, level, local.tm_hour, local.tm_min, local.tm_sec, message);

            // the ASI loader logs from its own thread
            std::lock_guard lock(mutex);

            if (file)
            {
                fputs(line, file);
                fflush(file);
            }

            if (console)
                fputs(line, stdout);
        }
    }

    void open(const fs::path& path)
    {
        std::lock_guard lock(mutex);

        if (file)
            return;

        file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
    }

    void openConsole(const char* title)
    {
        std::lock_guard lock(mutex);

        if (console || !AllocConsole())
            return;

        FILE* stream = nullptr;
        if (freopen_s(&stream, "CONOUT$", "w", stdout) != 0)
            return;

        SetConsoleTitleA(title);
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        console = true;
    }

    void info(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        write("INFO", format, args);
        va_end(args);
    }

    void warn(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        write("WARN", format, args);
        va_end(args);
    }

    void error(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        write("ERR ", format, args);
        va_end(args);
    }
}
