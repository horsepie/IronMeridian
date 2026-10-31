#pragma once

#include "projectile.h"

#include <cstddef>
#include <vector>

class ProjectilePool
{
public:
    explicit ProjectilePool(std::size_t capacity = 512);

    Projectile* Acquire(float x, float y, float vx, float vy, int damage, bool fromPlayer, ProjectileType type);
    void Update(float deltaTime);
    void Clear();

    std::vector<Projectile>& GetAll() { return slots_; }
    const std::vector<Projectile>& GetAll() const { return slots_; }
    std::size_t GetCapacity() const { return capacity_; }
    std::size_t GetActiveCount() const;

private:
    std::vector<Projectile> slots_;
    std::size_t capacity_ = 512;
};
