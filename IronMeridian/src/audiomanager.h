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

    // retrigger == true  : a new play clears any in-flight instance of this
    //                      sound on its stream and starts immediately.
    // retrigger == false : a new play is queued behind any in-flight instance.
    bool LoadSound(const std::string& name, const std::string& path, bool retrigger = true);

    // Read per-sound and master volume multipliers from a key=value file.
    // Missing file is non-fatal: multipliers default to 1.0 (current volumes).
    void LoadVolumes(const std::string& path);

    // Re-read the config if its mtime changed since the last read. Call once
    // per frame so edits to the file take effect live.
    void UpdateVolumes();

    void Play(const std::string& name, float volume = 1.0f);
    void PlayVariant(const std::string& baseName, int variantCount, float volume = 1.0f);
    void PlayPitch(const std::string& name, float volume, float pitch);
    void PlayVariantPitch(const std::string& baseName, int variantCount, float volume, float pitchVariation = 0.1f);

private:
    struct Sound
    {
        Uint8* buffer = nullptr;
        Uint32 length = 0;
        SDL_AudioSpec spec{};
        bool retrigger = true;
    };

    bool EnsureDevice();

    bool ResamplePitchVolume(const Uint8* src, Uint32 length, const SDL_AudioSpec& spec,
                             float pitch, float volume, Uint8** outBuf, Uint32* outLen);

    std::string ChooseVariant(const std::string& baseName, int variantCount) const;

    // Exact-name lookup, falling back to the base sound name (e.g. `shoot` for
    // `shoot_1`), then 1.0. Designed so `shoot = 0.6` attenuates every variant
    // without requiring per-variant lines.
    float GetVolumeMultiplier(const std::string& name) const;

    std::unordered_map<std::string, Sound> sounds_;
    std::unordered_map<std::string, SDL_AudioStream*> streams_;

    SDL_AudioDeviceID device_ = 0;
    SDL_AudioSpec deviceSpec_{};

    // Runtime volume configuration.
    std::string volumePath_;
    Sint64 volumeMtime_ = 0;
    float masterVolume_ = 1.0f;
    std::unordered_map<std::string, float> volumeMultipliers_;

    bool shutDown_ = false;
};
