#include "particle.h"

#include "pixelterrain.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>

void ParticleSystem::Spawn(float x, float y, float vx, float vy, float life, Uint8 r, Uint8 g, Uint8 b, float size,
                           bool dealsDamage, bool persistent)
{
    // Persistent particles get a long life so they always survive the fall
    // and land as a terrain pixel. 30s of falling at gravity 200 px/s² covers
    // ~90,000 px, far more than any level. Normal falls land within 2-3s.
    const float effectiveLife = persistent ? 30.0f : life;

    auto init = [&](Particle& p) {
        p.x = x; p.y = y; p.vx = vx; p.vy = vy;
        p.life = effectiveLife; p.maxLife = effectiveLife;
        p.r = r; p.g = g; p.b = b; p.size = size;
        p.dealsDamage = dealsDamage;
        p.persistent = persistent;
        p.resting = false;
        p.active = true;
    };

    for (auto& p : particles_)
    {
        if (!p.active)
        {
            init(p);
            return;
        }
    }
    if (particles_.size() < Capacity)
    {
        Particle p;
        init(p);
        particles_.push_back(p);
    }
}

void ParticleSystem::SpawnExplosion(float x, float y, int count)
{
    for (int i = 0; i < count; ++i)
    {
        float angle = (static_cast<float>(rand()) / RAND_MAX) * 6.2831853f;
        float speed = 40.0f + static_cast<float>(rand() % 120);
        float life = 0.3f + static_cast<float>(rand() % 40) / 100.0f;
        // Explosion sparks are visual only. Damaging debris comes from
        // FlushEvents's terrain-sampling loops, which pass dealsDamage = true.
        Spawn(x, y, std::cos(angle) * speed, std::sin(angle) * speed, life,
              255, 120 + rand() % 80, 40, 3.0f, false);
    }
}

void ParticleSystem::Update(float deltaTime, TileMap& tiles, PixelTerrain& terrain)
{
    (void)tiles;
    const int scale = terrain.GetScale();
    const int terrainH = terrain.GetHeight();
    const float maxStepPx = static_cast<float>(scale);

    for (auto& p : particles_)
    {
        if (!p.active)
        {
            continue;
        }

        const float dx = p.vx * deltaTime;
        const float dy = p.vy * deltaTime;

        const int steps = std::max(1, static_cast<int>(std::ceil(
            std::max(std::abs(dx), std::abs(dy)) / maxStepPx)));
        const float stepDx = dx / steps;
        const float stepDy = dy / steps;

        bool rested = false;
        for (int s = 0; s < steps; ++s)
        {
            p.x += stepDx;
            p.y += stepDy;

            const int tx = static_cast<int>((p.x + p.size / 2.0f) / scale);
            const int ty = static_cast<int>((p.y + p.size / 2.0f) / scale);

            // Rest when solid terrain is at the particle's center row OR in
            // the row immediately below. The two checks catch a particle
            // approaching ground cleanly (ty+1 solid) and one that has just
            // tunnelled its center into the surface (ty solid). Without the
            // second check, a fast particle that lands with its center a
            // single pixel into a solid row keeps falling past it.
            if (terrain.IsSolid(tx, ty) || terrain.IsSolid(tx, ty + 1))
            {
                p.resting = true;
                restingParticles_.push_back(p);
                p.active = false;
                rested = true;
                break;
            }
        }
        if (rested) continue;

        p.vy += 200.0f * deltaTime;

        // Safety net: particle has gone below the level bottom. Force a rest
        // so the deposit loop relocates it to the bottom row instead of it
        // being silently dropped.
        const int tyNow = static_cast<int>((p.y + p.size / 2.0f) / scale);
        if (tyNow >= terrainH)
        {
            p.resting = true;
            restingParticles_.push_back(p);
            p.active = false;
            continue;
        }

        p.life -= deltaTime;
        if (p.life <= 0.0f)
        {
            p.active = false;
        }
    }

}

void ParticleSystem::Clear()
{
    for (auto& p : particles_)
    {
        p.active = false;
    }
    // Resting particles are moved out of particles_ during Update() and would
    // otherwise survive a Clear(), leaking debris into the next level. The
    // previous reset (a full ParticleSystem reassignment in Game::ResetLevel)
    // cleared both implicitly; Clear() now matches that behaviour.
    restingParticles_.clear();
}

void ParticleSystem::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    for (const auto& p : particles_)
    {
        if (!p.active)
        {
            continue;
        }
        float alpha = p.life / p.maxLife;
        SDL_SetRenderDrawColor(renderer,
                              p.r, p.g, p.b,
                              static_cast<Uint8>(255 * alpha));
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_FRect rect{p.x - cameraX, p.y - cameraY, p.size, p.size};
        SDL_RenderFillRect(renderer, &rect);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
