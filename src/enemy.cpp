#include "enemy.h"

#include <SDL3/SDL.h>
#include <cmath>


static bool PixelsSolidForEnemy(PixelTerrain& terrain, const SDL_FRect& bounds)
{
    return terrain.RectSolid(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f);
}

Enemy::Enemy(EnemyType type, float x, float y)
    : type_(type)
{
    position_.x = x;
    position_.y = y;

    switch (type_)
    {
        case EnemyType::Turret:
            size_ = {24.0f, 24.0f};
            health_ = maxHealth_ = 30;
            speed_ = 0.0f;
            fireRate_ = 1.2f;
            break;
        case EnemyType::Drone:
            size_ = {20.0f, 20.0f};
            health_ = maxHealth_ = 20;
            speed_ = 80.0f;
            fireRate_ = 1.6f;
            break;
        case EnemyType::Soldier:
            size_ = {22.0f, 34.0f};
            health_ = maxHealth_ = 25;
            speed_ = 70.0f;
            fireRate_ = 1.8f;
            break;
        case EnemyType::Tank:
            size_ = {40.0f, 28.0f};
            health_ = maxHealth_ = 80;
            speed_ = 40.0f;
            fireRate_ = 2.2f;
            break;
        case EnemyType::Boss:
            size_ = {64.0f, 64.0f};
            health_ = maxHealth_ = 400;
            speed_ = 30.0f;
            fireRate_ = 1.0f;
            break;
    }
    hoverY_ = position_.y;
    hoverPhase_ = static_cast<float>(rand()) / RAND_MAX * 6.28f;
}

Enemy::~Enemy()
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr) { SDL_DestroyTexture(texture_); texture_ = nullptr; }
#endif
}

void Enemy::Update(float deltaTime, const Vec2& playerPos, PixelTerrain& terrain, std::vector<Projectile>& projectiles)
{
    if (health_ <= 0)
    {
        active_ = false;
        return;
    }

    float dx = playerPos.x - position_.x;
    float dy = playerPos.y - position_.y;
    float dist = std::sqrt(dx * dx + dy * dy);

    fireCooldown_ -= deltaTime;

    if (type_ == EnemyType::Turret)
    {
        if (dist < aggroRange_ && fireCooldown_ <= 0.0f)
        {
            FireAt(playerPos, projectiles);
            fireCooldown_ = fireRate_;
        }
        return;
    }

    if (type_ == EnemyType::Drone)
    {
        hoverPhase_ += deltaTime * 3.0f;
        float targetY = hoverY_ + std::sin(hoverPhase_) * 30.0f;
        if (position_.y < targetY) velocity_.y = speed_;
        else if (position_.y > targetY) velocity_.y = -speed_;
        else velocity_.y = 0.0f;

        if (std::fabs(dx) > 10.0f)
        {
            velocity_.x = (dx > 0 ? speed_ : -speed_);
        }
        else
        {
            velocity_.x = 0.0f;
        }
    }
    else
    {
        // Ground enemies move toward player on ground
        if (dist < aggroRange_)
        {
            velocity_.x = (dx > 0 ? speed_ : -speed_);
        }
        else
        {
            velocity_.x = 0.0f;
        }
    }

    // Apply velocity
    position_.x += velocity_.x * deltaTime;

    // Gravity for ground enemies
    if (type_ != EnemyType::Drone)
    {
        velocity_.y += 900.0f * deltaTime;
        if (velocity_.y > 500.0f) velocity_.y = 500.0f;
        position_.y += velocity_.y * deltaTime;

        // Ground collision
        SDL_FRect bounds = GetBounds();
        if (PixelsSolidForEnemy(terrain, bounds))
        {
            position_.y -= velocity_.y * deltaTime;
            velocity_.y = 0.0f;
            // snap to ground? approximate
        }
    }

    // Fire
    if (dist < aggroRange_ && fireCooldown_ <= 0.0f)
    {
        FireAt(playerPos, projectiles);
        fireCooldown_ = fireRate_;
    }
}

bool Enemy::LoadTexture(SDL_Renderer* renderer, const std::string& path)
{
#ifdef HAVE_SDL_IMAGE
    if (renderer == nullptr) return false;
    SDL_Texture* loaded = IMG_LoadTexture(renderer, path.c_str());
    if (loaded == nullptr) return false;
    if (texture_ != nullptr) SDL_DestroyTexture(texture_);
    texture_ = loaded;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    float w=0,h=0; SDL_GetTextureSize(texture_, &w, &h);
    if (w>0 && h>0) { frameWidth_ = static_cast<int>(w)/4; size_.x = frameWidth_; size_.y = h; }
    return true;
#else
    (void)renderer;(void)path; return false;
#endif
}

void Enemy::FireAt(const Vec2& target, std::vector<Projectile>& projectiles)
{
    float cx = position_.x + size_.x / 2.0f;
    float cy = position_.y + size_.y / 2.0f;
    float dx = target.x - cx;
    float dy = target.y - cy;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f) return;
    dx /= len;
    dy /= len;

    float speed = 260.0f;
    int dmg = 10;
    if (type_ == EnemyType::Tank) { speed = 320.0f; dmg = 15; }
    if (type_ == EnemyType::Boss) { speed = 300.0f; dmg = 20; }
    projectiles.emplace_back(cx, cy, dx * speed, dy * speed, dmg, false, ProjectileType::Bullet);
}

void Enemy::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    SDL_FRect rect{position_.x - cameraX, position_.y - cameraY, size_.x, size_.y};

#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        SDL_FRect src{0.0f, 0.0f, static_cast<float>(frameWidth_), size_.y};
        SDL_RenderTexture(renderer, texture_, &src, &rect);
    }
    else
#endif
    {
    switch (type_)
    {
        case EnemyType::Turret: SDL_SetRenderDrawColor(renderer, 180, 80, 80, 255); break;
        case EnemyType::Drone: SDL_SetRenderDrawColor(renderer, 200, 120, 200, 255); break;
        case EnemyType::Soldier: SDL_SetRenderDrawColor(renderer, 200, 100, 60, 255); break;
        case EnemyType::Tank: SDL_SetRenderDrawColor(renderer, 120, 120, 140, 255); break;
        case EnemyType::Boss: SDL_SetRenderDrawColor(renderer, 180, 40, 40, 255); break;
    }
    SDL_RenderFillRect(renderer, &rect);

    }

    // Health bar
    float ratio = static_cast<float>(health_) / static_cast<float>(maxHealth_);
    SDL_FRect bg{rect.x, rect.y - 6, rect.w, 4};
    SDL_SetRenderDrawColor(renderer, 40, 40, 40, 255);
    SDL_RenderFillRect(renderer, &bg);
    SDL_FRect fg{rect.x, rect.y - 6, rect.w * ratio, 4};
    SDL_SetRenderDrawColor(renderer, 220, 60, 60, 255);
    SDL_RenderFillRect(renderer, &fg);
}

void Enemy::TakeDamage(int amount)
{
    health_ -= amount;
    if (health_ <= 0)
    {
        health_ = 0;
        active_ = false;
    }
}
