#pragma once

#include <SDL3/SDL.h>
#include <cstddef>
#include <vector>

#include "tilemap.h"

class PixelTerrain;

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
    bool resting = false;
    // Distinguishes damaging debris from purely visual effects (muzzle flash,
    // explosion sparks). Only particles with dealsDamage == true are checked
    // against player/enemy hitboxes in Game::Update. Without this, the primary
    // fire muzzle flash — which spawns at the player's centre — was treated as
    // debris and damaged the player once per shot.
    bool dealsDamage = false;
    // Persistent particles (enemy dust) get a very long life so they never
    // expire mid-air; they only deactivate once they land and become resting.
    bool persistent = false;
    // Visual-only particles never rest or deposit as debris (jet flames, etc.).
    bool visual = false;
};

// A short-lived procedural explosion visual (SNES/Mega Drive style): an
// expanding banded fireball plus an expanding shockwave ring. Deliberately
// chunky and palette-limited so it reads as a 16-bit effect at 320x240.
struct Explosion
{
    float x = 0.0f;
    float y = 0.0f;
    float age = 0.0f;
    float duration = 0.4f;
    float maxRadius = 24.0f;
    bool big = false;
};

class ParticleSystem
{
public:
    static constexpr std::size_t Capacity = 2048;
    void Spawn(float x, float y, float vx, float vy, float life, Uint8 r, Uint8 g, Uint8 b, float size,
               bool dealsDamage = false, bool persistent = false, bool visual = false);
    void SpawnExplosion(float x, float y, int count);
    void SpawnExplosionVisual(float x, float y, float maxRadius, bool big);
    void Update(float deltaTime, TileMap& tiles, PixelTerrain& terrain);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const;
    void Clear();

    const std::vector<Particle>& GetParticles() const { return particles_; }
    std::vector<Particle>& GetParticles() { return particles_; }
    const std::vector<Particle>& GetRestingParticles() const { return restingParticles_; }
    void ClearRestingParticles() { restingParticles_.clear(); }
    const std::vector<Explosion>& GetExplosions() const { return explosions_; }

private:
    std::vector<Particle> particles_;
    std::vector<Particle> restingParticles_;
    std::vector<Explosion> explosions_;
};