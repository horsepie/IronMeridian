#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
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

    bool InitFromTileMap(const class TileMap& tileMap, SDL_Renderer* renderer, int scale = 2);

    int GetWidth() const { return width_; }   // terrain pixels
    int GetHeight() const { return height_; }
    int GetScale() const { return scale_; }
    int GetPixelWidth() const { return width_ * scale_; }  // screen pixels
    int GetPixelHeight() const { return height_ * scale_; }

    bool IsSolid(int px, int py) const;
    void Carve(int cx, int cy, int radiusX, int radiusY, int power, CarveShape shape);

    void Render(SDL_Renderer* renderer, float cameraX, float cameraY);

    // For entity collision: check if any solid in rect (screen coords)
    bool RectSolid(float x, float y, float w, float h) const;

private:
    int width_ = 0;
    int height_ = 0;
    int scale_ = 2;
    std::vector<uint8_t> solid_;
    std::vector<uint8_t> hardness_;
    std::vector<Uint32> color_;
    SDL_Texture* texture_ = nullptr;

    bool dirtyFull_ = true;
    bool hasDirty_ = false;
    int dirtyX_ = 0, dirtyY_ = 0, dirtyW_ = 0, dirtyH_ = 0;

    void RebuildTexture(SDL_Renderer* renderer);
    void UpdateTextureRect(SDL_Renderer* renderer, int x, int y, int w, int h);
};
