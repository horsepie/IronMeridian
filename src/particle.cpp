#include "particle.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>

void ParticleSystem::Spawn(float x, float y, float vx, float vy, float life, Uint8 r, Uint8 g, Uint8 b, float size)
{
    for (auto& p : particles_)
    {
        if (!p.active)
        {
            p.x = x; p.y = y; p.vx = vx; p.vy = vy;
            p.life = life; p.maxLife = life;
            p.r = r; p.g = g; p.b = b; p.size = size;
            p.active = true;
            return;
        }
    }
    if (particles_.size() < Capacity)
    {
        Particle p;
        p.x = x; p.y = y; p.vx = vx; p.vy = vy;
        p.life = life; p.maxLife = life;
        p.r = r; p.g = g; p.b = b; p.size = size;
        p.active = true;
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
        Spawn(x, y, std::cos(angle) * speed, std::sin(angle) * speed, life,
              255, 120 + rand() % 80, 40, 3.0f);
    }
}

void ParticleSystem::Update(float deltaTime, TileMap& tiles)
{
    for (auto& p : particles_)
    {
        if (!p.active)
        {
            continue;
        }
        p.x += p.vx * deltaTime;
        p.y += p.vy * deltaTime;
        p.vy += 200.0f * deltaTime;

        // Tile collision for debris
        int ts = tiles.GetTileSize();
        int tx = static_cast<int>((p.x + p.size / 2) / ts);
        int ty = static_cast<int>((p.y + p.size / 2) / ts);
        if (tiles.IsSolid(tx, ty))
        {
            p.x -= p.vx * deltaTime;
            p.y -= p.vy * deltaTime;
            p.vx *= -0.4f;
            p.vy *= -0.4f;
            if (std::fabs(p.vx) + std::fabs(p.vy) < 20.0f)
            {
                p.active = false;
            }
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
