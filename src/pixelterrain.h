#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <utility>
#include <vector>

class PixelTerrain
{
public:
    enum class CarveShape
    {
        Circle,
        Ellipse,
        Irregular
    };

    struct DebrisSpawn
    {
        int x = 0;       // screen coordinate
        int y = 0;       // screen coordinate
        Uint32 color = 0;
    };

    ~PixelTerrain();
    void Shutdown();

    bool InitFromTileMap(const class TileMap& tileMap, SDL_Renderer* renderer, int scale = 2, bool doCollapse = true, int theme = 0);

    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }
    int GetScale() const { return scale_; }
    int GetPixelWidth() const { return width_ * scale_; }
    int GetPixelHeight() const { return height_ * scale_; }

    bool IsSolid(int px, int py) const;
    Uint32 GetColor(int px, int py) const;
    void Carve(int cx, int cy, int radiusX, int radiusY, int power, CarveShape shape);

    std::vector<DebrisSpawn> CollapseUnsupported(int supportRadiusX = 2);
    std::vector<DebrisSpawn> CollapseUnsupportedIterative(int maxIterations = 10);
    std::vector<DebrisSpawn> CollapseAllUnsupported(int supportRadiusX = 2);

    void SetPixelSolid(int px, int py, Uint8 r, Uint8 g, Uint8 b, uint8_t hardness = 1);

    void Render(SDL_Renderer* renderer, float cameraX, float cameraY);

    // Collision. RectSolid treats loose debris as solid — used by projectiles
    // so shooting debris still destroys it. RectSolidNonLoose ignores loose
    // debris — used by player/enemy movement so ground rubble doesn't block
    // walking.
    bool RectSolid(float x, float y, float w, float h) const;
    bool RectSolidNonLoose(float x, float y, float w, float h) const;

    // Suck up to `want` loose debris pixels within `radius` screen units of
    // `(cx, cy)`. Removes them from the terrain and appends their screen
    // positions and colors to `outSucked`. Returns the count sucked.
    int SuckLooseInRadius(float cx, float cy, float radius, int want,
                          std::vector<DebrisSpawn>& outSucked);

private:
    int width_ = 0;
    int height_ = 0;
    int scale_ = 2;
    std::vector<uint8_t> solid_;
    std::vector<uint8_t> loose_;     // 1 = settled debris (walkable), 0 = map terrain
    std::vector<uint8_t> hardness_;
    std::vector<Uint32> color_;
    SDL_Texture* texture_ = nullptr;

    bool dirtyFull_ = true;
    bool hasDirty_ = false;
    int dirtyX_ = 0, dirtyY_ = 0, dirtyW_ = 0, dirtyH_ = 0;

    void RebuildTexture(SDL_Renderer* renderer);
    void UpdateTextureRect(SDL_Renderer* renderer, int x, int y, int w, int h);

    bool HasSupport(int px, int py, int supportRadiusX) const;
};
