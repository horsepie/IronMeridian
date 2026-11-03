#include "projectile.h"

#include <SDL3/SDL.h>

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

    SDL_FRect rect{Snap2(position_.x - cameraX), Snap2(position_.y - cameraY),
                   EvenSize(size_.x), EvenSize(size_.y)};

    if (type_ == ProjectileType::Missile)
    {
        SDL_SetRenderDrawColor(renderer, 255, 180, 60, 255);
    }
    else if (type_ == ProjectileType::Laser)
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
