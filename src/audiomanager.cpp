#include "audiomanager.h"

#include <SDL3/SDL.h>

AudioManager::~AudioManager()
{
    Shutdown();
}

void AudioManager::Shutdown()
{
    if (shutDown_) return;
    shutDown_ = true;
    for (auto& kv : streams_)
    {
        if (kv.second != nullptr)
        {
            SDL_DestroyAudioStream(kv.second);
        }
    }
    for (auto& kv : sounds_)
    {
        if (kv.second.buffer != nullptr)
        {
            SDL_free(kv.second.buffer);
        }
    }
}

bool AudioManager::LoadSound(const std::string& name, const std::string& path)
{
    Sound sound;
    if (!SDL_LoadWAV(path.c_str(), &sound.spec, &sound.buffer, &sound.length))
    {
        SDL_Log("SDL_LoadWAV failed: %s", SDL_GetError());
        return false;
    }
    sounds_[name] = sound;
    return true;
}

void AudioManager::Play(const std::string& name, float volume)
{
    auto it = sounds_.find(name);
    if (it == sounds_.end()) return;

    Sound& sound = it->second;

    SDL_AudioStream* stream = nullptr;
    auto sit = streams_.find(name);
    if (sit == streams_.end())
    {
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sound.spec, nullptr, nullptr);
        if (stream == nullptr)
        {
            SDL_Log("OpenAudioDeviceStream failed: %s", SDL_GetError());
            return;
        }
        streams_[name] = stream;
    }
    else
    {
        stream = sit->second;
    }

    SDL_ClearAudioStream(stream);
    SDL_PutAudioStreamData(stream, sound.buffer, static_cast<int>(sound.length));
    SDL_FlushAudioStream(stream);

    SDL_AudioDeviceID dev = SDL_GetAudioStreamDevice(stream);
    SDL_ResumeAudioDevice(dev);

    (void)volume;
}
