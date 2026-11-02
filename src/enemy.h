#pragma once

#include <SDL3/SDL.h>
#include <string>

#include "entity.h"
#include "projectile.h"
#include "projectile_pool.h"
#include "tilemap.h"
#include "pixelterrain.h"

#ifdef HAVE_SDL_IMAGE
#include <SDL3_image/SDL_image.h>
#endif

enum class EnemyType
{
    Turret,
    Drone,
    Soldier,
    Tank,
    Boss
};

class Enemy : public Entity
{
public:
    Enemy(EnemyType type, float x, float y);
    ~Enemy() override;

    void Update(float deltaTime, const Vec2& playerPos, PixelTerrain& terrain, ProjectilePool& pool,
                std::vector<TerrainCarve>& pendingCarves);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const override;

    void TakeDamage(int amount);

    bool LoadTexture(SDL_Renderer* renderer, const std::string& path);
    bool IsAlive() const { return health_ > 0; }
    EnemyType GetType() const { return type_; }

    // True if the enemy's bounds overlap solid map terrain (ignores loose
    // debris). Used by the spawn-safety resolver.
    bool OverlapsSolid(PixelTerrain& terrain) const;

    // Reduce horizontal speed (crowd slowdown when enemies bunch up).
    void DampenHorizontal(float factor) { velocity_.x *= factor; }

private:
    void FireAt(const Vec2& target, ProjectilePool& pool);

    // Clear line of sight to the target (no map terrain in between).
    bool HasLineOfSight(PixelTerrain& terrain, const Vec2& target) const;

    // Clamp a source rect to the loaded texture bounds so off-sheet frames
    // never produce invisible draws.
    SDL_FRect ClampSourceRect(float sx, float sy, float sw, float sh, float tw, float th) const;

    EnemyType type_ = EnemyType::Soldier;
    float speed_ = 60.0f;
    float jumpSpeed_ = 320.0f;
    float jumpCooldown_ = 0.0f;
    float fireCooldown_ = 0.0f;
    float fireRate_ = 1.5f;
    float aggroRange_ = 400.0f;
    float dir_ = -1.0f;
    float hoverY_ = 0.0f;
    float hoverPhase_ = 0.0f;
    int frameWidth_ = 32;
    int frame_ = 0;
    int frameCount_ = 8;
    int cellH_ = 48;
    int row_ = 0; // 0 = dir2 right-facing, 1 = dir6 left-facing
    float frameTimer_ = 0.0f;

    // Visual damage feedback. Set to 0.15s in TakeDamage; decremented in
    // Update; drives a single red flash in Render. Enemies previously had no
    // visual indicator that they had been hit.
    float damageFlash_ = 0.0f;
    bool grounded_ = false;

#ifdef HAVE_SDL_IMAGE
    SDL_Texture* texture_ = nullptr;
#endif
};
