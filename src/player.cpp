#include "player.h"

#include <SDL3/SDL.h>
#include <cmath>

Player::Player(float x, float y, int screenWidth, int screenHeight)
    : screenWidth_(screenWidth), screenHeight_(screenHeight)
{
    position_.x = x;
    position_.y = y;
    size_.x = 28.0f;
    size_.y = 36.0f;
    health_ = 100;
    maxHealth_ = 100;
}

Player::~Player()
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
    if (armTexture_ != nullptr)
    {
        SDL_DestroyTexture(armTexture_);
        armTexture_ = nullptr;
    }
#endif
}

bool Player::LoadTexture(SDL_Renderer* renderer, const std::string& path)
{
#ifdef HAVE_SDL_IMAGE
    if (renderer == nullptr)
    {
        return false;
    }
    SDL_Texture* loaded = IMG_LoadTexture(renderer, path.c_str());
    if (loaded == nullptr)
    {
        return false;
    }
    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
    }
    texture_ = loaded;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    float w = 0.0f, h = 0.0f;
    SDL_GetTextureSize(texture_, &w, &h);
    if (w > 0.0f && h > 0.0f)
    {
        frameWidth_ = static_cast<int>(w) / frameCount_;
        size_.x = static_cast<float>(frameWidth_);
        size_.y = h;
    }
    return true;
#else
    (void)renderer;
    (void)path;
    return false;
#endif
}

bool Player::LoadArmTexture(SDL_Renderer* renderer, const std::string& path)
{
#ifdef HAVE_SDL_IMAGE
    if (renderer == nullptr) return false;
    SDL_Texture* loaded = IMG_LoadTexture(renderer, path.c_str());
    if (loaded == nullptr) return false;
    if (armTexture_ != nullptr) SDL_DestroyTexture(armTexture_);
    armTexture_ = loaded;
    SDL_SetTextureScaleMode(armTexture_, SDL_SCALEMODE_NEAREST);
    float w=0,h=0; SDL_GetTextureSize(armTexture_, &w, &h);
    if (w>0 && h>0) { armW_ = static_cast<int>(w); armH_ = static_cast<int>(h); }
    return true;
#else
    (void)renderer; (void)path; return false;
#endif
}

static bool PixelsSolid(PixelTerrain& terrain, const SDL_FRect& bounds)
{
    return terrain.RectSolid(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f);
}

void Player::ChangeState(PlayerState newState)
{
    if (state_ == newState) return;
    state_ = newState;
}

void Player::UpdateIdle(float deltaTime)
{
    (void)deltaTime;
}

void Player::UpdateRun(float deltaTime)
{
    (void)deltaTime;
}

void Player::UpdateJump(float deltaTime)
{
    (void)deltaTime;
}

void Player::UpdateFall(float deltaTime)
{
    (void)deltaTime;
}

void Player::UpdateHover(float deltaTime)
{
    fuel_ -= 40.0f * deltaTime;
    if (fuel_ < 0.0f) fuel_ = 0.0f;
}

void Player::UpdateDash(float deltaTime)
{
    if (dashTimer_ > 0.0f)
    {
        dashTimer_ -= deltaTime;
    }
}

void Player::UpdateShield(float deltaTime)
{
    (void)deltaTime;
}

void Player::UpdateMelee(float deltaTime)
{
    (void)deltaTime;
}

void Player::HandleInput(const bool* keys, float aimX, float aimY, bool shoot, bool altShoot, float deltaTime)
{
    (void)deltaTime;

    aimX_ = aimX;
    aimY_ = aimY;

    // Horizontal input
    float inputX = 0.0f;
    if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])
    {
        inputX -= 1.0f;
    }
    if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT])
    {
        inputX += 1.0f;
    }

    float targetSpeed = inputX * maxSpeed_;
    if (shielding_)
    {
        targetSpeed *= 0.4f;
    }

    if (inputX != 0.0f)
    {
        velocity_.x += (targetSpeed > velocity_.x ? accel_ : -accel_) * 0.016f;
        if ((targetSpeed > 0 && velocity_.x > targetSpeed) || (targetSpeed < 0 && velocity_.x < targetSpeed))
        {
            velocity_.x = targetSpeed;
        }
    }
    else
    {
        if (velocity_.x > 0)
        {
            velocity_.x -= friction_ * 0.016f;
            if (velocity_.x < 0) velocity_.x = 0;
        }
        else if (velocity_.x < 0)
        {
            velocity_.x += friction_ * 0.016f;
            if (velocity_.x > 0) velocity_.x = 0;
        }
    }

    // Dash
    dashCooldown_ -= 0.016f;
    if (dashTimer_ > 0.0f)
    {
        dashTimer_ -= 0.016f;
    }

    if ((keys[SDL_SCANCODE_SPACE]) && dashCooldown_ <= 0.0f && dashTimer_ <= 0.0f)
    {
        float dir = (inputX != 0.0f) ? inputX : ((aimX_ > position_.x) ? 1.0f : -1.0f);
        dashTimer_ = 0.18f;
        dashCooldown_ = 0.7f;
        velocity_.x = dir * maxSpeed_ * 2.2f;
        velocity_.y = 0.0f;
    }

    // Jump
    if ((keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]) && grounded_)
    {
        velocity_.y = -jumpSpeed_;
        grounded_ = false;
    }

    // Shield
    shielding_ = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];

    // Weapon select
    if (keys[SDL_SCANCODE_1]) weapon_ = 0;
    if (keys[SDL_SCANCODE_2]) weapon_ = 1;
    if (keys[SDL_SCANCODE_3]) weapon_ = 2;

    // Cooldowns
    shootCooldown_ -= 0.016f;
    punchCooldown_ -= 0.016f;

    // Shooting handled in Update with projectile list
    (void)shoot;
    (void)altShoot;
}

void Player::Update(float deltaTime, PixelTerrain& terrain, std::vector<Projectile>& projectiles)
{
    (void)projectiles;
    if (health_ <= 0)
    {
        ChangeState(PlayerState::Dead);
        return;
    }

    // Horizontal movement integration
    position_.x += velocity_.x * deltaTime;

    SDL_FRect cbounds{position_.x + (size_.x - colliderW_) / 2.0f,
                      position_.y + (size_.y - colliderH_) / 2.0f,
                      colliderW_, colliderH_};
    if (PixelsSolid(terrain, cbounds))
    {
        // revert
        position_.x -= velocity_.x * deltaTime;
        velocity_.x = 0.0f;
    }

    // Vertical
    bool hovering = false;
    const bool* keys = SDL_GetKeyboardState(nullptr);
    if (!grounded_ && (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]) && fuel_ > 0.0f)
    {
        hovering = true;
        UpdateHover(deltaTime);
    }

    float grav = hovering ? hoverGravity_ : gravity_;
    velocity_.y += grav * deltaTime;
    if (velocity_.y > 600.0f) velocity_.y = 600.0f;

    position_.y += velocity_.y * deltaTime;
    SDL_FRect cbounds2{position_.x + (size_.x - colliderW_) / 2.0f,
                       position_.y + (size_.y - colliderH_) / 2.0f,
                       colliderW_, colliderH_};
    if (PixelsSolid(terrain, cbounds2))
    {
        if (velocity_.y > 0.0f)
        {
            grounded_ = true;
        }
        position_.y -= velocity_.y * deltaTime;
        velocity_.y = 0.0f;
    }
    else
    {
        grounded_ = false;
    }

    // Fuel regen
    if (grounded_)
    {
        fuel_ += 30.0f * deltaTime;
        if (fuel_ > maxFuel_) fuel_ = maxFuel_;
    }

    // World bounds
    if (position_.x < 0) position_.x = 0;
    if (position_.y < 0) position_.y = 0;

    // State machine transition (priority: Dead, Dash, Melee, Shield, Hover, Jump/Fall, Run/Idle)
    if (dashTimer_ > 0.0f)
    {
        ChangeState(PlayerState::Dash);
    }
    else if (weapon_ == 2 && punchCooldown_ > 0.4f)
    {
        ChangeState(PlayerState::Melee);
    }
    else if (shielding_)
    {
        ChangeState(PlayerState::Shield);
    }
    else if (hovering)
    {
        ChangeState(PlayerState::Hover);
    }
    else if (!grounded_)
    {
        if (velocity_.y < 0.0f) ChangeState(PlayerState::Jump);
        else ChangeState(PlayerState::Fall);
    }
    else if (std::fabs(velocity_.x) > 10.0f)
    {
        ChangeState(PlayerState::Run);
    }
    else
    {
        ChangeState(PlayerState::Idle);
    }

    // Animation
    frameTimer_ += deltaTime;
    bool moving = std::fabs(velocity_.x) > 10.0f || std::fabs(velocity_.y) > 10.0f;
    if (moving)
    {
        if (frameTimer_ > 0.12f)
        {
            frameTimer_ = 0.0f;
            frame_ = (frame_ + 1) % 3;
        }
    }
    else
    {
        frame_ = 0;
        frameTimer_ = 0.0f;
    }

    // Invuln
    if (invuln_ > 0.0f)
    {
        invuln_ -= deltaTime;
    }

    // Dash timer friction override handled in handle input

    // Shooting
    // We need shoot state; stored? We'll handle via separate method? For simplicity, auto-fire if mouse held? 
    // We'll implement in Game by calling Fire methods when clicked. Here cooldowns only.
}

void Player::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    SDL_FRect rect{position_.x - cameraX, position_.y - cameraY, size_.x, size_.y};

#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        SDL_FRect src{static_cast<float>(frame_ * frameWidth_), 0.0f,
                     static_cast<float>(frameWidth_), size_.y};
        SDL_RenderTexture(renderer, texture_, &src, &rect);
    }
    else
#endif
    {
        if (invuln_ > 0.0f && static_cast<int>(invuln_ * 10) % 2 == 0)
        {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer, 60, 180, 220, 255);
        }
        SDL_RenderFillRect(renderer, &rect);
    }

    // Shield
    if (shielding_)
    {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 120, 200, 255, 120);
        SDL_FRect shieldRect{rect.x - 6, rect.y - 6, rect.w + 12, rect.h + 12};
        SDL_RenderRect(renderer, &shieldRect);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

#ifdef HAVE_SDL_IMAGE
    if (armTexture_ != nullptr)
    {
        float pcx = position_.x + size_.x / 2.0f;
        float pcy = position_.y + size_.y / 2.0f;
        float dx = aimX_ - pcx;
        float dy = aimY_ - pcy;
        float angle = std::atan2(dy, dx) * 180.0f / 3.14159265f;

        SDL_FRect dst{pcx - cameraX, pcy - cameraY - armH_ / 2.0f,
                      static_cast<float>(armW_), static_cast<float>(armH_)};
        SDL_FPoint center{0.0f, armH_ / 2.0f};
        SDL_RenderTextureRotated(renderer, armTexture_, nullptr, &dst, angle, &center, SDL_FLIP_NONE);
    }
#endif
}

void Player::TakeDamage(int amount)
{
    if (invuln_ > 0.0f || shielding_)
    {
        return;
    }
    health_ -= amount;
    if (health_ < 0) health_ = 0;
    invuln_ = 0.8f;
}

void Player::Heal(int amount)
{
    health_ += amount;
    if (health_ > maxHealth_) health_ = maxHealth_;
}

void Player::AddAmmo(int amount)
{
    ammo_ += amount;
    if (ammo_ > maxAmmo_) ammo_ = maxAmmo_;
}

void Player::PowerUpWeapon()
{
    if (weaponLevel_ < 3) weaponLevel_++;
}

bool Player::FirePrimary(ProjectilePool& pool, float aimX, float aimY)
{
    if (shootCooldown_ > 0.0f) return false;

    float cx = position_.x + size_.x / 2.0f;
    float cy = position_.y + size_.y / 2.0f;
    float dx = aimX - cx;
    float dy = aimY - cy;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f) return false;
    dx /= len;
    dy /= len;

    if (weapon_ == 0)
    {
        float speed = 480.0f + weaponLevel_ * 40.0f;
        int dmg = 4 + weaponLevel_ * 2;
        int bullets = weaponLevel_;
        bool fired = false;
        for (int i = 0; i < bullets; ++i)
        {
            float spread = (i - (bullets - 1) / 2.0f) * 0.08f;
            float a = std::atan2(dy, dx) + spread;
            if (pool.Acquire(cx, cy, std::cos(a) * speed, std::sin(a) * speed, dmg, true, ProjectileType::Bullet) != nullptr)
            {
                fired = true;
            }
        }
        if (!fired) return false;
        shootCooldown_ = 0.18f;
        return true;
    }
    else if (weapon_ == 1)
    {
        float speed = 700.0f;
        if (pool.Acquire(cx, cy, dx * speed, dy * speed, 2, true, ProjectileType::Laser) == nullptr)
        {
            return false;
        }
        shootCooldown_ = 0.05f;
        return true;
    }
    else if (weapon_ == 2)
    {
        if (punchCooldown_ > 0.0f) return false;
        // punch as short-range projectile
        if (pool.Acquire(cx + dx * 20.0f, cy + dy * 20.0f, dx * 120.0f, dy * 120.0f, 25 + weaponLevel_ * 10, true, ProjectileType::Bullet) == nullptr)
        {
            return false;
        }
        punchCooldown_ = 0.45f;
        shootCooldown_ = 0.45f;
        return true;
    }
    return false;
}

bool Player::FireMissile(ProjectilePool& pool, float aimX, float aimY)
{
    if (ammo_ <= 0) return false;
    if (shootCooldown_ > 0.0f) return false;

    float cx = position_.x + size_.x / 2.0f;
    float cy = position_.y + size_.y / 2.0f;
    float dx = aimX - cx;
    float dy = aimY - cy;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f)
    {
        return false;
    }
    dx /= len;
    dy /= len;

    if (pool.Acquire(cx, cy, dx * 360.0f, dy * 360.0f, 20, true, ProjectileType::Missile) == nullptr)
    {
        return false;
    }
    ammo_--;
    shootCooldown_ = 0.35f;
    return true;
}

