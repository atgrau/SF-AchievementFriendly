#include "log.h"

#include <fstream>
#include <mutex>

namespace logger
{
    namespace
    {
        std::ofstream stream;
        std::mutex mutex;
    }

    void open(const std::filesystem::path& file)
    {
        std::error_code ignored;
        std::filesystem::create_directories(file.parent_path(), ignored);
        stream.open(file, std::ios::trunc);
    }

    void write(std::string_view line)
    {
        const std::scoped_lock lock(mutex);
        if (stream)
            stream << line << std::endl;
    }
}
