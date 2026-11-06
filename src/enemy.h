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

    // Health bar drawn separately (after the lighting pass) so it stays crisp
    // and is not darkened by the scene multiply.
    void RenderHealthBar(SDL_Renderer* renderer, float cameraX, float cameraY) const;
    // Pure-white damage flash (drawn after lighting so it stays #FFFFFF).
    bool IsWhiteFlashing() const { return damageFlash_ > 0.0f; }
    void RenderFlash(SDL_Renderer* renderer, float cameraX, float cameraY) const;

    void TakeDamage(int amount);
    void SetMaxHealth(int v) { health_ = maxHealth_ = v; }
    int GetMaxHealth() const { return maxHealth_; }
    void ScaleFireRate(float s) { fireRate_ *= s; }
    // Load the whole image as one static frame (1 direction), flipped for facing.
    void SetSingleSprite(bool s) { singleSprite_ = s; frameCount_ = s ? 1 : 8; }
    // Use a shared multi-frame sheet (1 row, N columns) built from the droid files.
    void SetAnimation(SDL_Renderer* renderer, SDL_Texture* sheet, int frameCount,
                      int frameW, int frameH, float targetW = 0.0f, float targetH = 0.0f);
    void SetJet(bool j) { jet_ = j; }
    bool HasJet() const { return jet_; }
    // True if the enemy fired this frame (consumed once by Game for SFX).
    bool ConsumeFired() { bool f = fired_; fired_ = false; return f; }
    // Build a hue-shifted sprite copy for a per-stage palette.
    void SetHueShift(SDL_Renderer* renderer, float hueOffset, float valueScale = 1.0f);

    bool LoadTexture(SDL_Renderer* renderer, const std::string& path);
    bool IsAlive() const { return health_ > 0; }
    EnemyType GetType() const { return type_; }
    float GetHealthRatio() const
    {
        return maxHealth_ > 0 ? static_cast<float>(health_) / static_cast<float>(maxHealth_) : 0.0f;
    }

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
    bool fired_ = false;
    // Boss-only charge (periodic rush toward the player).
    float chargeTimer_ = 0.0f;
    float chargeCooldown_ = 0.0f;
    bool bossPhase2_ = false;
    bool singleSprite_ = false;
    bool singleRow_ = false;
    bool sharedTex_ = false;
    bool jet_ = false;

    // Per-level hue-shifted sprite copy (null = use the base texture).
    SDL_Texture* hueTex_ = nullptr;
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
    SDL_Texture* whiteTex_ = nullptr;
#endif

    // Visual-only draw scale (boss is drawn 2x without changing its hitbox).
    float renderScale_ = 1.0f;
};
