#include "projectile.h"

#include <SDL3/SDL.h>
#include <cmath>

#include "pixel.h"

Projectile::Projectile(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type)
    : fromPlayer_(fromPlayer), type_(type), damage_(damage)
{
    position_.x = x;
    position_.y = y;
    velocity_.x = vx;
    velocity_.y = vy;

    if (type_ == ProjectileType::Missile)
    {
        size_ = {8.0f, 8.0f};
        lifetime_ = 3.0f;
        power_ = 4;
    }
    else if (type_ == ProjectileType::Laser)
    {
        size_ = {16.0f, 4.0f};
        lifetime_ = 0.15f;
        power_ = 1;
    }
    else
    {
        size_ = {6.0f, 6.0f};
        lifetime_ = 1.5f;
        power_ = 1;
    }
    active_ = true;
}

void Projectile::Reset(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type)
{
    fromPlayer_ = fromPlayer;
    type_ = type;
    damage_ = damage;
    position_.x = x;
    position_.y = y;
    velocity_.x = vx;
    velocity_.y = vy;
    active_ = true;

    if (type_ == ProjectileType::Missile)
    {
        size_ = {8.0f, 8.0f};
        lifetime_ = 3.0f;
        power_ = 4;
    }
    else if (type_ == ProjectileType::Laser)
    {
        size_ = {16.0f, 4.0f};
        lifetime_ = 0.15f;
        power_ = 1;
    }
    else
    {
        size_ = {6.0f, 6.0f};
        lifetime_ = 1.5f;
        power_ = 1;
    }
}

void Projectile::Update(float deltaTime)
{
    if (!active_)
    {
        return;
    }

    position_.x += velocity_.x * deltaTime;
    position_.y += velocity_.y * deltaTime;

    // The cannon shell arcs: gravity bends its path.
    if (type_ == ProjectileType::Missile)
    {
        velocity_.y += 700.0f * deltaTime;
    }

    lifetime_ -= deltaTime;
    if (lifetime_ <= 0.0f)
    {
        active_ = false;
    }
}

void Projectile::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    if (!active_)
    {
        return;
    }

    if (type_ == ProjectileType::Bullet)
    {
        // Retro tracer: a short tapered streak of 2px blocks behind a bright
        // head, using the same hot palette as the explosions. Warm for the
        // player, red for enemies so incoming fire reads instantly.
        static const Uint8 kWarm[4][3] = {
            {255, 246, 192}, {255, 210, 63}, {255, 122, 0}, {232, 38, 42}};
        static const Uint8 kEnemy[4][3] = {
            {255, 200, 200}, {255, 120, 120}, {232, 38, 42}, {138, 20, 20}};
        const Uint8(*pal)[3] = fromPlayer_ ? kWarm : kEnemy;

        const float cx = position_.x + size_.x * 0.5f;
        const float cy = position_.y + size_.y * 0.5f;
        float dx = velocity_.x;
        float dy = velocity_.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 0.001f) { dx /= len; dy /= len; }
        else { dx = 1.0f; dy = 0.0f; }

        const float sx = cx - cameraX;
        const float sy = cy - cameraY;

        // Tail first (far to near), head last so it sits on top.
        for (int i = 3; i >= 0; --i)
        {
            const float bx = sx - dx * (i * 2.0f);
            const float by = sy - dy * (i * 2.0f);
            const int sz = (i == 0) ? 4 : 2;
            const float half = sz * 0.5f;
            SDL_SetRenderDrawColor(renderer, pal[i][0], pal[i][1], pal[i][2], 255);
            SDL_FRect cell{Snap2(bx - half), Snap2(by - half),
                           static_cast<float>(sz), static_cast<float>(sz)};
            SDL_RenderFillRect(renderer, &cell);
        }
        return;
    }

    if (type_ == ProjectileType::Missile)
    {
        // Big cannon-shell tracer: a fat flame tail + smoke, larger than bullets.
        const float cx = position_.x + size_.x * 0.5f - cameraX;
        const float cy = position_.y + size_.y * 0.5f - cameraY;
        float dx = velocity_.x;
        float dy = velocity_.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 0.001f) { dx /= len; dy /= len; } else { dx = 1.0f; dy = 0.0f; }

        // Smoke puffs behind.
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        for (int i = 1; i <= 3; ++i)
        {
            const float px = cx - dx * (10.0f + i * 6.0f);
            const float py = cy - dy * (10.0f + i * 6.0f);
            SDL_SetRenderDrawColor(renderer, 90, 90, 96, 120);
            SDL_FRect puff{Snap2(px) - 3.0f, Snap2(py) - 3.0f, 6.0f, 6.0f};
            SDL_RenderFillRect(renderer, &puff);
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

        // Flame tail (far → near), bigger than the bullet tracer.
        static const Uint8 kPal[5][3] = {
            {138,20,20},{232,38,42},{255,122,0},{255,210,63},{255,246,192}};
        for (int i = 4; i >= 0; --i)
        {
            const float bx = cx - dx * (i * 4.0f);
            const float by = cy - dy * (i * 4.0f);
            const int sz = (i == 0) ? 8 : 4;
            const float half = sz * 0.5f;
            SDL_SetRenderDrawColor(renderer, kPal[i][0], kPal[i][1], kPal[i][2], 255);
            SDL_FRect cell{Snap2(bx - half), Snap2(by - half),
                           static_cast<float>(sz), static_cast<float>(sz)};
            SDL_RenderFillRect(renderer, &cell);
        }
        return;
    }

    SDL_FRect rect{Snap2(position_.x - cameraX), Snap2(position_.y - cameraY),
                   EvenSize(size_.x), EvenSize(size_.y)};

    if (type_ == ProjectileType::Laser)
    {
        SDL_SetRenderDrawColor(renderer, 120, 220, 255, 255);
    }
    else
    {
        if (fromPlayer_)
        {
            SDL_SetRenderDrawColor(renderer, 255, 240, 120, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer, 255, 90, 90, 255);
        }
    }
    SDL_RenderFillRect(renderer, &rect);
}
