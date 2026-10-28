#include "audiomanager.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>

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

bool AudioManager::ResamplePitchVolume(Uint8* src, Uint32 length, const SDL_AudioSpec& spec,
                                       float pitch, float volume, Uint8** outBuf, Uint32* outLen)
{
    *outBuf = nullptr;
    *outLen = 0;

    if (pitch <= 0.0f) pitch = 0.1f;
    if (volume <= 0.0f) return false;

    // Work on 16-bit signed samples.
    if (spec.format != SDL_AUDIO_S16LE && spec.format != SDL_AUDIO_S16BE)
    {
        // Unsupported format: pass through with volume only.
        Uint8* buf = static_cast<Uint8*>(SDL_malloc(length));
        if (buf == nullptr) return false;
        int16_t* samples = reinterpret_cast<int16_t*>(buf);
        const int16_t* srcSamples = reinterpret_cast<const int16_t*>(src);
        const std::size_t sampleCount = length / sizeof(int16_t);
        for (std::size_t i = 0; i < sampleCount; ++i)
        {
            int scaled = static_cast<int>(srcSamples[i]) * volume;
            if (scaled > 32767) scaled = 32767;
            if (scaled < -32768) scaled = -32768;
            samples[i] = static_cast<int16_t>(scaled);
        }
        *outBuf = buf;
        *outLen = length;
        return true;
    }

    const std::size_t srcSampleCount = length / sizeof(int16_t);
    const std::size_t outSampleCount = static_cast<std::size_t>(srcSampleCount / pitch);
    if (outSampleCount == 0)
    {
        return false;
    }

    Uint8* buf = static_cast<Uint8*>(SDL_malloc(outSampleCount * sizeof(int16_t)));
    if (buf == nullptr) return false;

    int16_t* outSamples = reinterpret_cast<int16_t*>(buf);
    const int16_t* srcSamples = reinterpret_cast<const int16_t*>(src);

    for (std::size_t i = 0; i < outSampleCount; ++i)
    {
        float srcPos = static_cast<float>(i) * pitch;
        std::size_t idx0 = static_cast<std::size_t>(srcPos);
        if (idx0 >= srcSampleCount) idx0 = srcSampleCount - 1;
        std::size_t idx1 = idx0 + 1;
        if (idx1 >= srcSampleCount) idx1 = srcSampleCount - 1;
        float frac = srcPos - static_cast<float>(idx0);

        int v0 = srcSamples[idx0];
        int v1 = srcSamples[idx1];
        int interp = static_cast<int>(v0 + (v1 - v0) * frac);
        interp = static_cast<int>(interp * volume);
        if (interp > 32767) interp = 32767;
        if (interp < -32768) interp = -32768;
        outSamples[i] = static_cast<int16_t>(interp);
    }

    *outBuf = buf;
    *outLen = static_cast<Uint32>(outSampleCount * sizeof(int16_t));
    return true;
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
    PlayPitch(name, volume, 1.0f);
}

void AudioManager::PlayPitch(const std::string& name, float volume, float pitch)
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

    Uint8* scaledBuf = nullptr;
    Uint32 scaledLen = 0;
    ResamplePitchVolume(sound.buffer, sound.length, sound.spec, pitch, volume, &scaledBuf, &scaledLen);

    // Do not clear the stream: allow overlapping sounds.
    if (scaledBuf != nullptr)
    {
        SDL_PutAudioStreamData(stream, scaledBuf, static_cast<int>(scaledLen));
        SDL_free(scaledBuf);
    }
    SDL_FlushAudioStream(stream);

    SDL_AudioDeviceID dev = SDL_GetAudioStreamDevice(stream);
    SDL_ResumeAudioDevice(dev);
}

void AudioManager::PlayVariant(const std::string& baseName, int variantCount, float volume)
{
    PlayVariantPitch(baseName, variantCount, volume, 0.0f);
}

void AudioManager::PlayVariantPitch(const std::string& baseName, int variantCount, float volume, float pitchVariation)
{
    // Try variants baseName_1 ... baseName_N, fall back to baseName.
    std::string chosen = baseName;
    for (int i = variantCount; i >= 1; --i)
    {
        std::string variant = baseName + "_" + std::to_string(i);
        if (sounds_.find(variant) != sounds_.end())
        {
            chosen = variant;
            break;
        }
    }

    float pitch = 1.0f;
    if (pitchVariation > 0.0f)
    {
        float jitter = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5f) * 2.0f * pitchVariation;
        pitch = 1.0f + jitter;
    }

    PlayPitch(chosen, volume, pitch);
}

bool AudioManager::PlayVariantPitchAt(const std::string& baseName, int variantCount, float volume,
                                      float pitchVariation, float srcX, float srcY, float maxDistance)
{
    float dx = srcX - listenerX_;
    float dy = srcY - listenerY_;
    float dist = std::sqrt(dx * dx + dy * dy);
    float atten = 1.0f - dist / maxDistance;
    if (atten <= 0.0f) return false;
    if (atten > 1.0f) atten = 1.0f;

    // Try variants baseName_1 ... baseName_N, fall back to baseName.
    std::string chosen = baseName;
    for (int i = variantCount; i >= 1; --i)
    {
        std::string variant = baseName + "_" + std::to_string(i);
        if (sounds_.find(variant) != sounds_.end())
        {
            chosen = variant;
            break;
        }
    }

    float pitch = 1.0f;
    if (pitchVariation > 0.0f)
    {
        float jitter = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5f) * 2.0f * pitchVariation;
        pitch = 1.0f + jitter;
    }

    PlayPitch(chosen, volume * atten, pitch);
    return true;
}

bool AudioManager::PlayAt(const std::string& name, float volume, float srcX, float srcY, float maxDistance)
{
    float dx = srcX - listenerX_;
    float dy = srcY - listenerY_;
    float dist = std::sqrt(dx * dx + dy * dy);
    float atten = 1.0f - dist / maxDistance;
    if (atten <= 0.0f) return false;
    if (atten > 1.0f) atten = 1.0f;
    Play(name, volume * atten);
    return true;
}

void AudioManager::SetListenerPosition(float x, float y)
{
    listenerX_ = x;
    listenerY_ = y;
}
