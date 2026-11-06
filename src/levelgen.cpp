#include "levelgen.h"

#include "tilemap.h"

#include <algorithm>
#include <vector>

namespace {

using Room = LevelRoom;

// Rooms from the most recent Generate() (file-scope so the generator's size,
// and therefore Game's layout, stays fixed).
std::vector<LevelRoom> g_rooms;

void SetTile(TileMap& map, int tx, int ty, int type, int hardness)
{
    if (tx < 0 || ty < 0 || tx >= map.GetWidth() || ty >= map.GetHeight()) return;
    Tile& t = map.GetTileRef(tx, ty);
    t.type = type;
    t.hardness = static_cast<uint8_t>(hardness);
    t.entityType = EntityType::None;
    switch (type)
    {
        case 1: t.hp = t.maxHp = 5; break;   // indestructible #
        case 2: t.hp = t.maxHp = 3; break;   // destructible D
        case 3: t.hp = t.maxHp = 5; break;   // reinforced R
        case 4: t.hp = t.maxHp = 5; break;   // indestructible X
        default: t.hp = t.maxHp = 0; break;
    }
}

void CarveRect(TileMap& map, const Room& r)
{
    for (int y = r.y; y < r.y + r.h; ++y)
    {
        for (int x = r.x; x < r.x + r.w; ++x)
        {
            SetTile(map, x, y, 0, 0);
        }
    }
}

// Carve a 2-tile-wide/tall L-shaped corridor between two room centres.
void CarveCorridor(TileMap& map, const Room& a, const Room& b)
{
    const int ax = a.x + a.w / 2;
    const int ay = a.y + a.h / 2;
    const int bx = b.x + b.w / 2;
    const int by = b.y + b.h / 2;

    const int x0 = std::min(ax, bx);
    const int x1 = std::max(ax, bx);
    for (int x = x0; x <= x1; ++x)
    {
        SetTile(map, x, ay, 0, 0);
        SetTile(map, x, ay + 1, 0, 0);
    }
    const int y0 = std::min(ay, by);
    const int y1 = std::max(ay, by);
    for (int y = y0; y <= y1; ++y)
    {
        SetTile(map, bx, y, 0, 0);
        SetTile(map, bx + 1, y, 0, 0);
    }
}

// Place a destructible barrier across a corridor midpoint.
void PlaceBarrier(TileMap& map, const Room& a, const Room& b, bool reinforced)
{
    const int ax = a.x + a.w / 2;
    const int bx = b.x + b.w / 2;
    const int ay = a.y + a.h / 2;
    const int mx = (ax + bx) / 2;
    const int type = reinforced ? 3 : 2;
    const int hardness = reinforced ? 2 : 1;
    // Vertical barrier across the 2-tall horizontal corridor.
    SetTile(map, mx, ay, type, hardness);
    SetTile(map, mx, ay + 1, type, hardness);
}

} // namespace

uint32_t LevelGenerator::Next()
{
    // xorshift32: simple and fully deterministic for a given seed.
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
}

int LevelGenerator::Rnd(int n)
{
    if (n <= 0) return 0;
    return static_cast<int>(Next() % static_cast<uint32_t>(n));
}

void LevelGenerator::Generate(TileMap& map, uint32_t seed, int difficulty)
{
    state_ = (seed == 0) ? 1u : seed;
    if (difficulty < 1) difficulty = 1;

    const int W = 220;
    const int H = 48;
    const int TS = 32;
    map.SetDimensions(W, H, TS);

    // Solid indestructible rock; we carve rooms and corridors out of it.
    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            SetTile(map, x, y, 4, 255);
        }
    }

    std::vector<Room> rooms;

    // Main spine: rooms left to right at varying heights.
    int cx = 4;
    int prevCy = H / 2;
    Room prev{};
    bool first = true;
    while (cx < W - 26)
    {
        const int rw = 8 + Rnd(10);          // 8..17
        const int rh = 6 + Rnd(8);           // 6..13
        int cy = prevCy + (Rnd(9) - 4);      // -4..4
        cy = std::max(4, std::min(cy, H - 4 - rh));

        Room r{cx, cy, rw, rh};
        CarveRect(map, r);
        if (!first)
        {
            CarveCorridor(map, prev, r);
            if (Rnd(100) < 55)
            {
                PlaceBarrier(map, prev, r, (cx > W / 2) && (Rnd(2) == 0));
            }
        }
        rooms.push_back(r);
        prev = r;
        prevCy = cy;
        first = false;
        cx += rw + 4 + Rnd(6);
    }

    // The last spine room is the boss arena: at the end of the main path and
    // large enough for the 64x64 boss. Enlarge it before side branches so they
    // still avoid overlapping it.
    const std::size_t spineCount = rooms.size();
    {
        Room& last = rooms.back();
        int nw = std::max(last.w, 12);
        int nh = std::max(last.h, 9);
        if (last.x + nw > W - 2) nw = W - 2 - last.x;
        if (last.y + nh > H - 2) nh = H - 2 - last.y;
        Room arena{last.x, last.y, nw, nh};
        CarveRect(map, arena);
        last = arena;
    }

    // Side branches: rooms above/below the spine, some dead-end loot rooms.
    for (std::size_t i = 1; i < spineCount; ++i)
    {
        if (Rnd(100) >= 55) continue;
        const bool up = (Rnd(2) == 0);
        const int sw = 6 + Rnd(8);
        const int sh = 5 + Rnd(6);
        const int sx = rooms[i].x + Rnd(std::max(1, rooms[i].w - sw));
        int sy = up ? rooms[i].y - sh - 4 : rooms[i].y + rooms[i].h + 4;
        sy = std::max(4, std::min(sy, H - 4 - sh));
        Room side{sx, sy, sw, sh};
        // Avoid overlapping the spine room.
        bool overlaps = !(side.x + side.w < rooms[i].x || side.x > rooms[i].x + rooms[i].w ||
                          side.y + side.h < rooms[i].y || side.y > rooms[i].y + rooms[i].h);
        if (overlaps) continue;
        CarveRect(map, side);
        CarveCorridor(map, rooms[i], side);
        rooms.push_back(side);
    }

    // Player spawn: first room, standing on its floor.
    {
        const Room& r = rooms.front();
        const int px = r.x + 2;
        const int py = r.y + r.h - 1;
        map.GetEntitiesRef().push_back({EntityType::Player, px, py});
    }

    // Populate rooms with enemies and pickups (skip the first room).
    for (std::size_t i = 1; i < rooms.size(); ++i)
    {
        const Room& r = rooms[i];
        // Boss waits in the last spine room (the main-path end), not a side room.
        const bool bossRoom = (i == spineCount - 1);
        if (bossRoom)
        {
            map.GetEntitiesRef().push_back(
                {EntityType::Boss, r.x + r.w / 2, r.y + r.h - 1});
        }

        // The boss room is a clean duel: no other enemies (pickups still spawn).
        if (!bossRoom)
        {
            const int count = 1 + Rnd(3) + difficulty;
            for (int e = 0; e < count; ++e)
            {
                const int ex = r.x + 1 + Rnd(std::max(1, r.w - 2));
                const int ey = r.y + 1 + Rnd(std::max(1, r.h - 2));
                EntityType type;
                const int roll = Rnd(10);
                if (i > rooms.size() / 2 && roll < 2) type = EntityType::Tank;
                else if (roll < 4) type = EntityType::Turret;
                else if (roll < 6) type = EntityType::Drone;
                else type = EntityType::Soldier;
                map.GetEntitiesRef().push_back({type, ex, ey});
            }
        }

        if (Rnd(100) < 60)
        {
            const int px = r.x + 1 + Rnd(std::max(1, r.w - 2));
            const int py = r.y + 1 + Rnd(std::max(1, r.h - 2));
            const int pr = Rnd(3);
            const EntityType pt = (pr == 0) ? EntityType::Health
                                : (pr == 1) ? EntityType::Ammo
                                            : EntityType::Power;
            map.GetEntitiesRef().push_back({pt, px, py});
        }
    }

    g_rooms = rooms;
}

const std::vector<LevelRoom>& GetGeneratedRooms()
{
    return g_rooms;
}