#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>
#include <vector>

#include "entity.h"

struct Tile
{
    int type = 0; // 0 empty, 1 solid indestructible, 2 destructible, 3 reinforced, 4 indestructible distinct
    int hp = 0;
    int maxHp = 0;
    uint8_t hardness = 0; // 0 empty, 1 fragile, 4 reinforced, 255 indestructible
};

class TileMap
{
public:
    bool LoadFromFile(const std::string& path);

    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }
    int GetTileSize() const { return tileSize_; }
    int GetPixelWidth() const { return width_ * tileSize_; }
    int GetPixelHeight() const { return height_ * tileSize_; }

    bool IsSolid(int tx, int ty) const;
    bool IsDestructible(int tx, int ty) const;
    void DamageTile(int tx, int ty, int damage);
    int GetTileType(int tx, int ty) const;

    // Collision helpers
    bool CollideAABB(const SDL_FRect& bounds, Vec2& outNormal) const;

    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const;

private:
    int width_ = 0;
    int height_ = 0;
    int tileSize_ = 32;
    std::vector<Tile> tiles_;

    int Index(int tx, int ty) const
    {
        if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
        {
            return -1;
        }
        return ty * width_ + tx;
    }
};
