#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>
#include <vector>

#include "entity.h"

enum class EntityType
{
    None,
    Player,
    Soldier,
    Turret,
    Drone,
    Tank,
    Boss,
    Health,
    Ammo,
    Power
};

struct Tile
{
    int type = 0; // 0 empty, 1 solid indestructible, 2 destructible, 3 reinforced, 4 indestructible distinct
    int hp = 0;
    int maxHp = 0;
    uint8_t hardness = 0; // 0 empty, 1 fragile, 4 reinforced, 255 indestructible
    EntityType entityType = EntityType::None; // entity spawned in this tile cell
    int entityX = 0; // screen coordinate (tileX * tileSize_)
    int entityY = 0; // screen coordinate (tileY * tileSize_)
};

class TileMap
{
public:
    bool LoadFromFile(const std::string& path);
    bool LoadFromFileSparse(const std::string& path);
    bool SaveToFile(const std::string& path) const;
    void Clear();
    void SetDimensions(int width, int height, int tileSize);

    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }
    int GetTileSize() const { return tileSize_; }
    int GetPixelWidth() const { return width_ * tileSize_; }
    int GetPixelHeight() const { return height_ * tileSize_; }

    bool IsSolid(int tx, int ty) const;
    bool IsDestructible(int tx, int ty) const;
    void DamageTile(int tx, int ty, int damage);
    int GetTileType(int tx, int ty) const;
    EntityType GetTileEntityType(int tx, int ty) const;

    // Entity list extracted from inline entity chars in the tile grid.
    // Each entry is (entityType, tileX, tileY).
    struct EntitySpawn
    {
        EntityType type = EntityType::None;
        int tx = 0;
        int ty = 0;
    };
    const std::vector<EntitySpawn>& GetEntities() const { return entities_; }
    std::vector<EntitySpawn>& GetEntitiesRef() { return entities_; }

    Tile& GetTileRef(int tx, int ty)
    {
        return tiles_[static_cast<std::size_t>(ty) * width_ + tx];
    }

    const Tile& GetTileRef(int tx, int ty) const
    {
        return tiles_[static_cast<std::size_t>(ty) * width_ + tx];
    }

    // Collision helpers
    bool CollideAABB(const SDL_FRect& bounds, Vec2& outNormal) const;

    void Render(SDL_Renderer* renderer, float cameraX, float cameraY, int screenW, int screenH) const;

private:
    int width_ = 0;
    int height_ = 0;
    int tileSize_ = 32;
    std::vector<Tile> tiles_;
    std::vector<EntitySpawn> entities_;

    int Index(int tx, int ty) const
    {
        if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
        {
            return -1;
        }
        return ty * width_ + tx;
    }
};
