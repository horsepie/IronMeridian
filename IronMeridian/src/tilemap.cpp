#include "tilemap.h"

#include <fstream>
#include <iostream>
#include <sstream>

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
    entities_.clear();

    if (width_ <= 0 || height_ <= 0 || tileSize_ <= 0)
    {
        return false;
    }
    if (static_cast<int>(tileRows.size()) < height_)
    {
        return false;
    }

    // Pad rows shorter than width_ with empty space so levels don't
    // require every row to be exactly width_ characters.
    for (int y = 0; y < height_; ++y)
    {
        if (static_cast<int>(tileRows[y].size()) < width_)
        {
            tileRows[y].append(width_ - tileRows[y].size(), '.');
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
                t.hardness = 2;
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

void TileMap::Clear()
{
    std::fill(tiles_.begin(), tiles_.end(), Tile{});
    entities_.clear();
    width_ = height_ = tileSize_ = 0;
}

void TileMap::SetDimensions(int width, int height, int tileSize)
{
    entities_.clear();
    width_ = width;
    height_ = height;
    tileSize_ = tileSize;
    tiles_.assign(static_cast<std::size_t>(width_) * height_, Tile{});
}

bool TileMap::LoadFromFileSparse(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        return false;
    }

    Clear();

    struct PendingTile { int type, tx, ty; };
    struct PendingEntity { EntityType type; int tx, ty; };

    int w = 0, h = 0, ts = 0;
    std::vector<PendingTile> pendingTiles;
    std::vector<PendingEntity> pendingEntities;

    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        if (line.find("width ") == 0)
        {
            try { w = std::stoi(line.substr(6)); } catch (...) { w = 0; }
        }
        else if (line.find("height ") == 0)
        {
            try { h = std::stoi(line.substr(7)); } catch (...) { h = 0; }
        }
        else if (line.find("tilesize ") == 0)
        {
            try { ts = std::stoi(line.substr(9)); } catch (...) { ts = 0; }
        }
        else if (line.find("tile ") == 0)
        {
            std::istringstream iss(line.substr(5));
            int type = 0, tx = 0, ty = 0;
            if (!(iss >> type >> tx >> ty)) continue;
            pendingTiles.push_back({type, tx, ty});
        }
        else if (line.find("entity ") == 0)
        {
            std::istringstream iss(line.substr(7));
            std::string typeName;
            int tx = 0, ty = 0;
            if (!(iss >> typeName >> tx >> ty)) continue;

            EntityType et = EntityType::None;
            if (typeName == "player") et = EntityType::Player;
            else if (typeName == "soldier") et = EntityType::Soldier;
            else if (typeName == "turret") et = EntityType::Turret;
            else if (typeName == "drone") et = EntityType::Drone;
            else if (typeName == "tank") et = EntityType::Tank;
            else if (typeName == "boss") et = EntityType::Boss;
            else if (typeName == "health") et = EntityType::Health;
            else if (typeName == "ammo") et = EntityType::Ammo;
            else if (typeName == "power") et = EntityType::Power;
            else continue;

            pendingEntities.push_back({et, tx, ty});
        }
    }

    if (w <= 0 || h <= 0 || ts <= 0)
    {
        return false;
    }

    width_ = w;
    height_ = h;
    tileSize_ = ts;
    tiles_.assign(static_cast<std::size_t>(width_) * height_, Tile{});

    for (const auto& pt : pendingTiles)
    {
        if (pt.tx < 0 || pt.ty < 0 || pt.tx >= width_ || pt.ty >= height_) continue;
        Tile& t = tiles_[static_cast<std::size_t>(pt.ty) * width_ + pt.tx];
        t.entityX = pt.tx * tileSize_;
        t.entityY = pt.ty * tileSize_;

        switch (pt.type)
        {
            case 1: t.type = 1; t.hp = 5; t.maxHp = 5; t.hardness = 255; break;
            case 2: t.type = 2; t.hp = 3; t.maxHp = 3; t.hardness = 1; break;
            case 3: t.type = 3; t.hp = 5; t.maxHp = 5; t.hardness = 2; break;
            case 4: t.type = 4; t.hp = 5; t.maxHp = 5; t.hardness = 255; break;
            default: t.type = 0; break;
        }
    }

    for (const auto& pe : pendingEntities)
    {
        if (pe.tx < 0 || pe.ty < 0 || pe.tx >= width_ || pe.ty >= height_) continue;
        Tile& t = tiles_[static_cast<std::size_t>(pe.ty) * width_ + pe.tx];
        t.entityX = pe.tx * tileSize_;
        t.entityY = pe.ty * tileSize_;
        t.entityType = pe.type;
        t.type = 0;

        entities_.push_back({pe.type, pe.tx, pe.ty});
    }

    return true;
}

bool TileMap::SaveToFile(const std::string& path) const
{
    std::ofstream file(path);
    if (!file.is_open())
    {
        return false;
    }

    file << "# Iron Meridian Level v1\n";
    file << "# Generated by in-game map editor\n";
    file << "width " << width_ << "\n";
    file << "height " << height_ << "\n";
    file << "tilesize " << tileSize_ << "\n";
    file << "\n";

    for (int ty = 0; ty < height_; ++ty)
    {
        for (int tx = 0; tx < width_; ++tx)
        {
            const Tile& t = tiles_[static_cast<std::size_t>(ty) * width_ + tx];
            if (t.type == 0 && t.entityType == EntityType::None)
            {
                continue;
            }
            if (t.type != 0)
            {
                file << "tile " << t.type << " " << tx << " " << ty << "\n";
            }
            if (t.entityType != EntityType::None)
            {
                const char* name = "unknown";
                switch (t.entityType)
                {
                    case EntityType::Player: name = "player"; break;
                    case EntityType::Soldier: name = "soldier"; break;
                    case EntityType::Turret: name = "turret"; break;
                    case EntityType::Drone: name = "drone"; break;
                    case EntityType::Tank: name = "tank"; break;
                    case EntityType::Boss: name = "boss"; break;
                    case EntityType::Health: name = "health"; break;
                    case EntityType::Ammo: name = "ammo"; break;
                    case EntityType::Power: name = "power"; break;
                    default: break;
                }
                file << "entity " << name << " " << tx << " " << ty << "\n";
            }
        }
    }

    return file.good();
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

void TileMap::Render(SDL_Renderer* renderer, float cameraX, float cameraY, int screenW, int screenH) const
{
    int startX = static_cast<int>(cameraX / tileSize_) - 1;
    int startY = static_cast<int>(cameraY / tileSize_) - 1;
    int endX = startX + (screenW / tileSize_) + 3;
    int endY = startY + (screenH / tileSize_) + 3;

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
