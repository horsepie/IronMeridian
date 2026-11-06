#include "background.h"

#include "tilemap.h"
#include "pixel.h"

#include <SDL3/SDL.h>
#include <algorithm>

BackgroundTerrain::~BackgroundTerrain()
{
    Shutdown();
}

void BackgroundTerrain::Shutdown()
{
    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
}

bool BackgroundTerrain::InitFromTileMap(const TileMap& tileMap, SDL_Renderer* renderer, int scale, int theme)
{
    scale_ = scale;
    width_ = tileMap.GetPixelWidth() / scale_;
    height_ = tileMap.GetPixelHeight() / scale_;
    if (width_ <= 0 || height_ <= 0) return false;

    color_.assign(static_cast<std::size_t>(width_) * height_, 0);

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);

    // Themed dark family. Base matches the game's clear colour so the layer is
    // seamless with the letterbox; pipes read as raised metal conduits.
    const Theme& th = GetTheme(theme);
    const Uint8 baseR = th.bgBase[0], baseG = th.bgBase[1], baseB = th.bgBase[2];
    const Uint8 bodyR = th.bgPipe[0], bodyG = th.bgPipe[1], bodyB = th.bgPipe[2];
    const Uint8 highR = th.bgHigh[0], highG = th.bgHigh[1], highB = th.bgHigh[2];
    const Uint8 lineR = th.bgLine[0], lineG = th.bgLine[1], lineB = th.bgLine[2];

    const int tileSize = tileMap.GetTileSize();
    const int tilesX = tileMap.GetWidth();
    const int tilesY = tileMap.GetHeight();
    const int r = 1;  // pipe half-width in texels (3px body + 1px outline)

    for (int ty = 0; ty < tilesY; ++ty)
    {
        for (int tx = 0; tx < tilesX; ++tx)
        {
            const int startX = tx * tileSize / scale_;
            const int startY = ty * tileSize / scale_;
            const int endX = (tx + 1) * tileSize / scale_;
            const int endY = (ty + 1) * tileSize / scale_;
            const int tileW = endX - startX;
            const int tileH = endY - startY;
            if (tileW <= 0 || tileH <= 0) continue;

            // 4-bit pipe mask from shared Wang edge colours:
            // bit0 top, bit1 right, bit2 bottom, bit3 left.
            const int mask = EdgeColorH(tx, ty)
                           | (EdgeColorV(tx + 1, ty) << 1)
                           | (EdgeColorH(tx, ty + 1) << 2)
                           | (EdgeColorV(tx, ty) << 3);

            const int cx = tileW / 2;
            const int cy = tileH / 2;

            auto isPipe = [&](int lx, int ly) -> bool {
                if (lx < 0 || ly < 0 || lx >= tileW || ly >= tileH) return false;
                const int dx = std::abs(lx - cx);
                const int dy = std::abs(ly - cy);
                const bool hub = (dx <= r) && (dy <= r);
                const bool left   = (mask & 8) && (lx <= cx) && (dy <= r);
                const bool right  = (mask & 2) && (lx >= cx) && (dy <= r);
                const bool top    = (mask & 1) && (ly <= cy) && (dx <= r);
                const bool bottom = (mask & 4) && (ly >= cy) && (dx <= r);
                return hub || left || right || top || bottom;
            };

            for (int py = startY; py < endY && py < height_; ++py)
            {
                for (int px = startX; px < endX && px < width_; ++px)
                {
                    const int lx = px - startX;
                    const int ly = py - startY;

                    Uint8 rr = baseR, gg = baseG, bb = baseB;

                    if (isPipe(lx, ly))
                    {
                        // Specular line along the upper/left rim of the pipe.
                        if (ly == cy - r || lx == cx - r) { rr = highR; gg = highG; bb = highB; }
                        else { rr = bodyR; gg = bodyG; bb = bodyB; }
                    }
                    else if (isPipe(lx - 1, ly) || isPipe(lx + 1, ly) ||
                             isPipe(lx, ly - 1) || isPipe(lx, ly + 1))
                    {
                        rr = lineR; gg = lineG; bb = lineB;
                    }

                    const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
                    color_[idx] = SDL_MapRGBA(fmt, nullptr, rr, gg, bb, 255);
                }
            }
        }
    }

    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
    }
    texture_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, width_, height_);
    if (texture_ == nullptr) return false;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);

    RebuildTexture(renderer);
    return true;
}

void BackgroundTerrain::RebuildTexture(SDL_Renderer* renderer)
{
    (void)renderer;
    if (texture_ == nullptr) return;
    SDL_UpdateTexture(texture_, nullptr, color_.data(), width_ * sizeof(Uint32));
}

void BackgroundTerrain::Render(SDL_Renderer* renderer, float cameraX, float cameraY)
{
    if (texture_ == nullptr) return;
    SDL_FRect dst{-cameraX, -cameraY,
                  static_cast<float>(width_ * scale_),
                  static_cast<float>(height_ * scale_)};
    SDL_RenderTexture(renderer, texture_, nullptr, &dst);
}