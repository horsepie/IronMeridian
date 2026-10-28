#include "pixelterrain.h"

#include "tilemap.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>

static unsigned int HashCoords(int x, int y)
{
    unsigned int h = static_cast<unsigned int>(x) * 73856093u
                   ^ static_cast<unsigned int>(y) * 19349663u;
    h ^= h >> 13;
    h *= 0x85ebca6bu;
    h ^= h >> 16;
    return h;
}

bool PixelTerrain::InitFromTileMap(const TileMap& tileMap, SDL_Renderer* renderer, int scale)
{
    dirtyFull_ = true;
    hasDirty_ = false;
    scale_ = scale;
    width_ = tileMap.GetPixelWidth() / scale_;
    height_ = tileMap.GetPixelHeight() / scale_;
    if (width_ <= 0 || height_ <= 0) return false;

    solid_.assign(static_cast<std::size_t>(width_) * height_, 0);
    hardness_.assign(static_cast<std::size_t>(width_) * height_, 0);
    color_.assign(static_cast<std::size_t>(width_) * height_, 0);

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);

    for (int ty = 0; ty < tileMap.GetHeight(); ++ty)
    {
        for (int tx = 0; tx < tileMap.GetWidth(); ++tx)
        {
            if (!tileMap.IsSolid(tx, ty)) continue;

            const int type = tileMap.GetTileType(tx, ty);
            Uint8 r = 70, g = 70, b = 80;
            uint8_t hardness = 255;

            switch (type)
            {
                case 1: // solid indestructible (#)
                    r = 70; g = 70; b = 80;
                    hardness = 255;
                    break;
                case 2: // destructible (D)
                    r = 120; g = 170; b = 100;
                    hardness = 1;
                    break;
                case 3: // reinforced (R)
                    r = 110; g = 130; b = 90;
                    hardness = 4;
                    break;
                case 4: // indestructible distinct (X)
                    r = 80; g = 70; b = 95;
                    hardness = 255;
                    break;
                default:
                    continue;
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
                    const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
                    solid_[idx] = 1;
                    hardness_[idx] = hardness;
                    color_[idx] = col;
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

void PixelTerrain::Carve(int cx, int cy, int radiusX, int radiusY, int power, CarveShape shape)
{
    int tcx = cx / scale_;
    int tcy = cy / scale_;
    int trX = std::max(1, radiusX / scale_);
    int trY = std::max(1, radiusY / scale_);

    int minX = std::max(0, tcx - trX);
    int maxX = std::min(width_ - 1, tcx + trX);
    int minY = std::max(0, tcy - trY);
    int maxY = std::min(height_ - 1, tcy + trY);

    for (int py = minY; py <= maxY; ++py)
    {
        for (int px = minX; px <= maxX; ++px)
        {
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            if (!solid_[idx]) continue;
            if (power < hardness_[idx]) continue;

            const float dx = static_cast<float>(px - tcx);
            const float dy = static_cast<float>(py - tcy);
            const float rx = static_cast<float>(trX);
            const float ry = static_cast<float>(trY);

            bool hit = false;
            if (shape == CarveShape::Circle)
            {
                const float r = (rx < ry) ? rx : ry;
                hit = (dx * dx + dy * dy <= r * r);
            }
            else if (shape == CarveShape::Ellipse)
            {
                const float nx = dx / rx;
                const float ny = dy / ry;
                hit = (nx * nx + ny * ny <= 1.0f);
            }
            else
            {
                const float nx = dx / rx;
                const float ny = dy / ry;
                const float base = nx * nx + ny * ny;
                if (base > 1.0f) continue;
                const unsigned int h = HashCoords(px, py);
                const float jitter = 0.75f + 0.5f * (static_cast<float>(h % 100) / 100.0f);
                hit = (base <= jitter * jitter);
            }

            if (hit)
            {
                solid_[idx] = 0;
                color_[idx] = 0;
            }
        }
    }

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
    const Uint32* ptr = color_.data() + y * width_ + x;
    SDL_UpdateTexture(texture_, &rect, ptr, width_ * sizeof(Uint32));
}
