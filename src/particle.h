#pragma once

#include <SDL3/SDL.h>
#include <cstddef>
#include <vector>

#include "tilemap.h"

struct Particle
{
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    float maxLife = 0.0f;
    Uint8 r = 255;
    Uint8 g = 255;
    Uint8 b = 255;
    float size = 3.0f;
    bool active = false;
};

class ParticleSystem
{
public:
    static constexpr std::size_t Capacity = 2048;
    void Spawn(float x, float y, float vx, float vy, float life, Uint8 r, Uint8 g, Uint8 b, float size);
    void SpawnExplosion(float x, float y, int count);
    void Update(float deltaTime, TileMap& tiles);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const;
    void Clear();

    const std::vector<Particle>& GetParticles() const { return particles_; }
    std::vector<Particle>& GetParticles() { return particles_; }

private:
    std::vector<Particle> particles_;
};
