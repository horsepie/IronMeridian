#pragma once

#include <cstdint>
#include <vector>

class TileMap;

// Axis-aligned room rectangle in tile coordinates.
struct LevelRoom
{
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

// Procedural branching level generator. A tiny deterministic xorshift32 PRNG
// is seeded per run, so the same seed always yields the same layout while a
// random seed gives a fresh level each run.
class LevelGenerator
{
public:
    // Generate a wide side-scrolling level with a main spine of rooms, side
    // branches, destructible barriers, enemies, pickups and a boss room.
    void Generate(TileMap& map, uint32_t seed, int difficulty = 1);

private:
    uint32_t Next();
    int Rnd(int n);

    uint32_t state_ = 1;
};

// Rooms carved by the last LevelGenerator::Generate() call (empty for
// file-loaded levels). Kept at file scope so the generator's size stays fixed.
const std::vector<LevelRoom>& GetGeneratedRooms();