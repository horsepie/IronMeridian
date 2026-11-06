#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <vector>

#include "entity.h"
#include "player_input.h"
#include "projectile.h"
#include "projectile_pool.h"
#include "tilemap.h"
#include "pixelterrain.h"

#ifdef HAVE_SDL_IMAGE
#include <SDL3_image/SDL_image.h>
#endif

enum class PlayerState
{
    Idle,
    Run,
    Jump,
    Fall,
    Hover,
    Dash,
    Dead
};

class Player : public Entity
{
public:
    Player(float x, float y, int screenWidth, int screenHeight);

    ~Player() override;

    bool LoadTexture(SDL_Renderer* renderer, const std::string& path);
    bool LoadArmTexture(SDL_Renderer* renderer, const std::string& path);

    void HandleInput(const PlayerInput& input, float deltaTime);
    void Update(float deltaTime, PixelTerrain& terrain, std::vector<Projectile>& projectiles,
                std::vector<TerrainCarve>& pendingCarves);
    void Render(SDL_Renderer* renderer, float cameraX, float cameraY) const override;

    int GetHealth() const { return health_; }
    int GetMaxHealth() const { return maxHealth_; }
    int GetAmmo() const { return ammo_; }
    float GetFuel() const { return fuel_; }
    float GetMaxFuel() const { return maxFuel_; }
    bool IsFuelFlashing() const { return fuelFlash_ > 0.0f; }
    bool IsAlive() const { return health_ > 0; }
    PlayerState GetState() const { return state_; }
    bool IsDashing() const { return dashTimer_ > 0.0f; }
    float GetFacing() const { return facingLeft_ ? -1.0f : 1.0f; }
    int GetFrame() const { return frame_; }
    // Pure-white damage flash (drawn after lighting so it stays #FFFFFF).
    bool IsWhiteFlashing() const;
    void RenderFlash(SDL_Renderer* renderer, float cameraX, float cameraY) const;
    // Additive blue copy of the sprite at a past world position (dash afterimage).
    void RenderGhost(SDL_Renderer* renderer, float cameraX, float cameraY,
                     float worldX, float worldY, int frame, bool facingLeft,
                     float alpha) const;
    // True while the jetpack/hover is actively lifting the player.
    bool IsFlying() const { return state_ == PlayerState::Hover; }
    // True if the current dash slammed into terrain this frame (consumed once).
    bool ConsumeDashCollision() { bool b = dashHitWall_; dashHitWall_ = false; return b; }

    // Laser sight endpoint (world coords), set by Game each frame via raycast.
    void SetLaserEnd(float x, float y) { laserEndX_ = x; laserEndY_ = y; laserValid_ = true; }
    // Head/muzzle origin (world coords) for firing and the laser sight.
    Vec2 GetHeadPos() const { return {position_.x + size_.x * 0.5f, position_.y + size_.y * 0.15f}; }
    // True if the bottom-aligned collider overlaps solid terrain. Used by the
    // spawn-safety check so the player never starts embedded in a wall/ceiling.
    bool OverlapsSolid(PixelTerrain& terrain) const;
    void ChangeState(PlayerState newState);
    void UpdateIdle(float deltaTime);
    void UpdateRun(float deltaTime);
    void UpdateJump(float deltaTime);
    void UpdateFall(float deltaTime);
    void UpdateHover(float deltaTime);
    void UpdateDash(float deltaTime);
    void TakeDamage(int amount);
    void Heal(int amount);
    void AddAmmo(int amount);
    void PowerUpWeapon();

    // Copy health/ammo/fuel/weapon level from another player (used when the
    // player is respawned at a new stage so progression carries over).
    void SetStats(int health, int maxHealth, int ammo, float fuel, float maxFuel, int weaponLevel);
    int GetWeaponLevel() const { return weaponLevel_; }

    bool FirePrimary(ProjectilePool& pool, float aimX, float aimY);
    bool FireMissile(ProjectilePool& pool, float aimX, float aimY);

    // Consumed once per frame by Game::Update. Returns true if the trigger
    // fired this frame (and clears it, so a second call the same frame
    // returns false).
    bool ConsumeFootstepTrigger();
    bool ConsumeJumpTrigger();

    // Hoover mode: vacuum debris within kHooverRadius to refill fuel.
    // Disables all weapons while active.
    void SetHooverMode(bool on);
    bool IsHoovering() const { return hooverMode_; }
    bool IsOvercharged() const { return overchargeTimer_ > 0.0f; }
    void UpdateOvercharge(float deltaTime);
    void UpdateHoover(float deltaTime, PixelTerrain& terrain,
                      std::vector<PixelTerrain::DebrisSpawn>& outHoovered);

private:

    void ApplyHorizontalMovement(float inputX, float deltaTime);

    int screenWidth_ = 800;

    int frame_ = 0;
    float frameTimer_ = 0.0f;
    int frameCount_ = 12;
    int frameWidth_ = 93;
    int frameHeight_ = 131;
    int screenHeight_ = 600;

    float colliderW_ = 22.0f;
    float colliderH_ = 34.0f;

    float accel_ = 900.0f;
    float maxSpeed_ = 260.0f;
    float friction_ = 700.0f;
    float jumpSpeed_ = 420.0f;
    float gravity_ = 900.0f;
    float hoverGravity_ = 220.0f;
    float fuel_ = 100.0f;
    float maxFuel_ = 100.0f;
    float fuelFlash_ = 0.0f;

    bool grounded_ = false;
    PlayerState state_ = PlayerState::Idle;
    // Last non-zero facing direction. Retained while stationary so releasing
    // input does not snap the sprite to face right.
    bool facingLeft_ = false;
    float invuln_ = 0.0f;
    float dashCooldown_ = 0.0f;
    float dashTimer_ = 0.0f;
    bool dashHitWall_ = false;
    float shootCooldown_ = 0.0f;

    int weaponLevel_ = 1;
    int ammo_ = 12;
    int maxAmmo_ = 36;

    float aimX_ = 0.0f;
    float aimY_ = 0.0f;

    float laserEndX_ = 0.0f;
    float laserEndY_ = 0.0f;
    bool laserValid_ = false;

    PlayerInput lastInput_{};

    bool footstepPending_ = false;
    bool jumpPending_ = false;

    // Hoover mode: vacuum debris to refuel. Middle-click toggles.
    bool hooverMode_ = false;
    float overchargeTimer_ = 0.0f;
    float overchargeCooldown_ = 0.0f;
    float hooverAccum_ = 0.0f;

#ifdef HAVE_SDL_IMAGE
    SDL_Texture* texture_ = nullptr;
    SDL_Texture* whiteTex_ = nullptr;
    SDL_Texture* armTexture_ = nullptr;
    int armW_ = 48;
    int armH_ = 16;
#endif
};
