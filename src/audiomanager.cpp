#include "audiomanager.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_filesystem.h>

#include "file_manager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

extern "C" {
#include <xmp.h>
}

AudioManager::~AudioManager()
{
    Shutdown();
}

namespace {

// "shoot_1" -> "shoot"; "footstep" -> "footstep"; "a_1_2" -> "a_1".
std::string BaseSoundName(const std::string& name)
{
    const auto pos = name.find_last_of('_');
    if (pos == std::string::npos || pos + 1 >= name.size())
    {
        return name;
    }
    for (std::size_t i = pos + 1; i < name.size(); ++i)
    {
        if (name[i] < '0' || name[i] > '9')
        {
            return name;
        }
    }
    return name.substr(0, pos);
}

} // namespace

float AudioManager::GetVolumeMultiplier(const std::string& name) const
{
    auto it = volumeMultipliers_.find(name);
    if (it != volumeMultipliers_.end())
    {
        return it->second;
    }

    const std::string base = BaseSoundName(name);
    if (base != name)
    {
        it = volumeMultipliers_.find(base);
        if (it != volumeMultipliers_.end())
        {
            return it->second;
        }
    }

    return 1.0f;
}

void AudioManager::LoadVolumes(const std::string& path)
{
    volumePath_ = path;
    volumeMtime_ = 0;
    masterVolume_ = 1.0f;
    volumeMultipliers_.clear();

    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(path.c_str(), &info))
    {
        // No config file: defaults (all 1.0) already in place. Do not treat
        // this as an error, because a user may create the file later.
        return;
    }
    volumeMtime_ = info.modify_time;

    const auto values = FileManager::ReadKeyValueFile(path);
    for (const auto& kv : values)
    {
        if (kv.first == "master")
        {
            try
            {
                masterVolume_ = std::stof(kv.second);
            }
            catch (...)
            {
                SDL_Log("audio.txt: invalid master value '%s' (using 1.0)", kv.second.c_str());
                masterVolume_ = 1.0f;
            }
            if (masterVolume_ < 0.0f) masterVolume_ = 0.0f;
            // No upper clamp here: PlayPitch clamps the combined effective
            // volume to [0, 1] anyway, so values > 1 only matter if someone
            // later edits ResamplePitchVolume's per-sample limiter.
        }
        else
        {
            try
            {
                float v = std::stof(kv.second);
                if (v < 0.0f) v = 0.0f;
                volumeMultipliers_[kv.first] = v;
            }
            catch (...)
            {
                SDL_Log("audio.txt: invalid volume for '%s' (ignored)", kv.first.c_str());
            }
        }
    }
}

void AudioManager::UpdateVolumes()
{
    if (volumePath_.empty()) return;

    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(volumePath_.c_str(), &info))
    {
        return; // file removed; keep last-loaded values
    }
    if (info.modify_time == volumeMtime_ && volumeMtime_ != 0)
    {
        return; // unchanged since last load
    }
    LoadVolumes(volumePath_);
}

void AudioManager::Shutdown()
{
    if (shutDown_) return;
    shutDown_ = true;

    StopMusic();

    // Destroy bound streams before the device. SDL_DestroyAudioStream on a
    // bound stream unbinds it from the device automatically.
    for (auto& kv : streams_)
    {
        if (kv.second != nullptr)
        {
            SDL_DestroyAudioStream(kv.second);
        }
    }
    streams_.clear();

    if (device_ != 0)
    {
        SDL_CloseAudioDevice(device_);
        device_ = 0;
    }

    // Free sample buffers and clear the map so no dangling buffer pointers
    // remain reachable if a late Play* call sneaks through. Combined with the
    // shutDown_ guard at the top of PlayPitch, this enforces the invariant that
    // post-Shutdown accesses are harmless.
    for (auto& kv : sounds_)
    {
        if (kv.second.buffer != nullptr)
        {
            SDL_free(kv.second.buffer);
        }
    }
    sounds_.clear();
}

bool AudioManager::EnsureDevice()
{
    if (device_ != 0) return true;

    // Open a single shared playback device with a reasonable default spec.
    // SDL negotiates to something close if the requested format is not
    // supported by the backend.
    SDL_AudioSpec desired{};
    desired.format = SDL_AUDIO_F32;
    desired.channels = 2;
    desired.freq = 48000;

    device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &desired);
    if (device_ == 0)
    {
        SDL_Log("SDL_OpenAudioDevice failed: %s", SDL_GetError());
        return false;
    }

    if (!SDL_GetAudioDeviceFormat(device_, &deviceSpec_, nullptr))
    {
        SDL_Log("SDL_GetAudioDeviceFormat failed: %s", SDL_GetError());
        // Best guess: the desired spec is what the backend most likely chose.
        deviceSpec_ = desired;
    }

    SDL_ResumeAudioDevice(device_);
    return true;
}

bool AudioManager::ResamplePitchVolume(const Uint8* src, Uint32 length, const SDL_AudioSpec& spec,
                                       float pitch, float volume, Uint8** outBuf, Uint32* outLen)
{
    *outBuf = nullptr;
    *outLen = 0;

    if (pitch <= 0.0f) pitch = 0.1f;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    const int channels = (spec.channels > 0) ? spec.channels : 1;

    int sampleSize = 0;
    bool isUnsigned = false;
    switch (spec.format)
    {
        case SDL_AUDIO_U8:   sampleSize = 1; isUnsigned = true; break;
        case SDL_AUDIO_S8:   sampleSize = 1; break;
        case SDL_AUDIO_S16LE: case SDL_AUDIO_S16BE: sampleSize = 2; break;
        case SDL_AUDIO_F32LE: case SDL_AUDIO_F32BE: sampleSize = 4; break;
        default:
            return false;
    }

    const std::size_t frameBytes =
        static_cast<std::size_t>(sampleSize) * static_cast<std::size_t>(channels);
    const std::size_t srcFrameCount = length / frameBytes;
    if (srcFrameCount == 0) return false;

    std::vector<float> srcSamples(srcFrameCount * static_cast<std::size_t>(channels));
    for (std::size_t i = 0; i < srcFrameCount; ++i)
    {
        const Uint8* framePtr = src + i * frameBytes;
        for (int c = 0; c < channels; ++c)
        {
            const Uint8* p = framePtr + static_cast<std::size_t>(c) * static_cast<std::size_t>(sampleSize);
            float v = 0.0f;
            if (sampleSize == 1)
            {
                if (isUnsigned)
                    v = (static_cast<float>(p[0]) - 128.0f) / 128.0f;
                else
                    v = static_cast<float>(static_cast<signed char>(p[0])) / 128.0f;
            }
            else if (sampleSize == 2)
            {
                int16_t s;
                if (spec.format == SDL_AUDIO_S16LE)
                    s = static_cast<int16_t>(static_cast<Uint16>(p[0]) |
                                             (static_cast<Uint16>(p[1]) << 8));
                else
                    s = static_cast<int16_t>((static_cast<Uint16>(p[0]) << 8) |
                                             static_cast<Uint16>(p[1]));
                v = static_cast<float>(s) / 32768.0f;
            }
            else
            {
                float f;
                if (spec.format == SDL_AUDIO_F32LE)
                {
                    std::memcpy(&f, p, sizeof(f));
                }
                else
                {
                    Uint8 tmp[4] = { p[3], p[2], p[1], p[0] };
                    std::memcpy(&f, tmp, sizeof(f));
                }
                v = f;
            }
            srcSamples[i * static_cast<std::size_t>(channels) + static_cast<std::size_t>(c)] = v;
        }
    }

    const std::size_t outFrameCount =
        static_cast<std::size_t>(static_cast<float>(srcFrameCount) / pitch);
    if (outFrameCount == 0) return false;

    Uint8* buf = static_cast<Uint8*>(SDL_malloc(outFrameCount * frameBytes));
    if (buf == nullptr) return false;

    for (std::size_t i = 0; i < outFrameCount; ++i)
    {
        const float srcPos = static_cast<float>(i) * pitch;
        std::size_t idx0 = static_cast<std::size_t>(srcPos);
        if (idx0 >= srcFrameCount) idx0 = srcFrameCount - 1;
        std::size_t idx1 = idx0 + 1;
        if (idx1 >= srcFrameCount) idx1 = srcFrameCount - 1;
        const float frac = srcPos - static_cast<float>(idx0);

        Uint8* frameOut = buf + i * frameBytes;
        for (int c = 0; c < channels; ++c)
        {
            const std::size_t cc = static_cast<std::size_t>(c);
            const std::size_t ch = static_cast<std::size_t>(channels);
            const float v0 = srcSamples[idx0 * ch + cc];
            const float v1 = srcSamples[idx1 * ch + cc];
            float interp = v0 + (v1 - v0) * frac;
            interp *= volume;
            if (interp > 1.0f) interp = 1.0f;
            if (interp < -1.0f) interp = -1.0f;

            Uint8* p = frameOut + cc * static_cast<std::size_t>(sampleSize);
            if (sampleSize == 1)
            {
                if (isUnsigned)
                    p[0] = static_cast<Uint8>(interp * 127.0f + 128.0f);
                else
                    p[0] = static_cast<Uint8>(static_cast<signed char>(interp * 127.0f));
            }
            else if (sampleSize == 2)
            {
                int16_t s = static_cast<int16_t>(interp * 32767.0f);
                if (spec.format == SDL_AUDIO_S16LE)
                {
                    p[0] = static_cast<Uint8>(s & 0xFF);
                    p[1] = static_cast<Uint8>((s >> 8) & 0xFF);
                }
                else
                {
                    p[0] = static_cast<Uint8>((s >> 8) & 0xFF);
                    p[1] = static_cast<Uint8>(s & 0xFF);
                }
            }
            else
            {
                if (spec.format == SDL_AUDIO_F32LE)
                {
                    std::memcpy(p, &interp, sizeof(interp));
                }
                else
                {
                    Uint8 tmp[4];
                    std::memcpy(tmp, &interp, sizeof(interp));
                    p[0] = tmp[3]; p[1] = tmp[2]; p[2] = tmp[1]; p[3] = tmp[0];
                }
            }
        }
    }

    *outBuf = buf;
    *outLen = static_cast<Uint32>(outFrameCount * frameBytes);
    return true;
}

bool AudioManager::LoadSound(const std::string& name, const std::string& path, bool retrigger)
{
    if (shutDown_) return false;

    if (!EnsureDevice())
    {
        return false;
    }

    Sound sound;
    // Missing files are optional (e.g. numbered pitch variants); skip silently
    // and let PlayVariant fall back to the base sound. Only warn when a file
    // exists but cannot be decoded.
    if (!std::filesystem::exists(path))
    {
        return false;
    }
    if (!SDL_LoadWAV(path.c_str(), &sound.spec, &sound.buffer, &sound.length))
    {
        SDL_Log("SDL_LoadWAV failed for '%s': %s", name.c_str(), SDL_GetError());
        return false;
    }
    sound.retrigger = retrigger;
    sounds_[name] = sound;

    // Create a stream that converts from the sound's native format to the
    // shared device's format, and bind it. All streams share one device; SDL
    // mixes them internally.
    SDL_AudioStream* stream = SDL_CreateAudioStream(&sound.spec, &deviceSpec_);
    if (stream == nullptr)
    {
        SDL_Log("SDL_CreateAudioStream failed for '%s': %s", name.c_str(), SDL_GetError());
        return true; // sound data is loaded; it just cannot play
    }
    if (!SDL_BindAudioStream(device_, stream))
    {
        SDL_Log("SDL_BindAudioStream failed for '%s': %s", name.c_str(), SDL_GetError());
        SDL_DestroyAudioStream(stream);
        return true;
    }
    streams_[name] = stream;
    return true;
}

std::string AudioManager::ChooseVariant(const std::string& baseName, int variantCount) const
{
    std::vector<std::string> available;
    if (sounds_.find(baseName) != sounds_.end())
    {
        available.push_back(baseName);
    }
    for (int i = 1; i <= variantCount; ++i)
    {
        std::string variant = baseName + "_" + std::to_string(i);
        if (sounds_.find(variant) != sounds_.end())
        {
            available.push_back(variant);
        }
    }
    if (available.empty()) return baseName;
    return available[static_cast<std::size_t>(rand()) % available.size()];
}

void AudioManager::Play(const std::string& name, float volume)
{
    PlayPitch(name, volume, 1.0f);
}

void AudioManager::PlayPitch(const std::string& name, float volume, float pitch)
{
    if (shutDown_) return;

    auto it = sounds_.find(name);
    if (it == sounds_.end()) return;

    Sound& sound = it->second;

    if (masterVolume_ <= 0.0f) return; // muted at master level

    // Combine the caller's volume with the master and per-sound multipliers.
    // Clamp to [0, 1] so ResamplePitchVolume's per-sample limiter is not the
    // first thing that sees an out-of-range value.
    float effective = volume * masterVolume_ * GetVolumeMultiplier(name);
    if (effective < 0.0f) effective = 0.0f;
    if (effective > 1.0f) effective = 1.0f;

    auto sit = streams_.find(name);
    if (sit == streams_.end()) return; // stream failed to create; sound can't play

    SDL_AudioStream* stream = sit->second;

    if (sound.retrigger)
    {
        SDL_ClearAudioStream(stream);
    }

    // Backlog cap in seconds, so a source/device rate mismatch does not cause
    // the cap to fire when nothing is actually wrong.
    if (sound.spec.freq > 0)
    {
        const int bytesPerSample =
            (sound.spec.format == SDL_AUDIO_U8 || sound.spec.format == SDL_AUDIO_S8) ? 1
          : (sound.spec.format == SDL_AUDIO_S16LE || sound.spec.format == SDL_AUDIO_S16BE) ? 2
          : 4;
        const int channels = (sound.spec.channels > 0) ? sound.spec.channels : 1;

        const double srcSeconds =
            static_cast<double>(sound.length) /
            (static_cast<double>(sound.spec.freq) * channels * bytesPerSample);

        const int queued = SDL_GetAudioStreamQueued(stream);
        if (queued > 0)
        {
            const double queuedSeconds =
                static_cast<double>(queued) /
                (static_cast<double>(sound.spec.freq) * channels * bytesPerSample);
            if (queuedSeconds > srcSeconds * 4.0)
            {
                return;
            }
        }
    }

    Uint8* scaledBuf = nullptr;
    Uint32 scaledLen = 0;
    if (!ResamplePitchVolume(sound.buffer, sound.length, sound.spec, pitch, effective,
                             &scaledBuf, &scaledLen))
    {
        return;
    }

    if (scaledBuf != nullptr)
    {
        if (!SDL_PutAudioStreamData(stream, scaledBuf, static_cast<int>(scaledLen)))
        {
            SDL_Log("SDL_PutAudioStreamData failed for '%s': %s", name.c_str(), SDL_GetError());
        }
        SDL_free(scaledBuf);
    }
}

void AudioManager::PlayVariant(const std::string& baseName, int variantCount, float volume)
{
    PlayVariantPitch(baseName, variantCount, volume, 0.0f);
}

void AudioManager::PlayVariantPitch(const std::string& baseName, int variantCount, float volume, float pitchVariation)
{
    if (shutDown_) return;

    const std::string chosen = ChooseVariant(baseName, variantCount);
    if (sounds_.find(chosen) == sounds_.end()) return;

    float pitch = 1.0f;
    if (pitchVariation > 0.0f)
    {
        float jitter = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5f) * 2.0f * pitchVariation;
        pitch = 1.0f + jitter;
    }

    PlayPitch(chosen, volume, pitch);
}

bool AudioManager::LoadMusic(const std::string& path, int volumePercent)
{
    if (shutDown_) return false;
    if (!EnsureDevice()) return false;

    StopMusic();

    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        SDL_Log("LoadMusic: cannot open %s", path.c_str());
        return false;
    }
    std::vector<char> data((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    if (data.empty())
    {
        SDL_Log("LoadMusic: empty file %s", path.c_str());
        return false;
    }

    xmp_context ctx = xmp_create_context();
    if (ctx == nullptr)
    {
        SDL_Log("LoadMusic: xmp_create_context failed");
        return false;
    }
    if (xmp_load_module_from_memory(ctx, data.data(), static_cast<long>(data.size())) != 0)
    {
        SDL_Log("LoadMusic: unsupported module %s", path.c_str());
        xmp_free_context(ctx);
        return false;
    }
    // Render in mono: libxmp's stereo downmix clips badly on multi-channel
    // modules (e.g. 8-channel XM), while mono is clean and the volume control
    // works correctly. SDL3 upmixes mono to the device's stereo output.
    if (xmp_start_player(ctx, 44100, 1) != 0)
    {
        SDL_Log("LoadMusic: xmp_start_player failed");
        xmp_release_module(ctx);
        xmp_free_context(ctx);
        return false;
    }
    if (volumePercent < 0) volumePercent = 0;
    if (volumePercent > 100) volumePercent = 100;
    xmp_set_player(ctx, XMP_PLAYER_VOLUME, volumePercent);

    SDL_AudioSpec srcSpec{};
    srcSpec.format = SDL_AUDIO_S16LE;
    srcSpec.channels = 1;
    srcSpec.freq = 44100;
    musicStream_ = SDL_CreateAudioStream(&srcSpec, &deviceSpec_);
    if (musicStream_ == nullptr)
    {
        SDL_Log("LoadMusic: SDL_CreateAudioStream failed: %s", SDL_GetError());
        xmp_end_player(ctx);
        xmp_release_module(ctx);
        xmp_free_context(ctx);
        return false;
    }
    SDL_BindAudioStream(device_, musicStream_);
    musicCtx_ = ctx;
    musicPlaying_ = false;
    return true;
}

void AudioManager::PlayMusic()
{
    if (musicCtx_ != nullptr && musicStream_ != nullptr)
    {
        musicPlaying_ = true;
    }
}

void AudioManager::StopMusic()
{
    musicPlaying_ = false;
    if (musicStream_ != nullptr)
    {
        SDL_DestroyAudioStream(musicStream_);
        musicStream_ = nullptr;
    }
    if (musicCtx_ != nullptr)
    {
        xmp_context ctx = static_cast<xmp_context>(musicCtx_);
        xmp_end_player(ctx);
        xmp_release_module(ctx);
        xmp_free_context(ctx);
        musicCtx_ = nullptr;
    }
}

void AudioManager::UpdateMusic()
{
    if (shutDown_ || !musicPlaying_ || musicCtx_ == nullptr || musicStream_ == nullptr)
    {
        return;
    }
    // Keep roughly 2 seconds queued so the device never starves, but avoid
    // building an unbounded backlog. (Mono 16-bit = 2 bytes/sample.)
    if (SDL_GetAudioStreamQueued(musicStream_) > 44100 * 2 * 2)
    {
        return;
    }
    // Decode ~1024 mono 16-bit frames per call. The 4th arg is a loop count
    // (not a boolean): use a large value so the track repeats indefinitely.
    const int bytes = 1024 * 2;
    std::vector<char> buffer(static_cast<std::size_t>(bytes));
    xmp_context ctx = static_cast<xmp_context>(musicCtx_);
    if (xmp_play_buffer(ctx, buffer.data(), bytes, 1000000) == 0)
    {
        SDL_PutAudioStreamData(musicStream_, buffer.data(), bytes);
    }
}