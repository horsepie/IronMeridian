#include "pickup.h"

#include <cmath>

Pickup::Pickup(PickupType type, float x, float y)
    : type_(type)
{
    position_.x = x;
    position_.y = y;
    baseY_ = y;
    size_ = {16.0f, 16.0f};
    bobPhase_ = static_cast<float>(rand()) / RAND_MAX * 6.28f;
}

void Pickup::Update(float deltaTime)
{
    if (!active_) return;
    bobPhase_ += deltaTime * 3.0f;
    position_.y = baseY_ + std::sin(bobPhase_) * 4.0f;
}

void Pickup::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    if (!active_) return;
    SDL_FRect rect{position_.x - cameraX, position_.y - cameraY, size_.x, size_.y};

    switch (type_)
    {
        case PickupType::Health: SDL_SetRenderDrawColor(renderer, 80, 220, 120, 255); break;
        case PickupType::Ammo: SDL_SetRenderDrawColor(renderer, 220, 200, 80, 255); break;
        case PickupType::Power: SDL_SetRenderDrawColor(renderer, 120, 180, 255, 255); break;
    }
    SDL_RenderFillRect(renderer, &rect);
}
