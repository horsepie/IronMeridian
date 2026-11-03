#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

// Snap a coordinate to the 2x pixel grid used by the terrain and explosion
// effects, so every visual sits on the same chunky 16-bit lattice.
inline float Snap2(float v)
{
    return std::round(v / 2.0f) * 2.0f;
}

// Round a size up to an even value (minimum 2) so blocks stay on the grid.
inline float EvenSize(float v)
{
    if (v < 2.0f) return 2.0f;
    return std::round(v / 2.0f) * 2.0f;
}

// Build a half-display-resolution sprite sheet: each source frame is blitted
// (nearest, no blending) into a halfW x halfH cell. Drawing the result at the
// original display size makes each texel a chunky 2x2 block, and integer cell
// sizes avoid the frame drift a plain 0.5x sheet downscale would cause.
inline SDL_Texture* MakeHalfResSheet(SDL_Renderer* r, SDL_Texture* src,
                                     int cols, int rows, int halfW, int halfH)
{
    if (r == nullptr || src == nullptr || cols <= 0 || rows <= 0 ||
        halfW <= 0 || halfH <= 0)
    {
        return src;
    }
    float sw = 0.0f, sh = 0.0f;
    SDL_GetTextureSize(src, &sw, &sh);
    const int origW = static_cast<int>(sw) / cols;
    const int origH = static_cast<int>(sh) / rows;
    if (origW <= 0 || origH <= 0) return src;

    SDL_Texture* dst = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_TARGET,
                                         cols * halfW, rows * halfH);
    if (dst == nullptr) return src;
    SDL_SetTextureScaleMode(dst, SDL_SCALEMODE_NEAREST);
    // The finished sheet must honour alpha when drawn (the copy pass below uses
    // NONE so cells overwrite cleanly).
    SDL_SetTextureBlendMode(dst, SDL_BLENDMODE_BLEND);

    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, dst);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    for (int row = 0; row < rows; ++row)
    {
        for (int col = 0; col < cols; ++col)
        {
            SDL_FRect s{static_cast<float>(col * origW), static_cast<float>(row * origH),
                        static_cast<float>(origW), static_cast<float>(origH)};
            SDL_FRect d{static_cast<float>(col * halfW), static_cast<float>(row * halfH),
                        static_cast<float>(halfW), static_cast<float>(halfH)};
            SDL_RenderTexture(r, src, &s, &d);
        }
    }
    SDL_SetRenderTarget(r, prev);
    return dst;
}