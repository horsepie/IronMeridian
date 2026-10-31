#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>

// Utility for loading simple key=value text files.
class FileManager
{
public:
    static std::unordered_map<std::string, std::string> ReadKeyValueFile(const std::string& path);
};
