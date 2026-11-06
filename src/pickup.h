#pragma once

#include <SDL3/SDL.h>

#include "entity.h"

enum class PickupType
{
    Health,
    Ammo,
    Power
};

class Pickup : public Entity
{
public:
    Pickup(PickupType type, float x, float y);

    void Update(float deltaTime);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const override;

    PickupType GetType() const { return type_; }

private:
    PickupType type_ = PickupType::Health;
    float bobPhase_ = 0.0f;
    float baseY_ = 0.0f;
    float baseX_ = 0.0f;
};
