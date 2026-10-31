#pragma once

#include "entity.h"

enum class ProjectileType
{
    Bullet,
    Missile,
    Laser
};

class Projectile : public Entity
{
public:
    // Default-construct to inactive. The pool materialises all slots up-front
    // via vector::resize, and Acquire scans for !IsActive(); without this,
    // every slot in a fresh pool reports active and Acquire returns nullptr
    // until Clear() is called. Reset() sets active_ = true on acquisition, so
    // this only affects the initial pool state.
    Projectile() { active_ = false; }
    Projectile(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type);
    void Reset(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type);

    void Update(float deltaTime);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const override;

    bool IsFromPlayer() const { return fromPlayer_; }
    ProjectileType GetType() const { return type_; }
    int GetDamage() const { return damage_; }
    int GetPower() const { return power_; }

private:
    bool fromPlayer_ = true;
    ProjectileType type_ = ProjectileType::Bullet;
    int damage_ = 1;
    int power_ = 1;
    float lifetime_ = 2.0f;
};
