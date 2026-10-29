#include "tilemap.h"

#include <fstream>
#include <iostream>

bool TileMap::LoadFromFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        return false;
    }

    std::string line;
    bool readingTiles = false;
    std::vector<std::string> tileRows;

    while (std::getline(file, line))
    {
        if (line.empty())
        {
            continue;
        }
        if (line.find("width=") == 0)
        {
            try { width_ = std::stoi(line.substr(6)); } catch (...) { width_ = 0; }
        }
        else if (line.find("height=") == 0)
        {
            try { height_ = std::stoi(line.substr(7)); } catch (...) { height_ = 0; }
        }
        else if (line.find("tilesize=") == 0)
        {
            try { tileSize_ = std::stoi(line.substr(9)); } catch (...) { tileSize_ = 0; }
        }
        else if (line == "tiles:")
        {
            readingTiles = true;
        }
        else if (line == "spawns:")
        {
            readingTiles = false;
        }
        else if (readingTiles)
        {
            tileRows.push_back(line);
        }
    }

    if (width_ <= 0 || height_ <= 0 || tileSize_ <= 0)
    {
        return false;
    }

    tiles_.assign(static_cast<std::size_t>(width_) * height_, Tile{});

    if (width_ <= 0 || height_ <= 0 || tileSize_ <= 0)
    {
        return false;
    }
    if (static_cast<int>(tileRows.size()) < height_)
    {
        return false;
    }
    for (int y = 0; y < height_; ++y)
    {
        if (static_cast<int>(tileRows[y].size()) < width_)
        {
            return false;
        }
    }

    for (int y = 0; y < height_; ++y)
    {
        const std::string& row = tileRows[y];
        for (int x = 0; x < width_; ++x)
        {
            Tile& t = tiles_[static_cast<std::size_t>(y) * width_ + x];
            char c = row[x];
            t.entityX = x * tileSize_;
            t.entityY = y * tileSize_;

            if (c == '#')
            {
                t.type = 1;
                t.hp = 5;
                t.maxHp = 5;
                t.hardness = 255;
            }
            else if (c == 'D')
            {
                t.type = 2;
                t.hp = 3;
                t.maxHp = 3;
                t.hardness = 1;
            }
            else if (c == 'R')
            {
                t.type = 3;
                t.hp = 5;
                t.maxHp = 5;
                t.hardness = 4;
            }
            else if (c == 'X')
            {
                t.type = 4;
                t.hp = 5;
                t.maxHp = 5;
                t.hardness = 255;
            }
            else
            {
                t.type = 0;
            }

            // Inline entity characters replace the tile cell (entity stands on empty floor).
            switch (c)
            {
                case 'P': t.entityType = EntityType::Player; t.type = 0; break;
                case 'S': t.entityType = EntityType::Soldier; t.type = 0; break;
                case 'T': t.entityType = EntityType::Turret; t.type = 0; break;
                case 'N': t.entityType = EntityType::Drone; t.type = 0; break;
                case 'K': t.entityType = EntityType::Tank; t.type = 0; break;
                case 'B': t.entityType = EntityType::Boss; t.type = 0; break;
                case 'H': t.entityType = EntityType::Health; t.type = 0; break;
                case 'A': t.entityType = EntityType::Ammo; t.type = 0; break;
                case 'W': t.entityType = EntityType::Power; t.type = 0; break;
                default: break;
            }

            if (t.entityType != EntityType::None)
            {
                entities_.push_back({t.entityType, x, y});
            }
        }
    }

    return true;
}

bool TileMap::IsSolid(int tx, int ty) const
{
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
    {
        return true; // world bounds are solid
    }
    const Tile& t = tiles_[static_cast<std::size_t>(ty) * width_ + tx];
    return t.type != 0;
}

bool TileMap::IsDestructible(int tx, int ty) const
{
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
    {
        return false;
    }
    const Tile& t = tiles_[static_cast<std::size_t>(ty) * width_ + tx];
    return t.type == 2 || t.type == 3;
}

void TileMap::DamageTile(int tx, int ty, int damage)
{
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
    {
        return;
    }
    Tile& t = tiles_[static_cast<std::size_t>(ty) * width_ + tx];
    if (t.type != 2 && t.type != 3)
    {
        return;
    }
    if (t.maxHp == 0)
    {
        t.hp = t.maxHp = (t.type == 2 ? 3 : 5);
    }
    t.hp -= damage;
    if (t.hp <= 0)
    {
        t.type = 0;
        t.hp = 0;
    }
}

int TileMap::GetTileType(int tx, int ty) const
{
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
    {
        return 1;
    }
    return tiles_[static_cast<std::size_t>(ty) * width_ + tx].type;
}

EntityType TileMap::GetTileEntityType(int tx, int ty) const
{
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_)
    {
        return EntityType::None;
    }
    return tiles_[static_cast<std::size_t>(ty) * width_ + tx].entityType;
}

bool TileMap::CollideAABB(const SDL_FRect& bounds, Vec2& /*outNormal*/) const
{
    int startX = static_cast<int>(bounds.x / tileSize_);
    int startY = static_cast<int>(bounds.y / tileSize_);
    int endX = static_cast<int>((bounds.x + bounds.w - 1) / tileSize_);
    int endY = static_cast<int>((bounds.y + bounds.h - 1) / tileSize_);

    for (int ty = startY; ty <= endY; ++ty)
    {
        for (int tx = startX; tx <= endX; ++tx)
        {
            if (IsSolid(tx, ty))
            {
                return true;
            }
        }
    }
    return false;
}

void TileMap::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    int startX = static_cast<int>(cameraX / tileSize_) - 1;
    int startY = static_cast<int>(cameraY / tileSize_) - 1;
    int endX = startX + (1280 / tileSize_) + 3;
    int endY = startY + (720 / tileSize_) + 3;

    if (startX < 0) startX = 0;
    if (startY < 0) startY = 0;
    if (endX >= width_) endX = width_ - 1;
    if (endY >= height_) endY = height_ - 1;

    for (int ty = startY; ty <= endY; ++ty)
    {
        for (int tx = startX; tx <= endX; ++tx)
        {
            const Tile& t = tiles_[static_cast<std::size_t>(ty) * width_ + tx];
            if (t.type == 0)
            {
                continue;
            }

            SDL_FRect rect{
                static_cast<float>(tx * tileSize_) - cameraX,
                static_cast<float>(ty * tileSize_) - cameraY,
                static_cast<float>(tileSize_),
                static_cast<float>(tileSize_)};

            if (t.type == 1)
            {
                int shade = 60 + (t.hp * 8);
                SDL_SetRenderDrawColor(renderer, shade, shade, shade + 10, 255);
            }
            else
            {
                // Destructible: color by health.
                int g = 120 + (t.hp * 40);
                SDL_SetRenderDrawColor(renderer, 120, g, 90, 255);
            }
            SDL_RenderFillRect(renderer, &rect);

            SDL_SetRenderDrawColor(renderer, 40, 40, 50, 255);
            SDL_RenderRect(renderer, &rect);
        }
    }
}
