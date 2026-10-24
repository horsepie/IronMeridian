#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <unordered_map>
#include <vector>

class AudioManager
{
public:
    AudioManager() = default;
    ~AudioManager();
    void Shutdown();

    bool LoadSound(const std::string& name, const std::string& path);
    void Play(const std::string& name, float volume = 1.0f);

private:
    struct Sound
    {
        Uint8* buffer = nullptr;
        Uint32 length = 0;
        SDL_AudioSpec spec{};
    };

    std::unordered_map<std::string, Sound> sounds_;
    std::unordered_map<std::string, SDL_AudioStream*> streams_;
    bool shutDown_ = false;
};
