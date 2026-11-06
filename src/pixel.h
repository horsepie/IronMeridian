#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

// Deterministic coordinate hash shared by the terrain and the background pipe
// layer so both agree on Wang edge colours (adjacent tiles hash identical
// inputs for the edge they share).
inline unsigned int HashCoords(int x, int y)
{
    unsigned int h = static_cast<unsigned int>(x) * 73856093u
                   ^ static_cast<unsigned int>(y) * 19349663u;
    h ^= h >> 13;
    h *= 0x85ebca6bu;
    h ^= h >> 16;
    return h;
}

// Horizontal edge colour (top/bottom): identified by (boundary row, column).
inline int EdgeColorH(int x, int y) { return static_cast<int>(HashCoords(x, y) & 1u); }

// Vertical edge colour (left/right): identified by (boundary column, row).
inline int EdgeColorV(int x, int y) { return static_cast<int>(HashCoords(x, y) & 1u); }

// Per-stage colour theme: the main plate (type 4) and the parallax background
// shift palette as the player advances, so each stage reads differently.
struct Theme
{
    Uint8 plateBase[3];
    Uint8 plateShade[3];
    Uint8 plateLight[3];
    Uint8 plateLine[3];
    Uint8 plateRivet[3];
    Uint8 bgBase[3];
    Uint8 bgPipe[3];
    Uint8 bgHigh[3];
    Uint8 bgLine[3];
};

inline const Theme& GetTheme(int index)
{
    static const Theme kThemes[] = {
        // 0 grassy green
        {{30,58,26},{18,40,16},{56,96,40},{10,18,8},{90,140,70},
         {14,26,20},{30,54,40},{56,92,64},{8,14,10}},
        // 1 blue steel
        {{26,46,78},{16,30,56},{48,78,120},{8,12,24},{72,110,160},
         {12,18,40},{26,44,84},{52,80,140},{6,8,20}},
        // 2 purple
        {{58,30,78},{40,18,56},{88,50,116},{18,8,26},{120,78,160},
         {26,12,40},{52,28,84},{88,52,140},{14,6,22}},
        // 3 rust / red
        {{78,38,26},{56,24,16},{116,60,40},{26,10,8},{160,88,60},
         {36,16,12},{84,40,28},{140,72,48},{22,8,6}},
        // 4 teal
        {{24,62,58},{14,42,38},{44,92,84},{8,22,20},{70,140,130},
         {10,30,32},{24,60,64},{48,96,100},{6,20,22}},
    };
    const int n = static_cast<int>(sizeof(kThemes) / sizeof(kThemes[0]));
    int i = index % n;
    if (i < 0) i += n;
    return kThemes[i];
}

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

// Build a pure-white silhouette of `src` (same alpha, RGB = 255). Used for a
// one-frame white damage flash — SDL_SetTextureColorMod multiplies, so it can't
// turn a sprite white; a separate white copy is needed.
inline SDL_Texture* MakeWhiteSilhouette(SDL_Renderer* r, SDL_Texture* src)
{
    if (r == nullptr || src == nullptr) return nullptr;
    float sw = 0.0f, sh = 0.0f;
    SDL_GetTextureSize(src, &sw, &sh);
    const int iw = static_cast<int>(sw);
    const int ih = static_cast<int>(sh);
    if (iw <= 0 || ih <= 0) return nullptr;

    SDL_Texture* tmp = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_TARGET, iw, ih);
    if (tmp == nullptr) return nullptr;
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, tmp);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    // Clear to transparent first: the target's initial content is undefined, so
    // without this the sprite's transparent margins inherit garbage alpha and
    // the silhouette becomes a coloured box.
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    SDL_RenderTexture(r, src, nullptr, nullptr);
    SDL_Surface* surf = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, prev);
    SDL_DestroyTexture(tmp);
    if (surf == nullptr) return nullptr;

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(surf->format);
    if (fmt == nullptr) { SDL_DestroySurface(surf); return nullptr; }
    // The white texture is RGBA8888, so the silhouette buffer must be written in
    // RGBA8888 too — `surf`'s format is not guaranteed to match (e.g. ARGB),
    // and a mismatch puts alpha in the wrong byte → an opaque box.
    const SDL_PixelFormatDetails* rgba = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888);
    for (int y = 0; y < surf->h; ++y)
    {
        Uint8* row = static_cast<Uint8*>(surf->pixels) + y * surf->pitch;
        for (int x = 0; x < surf->w; ++x)
        {
            const Uint32 px = *reinterpret_cast<Uint32*>(row + x * fmt->bytes_per_pixel);
            Uint8 rr = 0, gg = 0, bb = 0, aa = 0;
            SDL_GetRGBA(px, fmt, nullptr, &rr, &gg, &bb, &aa);
            *reinterpret_cast<Uint32*>(row + x * fmt->bytes_per_pixel) =
                SDL_MapRGBA(rgba, nullptr, 255, 255, 255, aa);
        }
    }

    SDL_Texture* white = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                           SDL_TEXTUREACCESS_STREAMING, iw, ih);
    if (white == nullptr) { SDL_DestroySurface(surf); return nullptr; }
    SDL_SetTextureScaleMode(white, SDL_SCALEMODE_NEAREST);
    // Honour the sprite's alpha when drawn (otherwise the whole rect renders as
    // an opaque white box).
    SDL_SetTextureBlendMode(white, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(white, nullptr, surf->pixels, surf->pitch);
    SDL_DestroySurface(surf);
    return white;
}

inline void RGBtoHSV(float r, float g, float b, float& h, float& s, float& v)
{
    const float mx = std::max(r, std::max(g, b));
    const float mn = std::min(r, std::min(g, b));
    const float d = mx - mn;
    v = mx;
    s = (mx <= 0.0f) ? 0.0f : d / mx;
    if (d < 1e-6f) { h = 0.0f; return; }
    if (mx == r) h = (g - b) / d;
    else if (mx == g) h = 2.0f + (b - r) / d;
    else h = 4.0f + (r - g) / d;
    h /= 6.0f;
    if (h < 0.0f) h += 1.0f;
}

inline void HSVtoRGB(float h, float s, float v, float& r, float& g, float& b)
{
    h -= std::floor(h);
    const float i = std::floor(h * 6.0f);
    const float f = h * 6.0f - i;
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - f * s);
    const float t = v * (1.0f - (1.0f - f) * s);
    switch (static_cast<int>(i) % 6)
    {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
}

// Build a hue-shifted copy of `src` (RGB hue rotated by `hueOffset` in turns,
// alpha kept). Used to give enemies a per-stage palette without a multiply tint.
inline SDL_Texture* MakeHueShifted(SDL_Renderer* r, SDL_Texture* src, float hueOffset, float valueScale = 1.0f)
{
    if (r == nullptr || src == nullptr) return nullptr;
    float sw = 0.0f, sh = 0.0f;
    SDL_GetTextureSize(src, &sw, &sh);
    const int iw = static_cast<int>(sw);
    const int ih = static_cast<int>(sh);
    if (iw <= 0 || ih <= 0) return nullptr;

    SDL_Texture* tmp = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_TARGET, iw, ih);
    if (tmp == nullptr) return nullptr;
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, tmp);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    SDL_RenderTexture(r, src, nullptr, nullptr);
    SDL_Surface* surf = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, prev);
    SDL_DestroyTexture(tmp);
    if (surf == nullptr) return nullptr;

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(surf->format);
    const SDL_PixelFormatDetails* rgba = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888);
    if (fmt == nullptr || rgba == nullptr) { SDL_DestroySurface(surf); return nullptr; }
    for (int y = 0; y < surf->h; ++y)
    {
        Uint8* row = static_cast<Uint8*>(surf->pixels) + y * surf->pitch;
        for (int x = 0; x < surf->w; ++x)
        {
            const Uint32 px = *reinterpret_cast<Uint32*>(row + x * fmt->bytes_per_pixel);
            Uint8 rr = 0, gg = 0, bb = 0, aa = 0;
            SDL_GetRGBA(px, fmt, nullptr, &rr, &gg, &bb, &aa);
            float h, s, v;
            RGBtoHSV(rr / 255.0f, gg / 255.0f, bb / 255.0f, h, s, v);
            float nr, ng, nb;
            HSVtoRGB(h + hueOffset, s, v * valueScale, nr, ng, nb);
            *reinterpret_cast<Uint32*>(row + x * fmt->bytes_per_pixel) =
                SDL_MapRGBA(rgba, nullptr,
                            static_cast<Uint8>(nr * 255.0f),
                            static_cast<Uint8>(ng * 255.0f),
                            static_cast<Uint8>(nb * 255.0f), aa);
        }
    }

    SDL_Texture* out = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_STREAMING, iw, ih);
    if (out == nullptr) { SDL_DestroySurface(surf); return nullptr; }
    SDL_SetTextureScaleMode(out, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(out, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(out, nullptr, surf->pixels, surf->pitch);
    SDL_DestroySurface(surf);
    return out;
}