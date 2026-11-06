#include "particle.h"

#include "pixelterrain.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>

#include "pixel.h"

// 16-bit explosion look: render on a 2x2 pixel grid (matching terrain texels)
// with a fixed vibrant palette and 4x4 ordered (Bayer) dithering. No smooth
// alpha fades — bands are dithered between palette entries.
static const int kExplodePx = 2;  // pixel block size (terrain scale is 2)

static const int kBayer4[16] = {
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5,
};

static float BayerThreshold(int x, int y)
{
    return (static_cast<float>(kBayer4[(y & 3) * 4 + (x & 3)]) + 0.5f) / 16.0f;
}

// Hot -> cool palette: white, yellow, orange, red, dark red, smoke.
static const Uint8 kExplodePal[6][3] = {
    {255, 246, 192},
    {255, 210,  63},
    {255, 122,   0},
    {232,  38,  42},
    {138,  20,  20},
    { 74,  74,  82},
};

static void PickExplodeColor(float heat, float threshold, Uint8& r, Uint8& g, Uint8& b)
{
    if (heat < 0.0f) heat = 0.0f;
    if (heat > 1.0f) heat = 1.0f;
    const int n = 6;
    // heat 1 (hottest) -> index 0 (white); heat 0 -> last (smoke).
    const float scaled = (1.0f - heat) * static_cast<float>(n - 1);
    int idx = static_cast<int>(scaled);
    if (idx >= n - 1) { idx = n - 1; }
    const float frac = scaled - static_cast<float>(idx);
    // Ordered dither: round up to the next (cooler) band where the threshold
    // is exceeded, giving a checkerboard transition instead of a smooth blend.
    if (frac > threshold && idx < n - 1) { ++idx; }
    r = kExplodePal[idx][0];
    g = kExplodePal[idx][1];
    b = kExplodePal[idx][2];
}

void ParticleSystem::Spawn(float x, float y, float vx, float vy, float life, Uint8 r, Uint8 g, Uint8 b, float size,
                           bool dealsDamage, bool persistent, bool visual)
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
        p.visual = visual;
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

void ParticleSystem::SpawnExplosionVisual(float x, float y, float maxRadius, bool big)
{
    // Cap concurrent visuals so a chain of explosions can't tank the frame rate.
    if (explosions_.size() >= 64)
    {
        explosions_.erase(explosions_.begin());
    }
    Explosion e;
    e.x = x;
    e.y = y;
    e.age = 0.0f;
    e.duration = big ? 0.50f : 0.34f;
    e.maxRadius = maxRadius;
    e.big = big;
    explosions_.push_back(e);

    // A few chunky smoke puffs that linger after the fireball.
    const int puffs = big ? 6 : 3;
    for (int i = 0; i < puffs; ++i)
    {
        float angle = (static_cast<float>(rand()) / RAND_MAX) * 6.2831853f;
        float speed = 10.0f + static_cast<float>(rand() % 30);
        Spawn(x, y, std::cos(angle) * speed, std::sin(angle) * speed - 20.0f,
              0.5f + static_cast<float>(rand() % 30) / 100.0f,
              90, 90, 95, 4.0f, false);
    }
}

void ParticleSystem::Update(float deltaTime, TileMap& tiles, PixelTerrain& terrain)
{
    (void)tiles;
    const int scale = terrain.GetScale();
    const int terrainH = terrain.GetHeight();
    const float maxStepPx = static_cast<float>(scale);

    // Age explosion visuals and retire finished ones.
    for (auto& e : explosions_)
    {
        e.age += deltaTime;
    }
    explosions_.erase(std::remove_if(explosions_.begin(), explosions_.end(),
                                     [](const Explosion& e) { return e.age >= e.duration; }),
                      explosions_.end());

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
            if (!p.visual && (terrain.IsSolid(tx, ty) || terrain.IsSolid(tx, ty + 1)))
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
        if (!p.visual && tyNow >= terrainH)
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
    explosions_.clear();
}

void ParticleSystem::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    // Explosion visuals first (behind sparks/smoke). Rendered on a 2x2 pixel
    // grid with a fixed vibrant palette and Bayer dithering (opaque, no alpha).
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    for (const auto& e : explosions_)
    {
        const float t = e.age / e.duration;
        const float cx = e.x - cameraX;
        const float cy = e.y - cameraY;
        // Fast expand, then slow (ease-out).
        const float er = 1.0f - (1.0f - t) * (1.0f - t);
        const float r = e.maxRadius * (0.35f + 0.65f * er);
        if (r < 1.0f) continue;

        const int px = kExplodePx;
        const float half = static_cast<float>(px) * 0.5f;
        const int gx0 = static_cast<int>(std::floor((cx - r) / px)) * px;
        const int gy0 = static_cast<int>(std::floor((cy - r) / px)) * px;
        const int gx1 = static_cast<int>(std::ceil((cx + r) / px)) * px;
        const int gy1 = static_cast<int>(std::ceil((cy + r) / px)) * px;

        for (int gy = gy0; gy <= gy1; gy += px)
        {
            for (int gx = gx0; gx <= gx1; gx += px)
            {
                const float dx = static_cast<float>(gx) + half - cx;
                const float dy = static_cast<float>(gy) + half - cy;
                const float d = std::sqrt(dx * dx + dy * dy) / r;
                if (d > 1.0f) continue;

                // Hottest at the core; the whole ball cools over time.
                float heat = (1.0f - d) * (1.0f - t * 0.8f);
                if (t > 0.6f)
                {
                    heat *= 1.0f - (t - 0.6f) / 0.4f;
                }

                // Dither-style dissolve-out: in the last 40% of life, drop
                // cells via the Bayer threshold so the ball crumbles away
                // pixel-by-pixel instead of vanishing all at once.
                if (t > 0.6f && BayerThreshold(gx / px, gy / px) < (t - 0.6f) / 0.4f)
                {
                    continue;
                }

                Uint8 cr, cg, cb;
                PickExplodeColor(heat, BayerThreshold(gx / px, gy / px), cr, cg, cb);
                SDL_SetRenderDrawColor(renderer, cr, cg, cb, 255);
                SDL_FRect cell{static_cast<float>(gx), static_cast<float>(gy),
                               static_cast<float>(px), static_cast<float>(px)};
                SDL_RenderFillRect(renderer, &cell);
            }
        }

        // Dithered checkerboard shockwave ring.
        const float ringR = e.maxRadius * 1.6f * t;
        if (ringR > 1.0f)
        {
            const int rx0 = static_cast<int>(std::floor((cx - ringR - px) / px)) * px;
            const int ry0 = static_cast<int>(std::floor((cy - ringR - px) / px)) * px;
            const int rx1 = static_cast<int>(std::ceil((cx + ringR + px) / px)) * px;
            const int ry1 = static_cast<int>(std::ceil((cy + ringR + px) / px)) * px;
            for (int gy = ry0; gy <= ry1; gy += px)
            {
                for (int gx = rx0; gx <= rx1; gx += px)
                {
                    const float dx = static_cast<float>(gx) + half - cx;
                    const float dy = static_cast<float>(gy) + half - cy;
                    const float d = std::sqrt(dx * dx + dy * dy);
                    if (std::fabs(d - ringR) > static_cast<float>(px)) continue;
                    if (((gx / px) + (gy / px)) & 1) continue;  // checkerboard
                    // Dither the ring out in the last 40% of life.
                    if (t > 0.6f && BayerThreshold(gx / px, gy / px) < (t - 0.6f) / 0.4f)
                    {
                        continue;
                    }
                    SDL_SetRenderDrawColor(renderer, 255, 235, 160, 255);
                    SDL_FRect cell{static_cast<float>(gx), static_cast<float>(gy),
                                   static_cast<float>(px), static_cast<float>(px)};
                    SDL_RenderFillRect(renderer, &cell);
                }
            }
        }
    }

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
        SDL_FRect rect{Snap2(p.x - cameraX), Snap2(p.y - cameraY),
                       EvenSize(p.size), EvenSize(p.size)};
        SDL_RenderFillRect(renderer, &rect);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
