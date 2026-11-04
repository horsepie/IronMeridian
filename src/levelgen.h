#pragma once

#include <cstdint>

class TileMap;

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