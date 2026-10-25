#include "pixelterrain.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>

bool PixelTerrain::InitFromTileMap(const TileMap& tileMap, SDL_Renderer* renderer, int scale)
{
    dirtyFull_ = true;
    hasDirty_ = false;
    scale_ = scale;
    width_ = tileMap.GetPixelWidth() / scale_;
    height_ = tileMap.GetPixelHeight() / scale_;
    if (width_ <= 0 || height_ <= 0) return false;

    solid_.assign(static_cast<std::size_t>(width_) * height_, 0);
    color_.assign(static_cast<std::size_t>(width_) * height_, 0);

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);

    for (int ty = 0; ty < tileMap.GetHeight(); ++ty)
    {
        for (int tx = 0; tx < tileMap.GetWidth(); ++tx)
        {
            if (!tileMap.IsSolid(tx, ty)) continue;

            Uint8 r = 70, g = 70, b = 80;
            if (tileMap.IsDestructible(tx, ty))
            {
                r = 120; g = 170; b = 100;
            }

            int startX = tx * tileMap.GetTileSize() / scale_;
            int startY = ty * tileMap.GetTileSize() / scale_;
            int endX = (tx + 1) * tileMap.GetTileSize() / scale_;
            int endY = (ty + 1) * tileMap.GetTileSize() / scale_;

            Uint32 col = SDL_MapRGBA(fmt, nullptr, r, g, b, 255);
            for (int py = startY; py < endY && py < height_; ++py)
            {
                for (int px = startX; px < endX && px < width_; ++px)
                {
                    solid_[py * width_ + px] = 1;
                    color_[py * width_ + px] = col;
                }
            }
        }
    }

    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
    }
    texture_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width_, height_);
    if (texture_ == nullptr) return false;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);

    RebuildTexture(renderer);
    dirtyFull_ = false;
    hasDirty_ = false;
    return true;
}

bool PixelTerrain::IsSolid(int px, int py) const
{
    if (px < 0 || py < 0 || px >= width_ || py >= height_) return true;
    return solid_[py * width_ + px] == 1;
}

void PixelTerrain::CarveCircle(int cx, int cy, int radius)
{
    int tcx = cx / scale_;
    int tcy = cy / scale_;
    int tr = std::max(1, radius / scale_);

    int minX = std::max(0, tcx - tr);
    int maxX = std::min(width_ - 1, tcx + tr);
    int minY = std::max(0, tcy - tr);
    int maxY = std::min(height_ - 1, tcy + tr);

    for (int py = minY; py <= maxY; ++py)
    {
        for (int px = minX; px <= maxX; ++px)
        {
            int dx = px - tcx;
            int dy = py - tcy;
            if (dx * dx + dy * dy <= tr * tr)
            {
                int idx = py * width_ + px;
                if (solid_[idx])
                {
                    solid_[idx] = 0;
                    color_[idx] = 0;
                }
            }
        }
    }

    // Track dirty region for incremental texture upload
    if (!hasDirty_)
    {
        dirtyX_ = minX; dirtyY_ = minY; dirtyW_ = maxX - minX + 1; dirtyH_ = maxY - minY + 1;
        hasDirty_ = true;
    }
    else
    {
        int nx = std::min(dirtyX_, minX);
        int ny = std::min(dirtyY_, minY);
        int nx2 = std::max(dirtyX_ + dirtyW_ - 1, maxX);
        int ny2 = std::max(dirtyY_ + dirtyH_ - 1, maxY);
        dirtyX_ = nx; dirtyY_ = ny; dirtyW_ = nx2 - nx + 1; dirtyH_ = ny2 - ny + 1;
    }
}

void PixelTerrain::Render(SDL_Renderer* renderer, float cameraX, float cameraY)
{
    if (texture_ == nullptr) return;

    if (dirtyFull_)
    {
        RebuildTexture(renderer);
        dirtyFull_ = false;
        hasDirty_ = false;
    }
    else if (hasDirty_)
    {
        SDL_Rect rect{dirtyX_, dirtyY_, dirtyW_, dirtyH_};
        const Uint32* ptr = color_.data() + dirtyY_ * width_ + dirtyX_;
        SDL_UpdateTexture(texture_, &rect, ptr, width_ * sizeof(Uint32));
        hasDirty_ = false;
    }

    SDL_FRect dst{-cameraX, -cameraY,
                  static_cast<float>(width_ * scale_),
                  static_cast<float>(height_ * scale_)};
    SDL_RenderTexture(renderer, texture_, nullptr, &dst);
}

bool PixelTerrain::RectSolid(float x, float y, float w, float h) const
{
    int startX = static_cast<int>(x / scale_);
    int startY = static_cast<int>(y / scale_);
    int endX = static_cast<int>((x + w - 1) / scale_);
    int endY = static_cast<int>((y + h - 1) / scale_);

    for (int py = startY; py <= endY; ++py)
    {
        for (int px = startX; px <= endX; ++px)
        {
            if (IsSolid(px, py)) return true;
        }
    }
    return false;
}

void PixelTerrain::RebuildTexture(SDL_Renderer* renderer)
{
    (void)renderer;
    if (texture_ == nullptr) return;
    SDL_UpdateTexture(texture_, nullptr, color_.data(), width_ * sizeof(Uint32));
}

void PixelTerrain::UpdateTextureRect(SDL_Renderer* renderer, int x, int y, int w, int h)
{
    (void)renderer; (void)x; (void)y; (void)w; (void)h;
    if (texture_ == nullptr) return;
    SDL_Rect rect{x, y, w, h};
    // Need pointer to subset of color_ data; compute offset
    const Uint32* ptr = color_.data() + y * width_ + x;
    SDL_UpdateTexture(texture_, &rect, ptr, width_ * sizeof(Uint32));
}
