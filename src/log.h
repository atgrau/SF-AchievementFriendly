#pragma once

// Log written to sfaf.log (and to a console window when ShowConsole is enabled).
// Lines look like: [SFAF] [INFO] 12:34:56 message
namespace sfaf::logger
{
    // Creates (or truncates) the log file
    void open(const fs::path& file);

    // Opens a console window that mirrors every new log line
    void openConsole(const char* title);

    void info(_Printf_format_string_ const char* format, ...);
    void warn(_Printf_format_string_ const char* format, ...);
    void error(_Printf_format_string_ const char* format, ...);
}
