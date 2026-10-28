#pragma once

#include <SDL3/SDL.h>
#include <string>

struct Vec2
{
    float x = 0.0f;
    float y = 0.0f;
};

class Entity
{
public:
    virtual ~Entity() = default;

    virtual void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const = 0;

    Vec2 GetPosition() const { return position_; }
    Vec2 GetSize() const { return size_; }
    int GetHealth() const { return health_; }
    bool IsActive() const { return active_; }
    void SetActive(bool value) { active_ = value; }
    void SetPosition(float x, float y) { position_.x = x; position_.y = y; }

    // Pixel-based physics: apply an impulse (e.g. from an explosion).
    void ApplyKnockback(float vx, float vy)
    {
        velocity_.x += vx;
        velocity_.y += vy;
    }

    SDL_FRect GetBounds() const
    {
        return SDL_FRect{position_.x, position_.y, size_.x, size_.y};
    }

protected:
    Vec2 position_{};
    Vec2 velocity_{};
    Vec2 size_{32.0f, 32.0f};
    int health_ = 1;
    int maxHealth_ = 1;
    bool active_ = true;
};
