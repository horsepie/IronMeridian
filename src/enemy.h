#pragma once

#include <SDL3/SDL.h>
#include <string>

#include "entity.h"
#include "projectile.h"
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

    void Update(float deltaTime, const Vec2& playerPos, PixelTerrain& terrain, std::vector<Projectile>& projectiles);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const override;

    void TakeDamage(int amount);

    bool LoadTexture(SDL_Renderer* renderer, const std::string& path);
    bool IsAlive() const { return health_ > 0; }
    EnemyType GetType() const { return type_; }

private:
    void FireAt(const Vec2& target, std::vector<Projectile>& projectiles);

    EnemyType type_ = EnemyType::Soldier;
    float speed_ = 60.0f;
    float fireCooldown_ = 0.0f;
    float fireRate_ = 1.5f;
    float aggroRange_ = 400.0f;
    float dir_ = -1.0f;
    float hoverY_ = 0.0f;
    float hoverPhase_ = 0.0f;
    int frameWidth_ = 32;
    int frame_ = 0;

#ifdef HAVE_SDL_IMAGE
    SDL_Texture* texture_ = nullptr;
#endif
};
