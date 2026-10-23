#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <cmath>

struct Vec2
{
    float x = 0.0f;
    float y = 0.0f;
};

// A request from a Player/Enemy to carve terrain on impact. Collected into a
// vector during entity updates and drained into Game::eventQueue_ afterwards,
// so all carving goes through the TerrainCarved event handler (debris sampling,
// texture updates, etc.) instead of bypassing it.
struct TerrainCarve
{
    int cx = 0;
    int cy = 0;
    int radius = 0;
    int power = 0;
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

    // Apply an impulse (e.g. from an explosion). Stored separately from
    // velocity_ so AI code that writes velocity_ every frame cannot overwrite it,
    // and so the impulse decays on its own timer rather than being clamped by
    // Player::ApplyHorizontalMovement or the enemy AI's per-frame assignment.
    void ApplyKnockback(float vx, float vy)
    {
        knockbackVel_.x += vx;
        knockbackVel_.y += vy;
        knockbackTimer_ = 0.35f;
    }

    SDL_FRect GetBounds() const
    {
        return SDL_FRect{position_.x, position_.y, size_.x, size_.y};
    }

protected:
    Vec2 position_{};
    Vec2 velocity_{};
    Vec2 knockbackVel_{};          // NEW: decays independently of velocity_
    float knockbackTimer_ = 0.0f;  // NEW: seconds of active knockback
    Vec2 size_{32.0f, 32.0f};
    int health_ = 1;
    int maxHealth_ = 1;
    bool active_ = true;

    // Called by subclasses at the top of their Update. Decays the knockback
    // impulse and clears it once the timer expires.
    void UpdateKnockback(float deltaTime)
    {
        if (knockbackTimer_ <= 0.0f) return;
        knockbackTimer_ -= deltaTime;
        if (knockbackTimer_ <= 0.0f)
        {
            knockbackVel_ = {};
            knockbackTimer_ = 0.0f;
        }
        else
        {
            const float decay = std::exp(-8.0f * deltaTime);
            knockbackVel_.x *= decay;
            knockbackVel_.y *= decay;
        }
    }

    // Sum of AI/input velocity and current knockback velocity. Use this for
    // position integration so knockback is applied even while the entity's
    // AI keeps writing to velocity_.
    Vec2 GetEffectiveVelocity() const
    {
        return {velocity_.x + knockbackVel_.x, velocity_.y + knockbackVel_.y};
    }
};
