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
    void PlayVariant(const std::string& baseName, int variantCount, float volume = 1.0f);
    void PlayPitch(const std::string& name, float volume, float pitch);
    void PlayVariantPitch(const std::string& baseName, int variantCount, float volume, float pitchVariation = 0.1f);

    // Play at source position with distance attenuation from the listener.
    // Returns false if the sound is beyond maxDistance (silent).
    bool PlayAt(const std::string& name, float volume, float srcX, float srcY, float maxDistance);

    // Play a random variant with pitch variation at source position with distance attenuation.
    bool PlayVariantPitchAt(const std::string& baseName, int variantCount, float volume,
                            float pitchVariation, float srcX, float srcY, float maxDistance);

    // Set the listener (player) position for distance attenuation.
    void SetListenerPosition(float x, float y);

private:
    struct Sound
    {
        Uint8* buffer = nullptr;
        Uint32 length = 0;
        SDL_AudioSpec spec{};
    };

    // Resample int16 PCM data by pitch factor and scale by volume in one pass.
    // pitch = 1.0 is normal; >1.0 is higher/faster; <1.0 is lower/slower.
    // Caller owns returned buffer.
    bool ResamplePitchVolume(Uint8* src, Uint32 length, const SDL_AudioSpec& spec,
                             float pitch, float volume, Uint8** outBuf, Uint32* outLen);

    std::unordered_map<std::string, Sound> sounds_;
    std::unordered_map<std::string, SDL_AudioStream*> streams_;
    float listenerX_ = 0.0f;
    float listenerY_ = 0.0f;
    bool shutDown_ = false;
};
