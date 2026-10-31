#include "file_manager.h"

#include <fstream>
#include <sstream>

std::unordered_map<std::string, std::string> FileManager::ReadKeyValueFile(const std::string& path)
{
    std::unordered_map<std::string, std::string> result;
    std::ifstream file(path);
    if (!file.is_open())
    {
        return result;
    }

    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        const std::size_t pos = line.find('=');
        if (pos == std::string::npos)
        {
            continue;
        }

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);

        // Trim whitespace.
        auto trim = [](std::string& s)
        {
            const std::size_t first = s.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
            {
                s.clear();
                return;
            }
            const std::size_t last = s.find_last_not_of(" \t\r\n");
            s = s.substr(first, last - first + 1);
        };

        trim(key);
        trim(value);
        if (!key.empty())
        {
            result[key] = value;
        }
    }

    return result;
}
