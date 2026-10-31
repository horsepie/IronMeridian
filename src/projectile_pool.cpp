#include "projectile_pool.h"

ProjectilePool::ProjectilePool(std::size_t capacity)
    : capacity_(capacity)
{
    slots_.resize(capacity_);
}

Projectile* ProjectilePool::Acquire(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type)
{
    for (auto& slot : slots_)
    {
        if (!slot.IsActive())
        {
            slot.Reset(x, y, vx, vy, damage, fromPlayer, type);
            return &slot;
        }
    }
    // Pool full: drop the shot.
    return nullptr;
}

void ProjectilePool::Update(float deltaTime)
{
    for (auto& slot : slots_)
    {
        if (slot.IsActive())
        {
            slot.Update(deltaTime);
        }
    }
}

void ProjectilePool::Clear()
{
    for (auto& slot : slots_)
    {
        slot.SetActive(false);
    }
}

std::size_t ProjectilePool::GetActiveCount() const
{
    std::size_t count = 0;
    for (const auto& slot : slots_)
    {
        if (slot.IsActive()) ++count;
    }
    return count;
}
