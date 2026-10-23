#include "enemy.h"

#include <SDL3/SDL.h>
#include <cmath>


static bool PixelsSolidForEnemy(PixelTerrain& terrain, const SDL_FRect& bounds)
{
    // Ignores settled debris. Enemies walk through rubble the same way the
    // player does, so they don't get stuck in the terrain they helped create.
    return terrain.RectSolidNonLoose(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f);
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

void Enemy::Update(float deltaTime, const Vec2& playerPos, PixelTerrain& terrain, ProjectilePool& pool,
            std::vector<TerrainCarve>& pendingCarves)
{
    if (health_ <= 0)
    {
        active_ = false;
        return;
    }

    if (damageFlash_ > 0.0f) damageFlash_ -= deltaTime;

    UpdateKnockback(deltaTime);

    float dx = playerPos.x - position_.x;
    float dy = playerPos.y - position_.y;
    float dist = std::sqrt(dx * dx + dy * dy);

    fireCooldown_ -= deltaTime;

    if (type_ == EnemyType::Turret)
    {
        if (dist < aggroRange_ && fireCooldown_ <= 0.0f)
        {
            FireAt(playerPos, pool);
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

    // Apply velocity (AI + knockback)
    const Vec2 effVelH = GetEffectiveVelocity();
    position_.x += effVelH.x * deltaTime;

    // X-axis terrain collision with impact carving. Same threshold as the
    // player (>= 300 px/s) so AI walking speed no longer carves; only a strong
    // knockback impulse punches through terrain. Carves are queued so debris
    // sampling runs via the TerrainCarved handler.
    SDL_FRect ebounds = GetBounds();
    if (PixelsSolidForEnemy(terrain, ebounds))
    {
        const int impactPower = static_cast<int>(std::abs(effVelH.x) / 100.0f);
        if (impactPower >= 3)
        {
            TerrainCarve tc{};
            tc.cx = static_cast<int>(position_.x + size_.x / 2.0f);
            tc.cy = static_cast<int>(position_.y + size_.y / 2.0f);
            tc.radius = 6;
            tc.power = impactPower;
            pendingCarves.push_back(tc);
        }
        position_.x -= effVelH.x * deltaTime;
        velocity_.x = 0.0f;
    }

    // Side-view animation: flip row based on movement direction
    // dir6 (camera at -X): mech faces RIGHT; dir2 (camera at +X): mech faces LEFT.
    if (velocity_.x > 0.0f) row_ = 1;  // dir6: mech faces right, moving right
    else if (velocity_.x < 0.0f) row_ = 0;  // dir2: mech faces left, moving left

    // Animate walk cycle when moving
    if (std::fabs(velocity_.x) > 10.0f) {
        frameTimer_ += deltaTime;
        if (frameTimer_ > 0.10f) {
            frameTimer_ = 0.0f;
            frame_ = (frame_ + 1) % frameCount_;
        }
    } else {
        frame_ = 0;
        frameTimer_ = 0.0f;
    }

    // Gravity applies only to grounded enemies.
    if (type_ != EnemyType::Drone)
    {
        velocity_.y += 900.0f * deltaTime;
        if (velocity_.y > 500.0f) velocity_.y = 500.0f;
    }

    // Integrate Y using AI velocity + knockback. Drones use the hover
    // velocity set in the controller above; grounded enemies use the
    // gravity-adjusted velocity.
    const Vec2 effVelV = GetEffectiveVelocity();
    position_.y += effVelV.y * deltaTime;

    // Ground collision only for non-drones.
    if (type_ != EnemyType::Drone)
    {
        SDL_FRect bounds = GetBounds();
        if (PixelsSolidForEnemy(terrain, bounds))
        {
            position_.y -= effVelV.y * deltaTime;
            velocity_.y = 0.0f;
        }
    }

    // Fire
    if (dist < aggroRange_ && fireCooldown_ <= 0.0f)
    {
        FireAt(playerPos, pool);
        fireCooldown_ = fireRate_;
    }
}

bool Enemy::LoadTexture(SDL_Renderer* renderer, const std::string& path)
{
#ifdef HAVE_SDL_IMAGE
    if (renderer == nullptr) return false;
    SDL_Texture* loaded = IMG_LoadTexture(renderer, path.c_str());
    if (loaded == nullptr)
    {
        return false;
    }
    if (texture_ != nullptr) SDL_DestroyTexture(texture_);
    texture_ = loaded;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    float w=0,h=0; SDL_GetTextureSize(texture_, &w, &h);
    if (w>0 && h>0)
    {
        // Side-on sheet: 8 columns (walk frames) x 2 rows (dir2 right, dir6 left).
        // Guard against degenerate sheets that would produce zero-size frames.
        int fw = static_cast<int>(w) / frameCount_;
        int ch = static_cast<int>(h) / 2;
        if (fw < 1) fw = 1;
        if (ch < 1) ch = 1;
        frameWidth_ = fw;
        cellH_ = ch;
        // Set render size from texture frame so enemies appear at their
        // intended 48px size (matching pre-refactor behavior).
        size_.x = static_cast<float>(frameWidth_);
        size_.y = static_cast<float>(cellH_);
    }
    else
    {
        frameWidth_ = 32;
        cellH_ = 32;
    }
    return true;
#else
    (void)renderer;(void)path; return false;
#endif
}

void Enemy::FireAt(const Vec2& target, ProjectilePool& pool)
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
    pool.Acquire(cx, cy, dx * speed, dy * speed, dmg, false, ProjectileType::Bullet);
}

SDL_FRect Enemy::ClampSourceRect(float sx, float sy, float sw, float sh, float tw, float th) const
{
    SDL_FRect src{sx, sy, sw, sh};
    if (src.x < 0.0f) src.x = 0.0f;
    if (src.y < 0.0f) src.y = 0.0f;
    if (src.x + src.w > tw) src.w = tw - src.x;
    if (src.y + src.h > th) src.h = th - src.y;
    if (src.w < 1.0f) src.w = 1.0f;
    if (src.h < 1.0f) src.h = 1.0f;
    return src;
}

void Enemy::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    SDL_FRect rect{position_.x - cameraX, position_.y - cameraY, size_.x, size_.y};

#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        float tw = 0.0f, th = 0.0f;
        SDL_GetTextureSize(texture_, &tw, &th);
        SDL_FRect src = ClampSourceRect(
            static_cast<float>(frame_ * frameWidth_),
            static_cast<float>(row_ * cellH_),
            static_cast<float>(frameWidth_),
            static_cast<float>(cellH_),
            tw, th);

        // Single red flash on damage. No alternation parity — the enemy is
        // tinted red for the full flash duration, then returns to normal.
        // Restore the mod after drawing so it does not leak into the boss
        // glow or the health bar that follow.
        const bool redFlash = damageFlash_ > 0.0f;
        if (redFlash)
        {
            SDL_SetTextureColorMod(texture_, 255, 80, 80);
        }
        SDL_RenderTexture(renderer, texture_, &src, &rect);
        if (redFlash)
        {
            SDL_SetTextureColorMod(texture_, 255, 255, 255);
        }
    }
    else
#endif
    {
        // Fallback: solid colored rect. Override with a single red flash on
        // damage so the feedback is visible without a texture.
        const bool redFlash = damageFlash_ > 0.0f;
        if (redFlash)
        {
            SDL_SetRenderDrawColor(renderer, 255, 60, 60, 255);
        }
        else
        {
            switch (type_)
            {
                case EnemyType::Turret: SDL_SetRenderDrawColor(renderer, 180, 80, 80, 255); break;
                case EnemyType::Drone: SDL_SetRenderDrawColor(renderer, 200, 120, 200, 255); break;
                case EnemyType::Soldier: SDL_SetRenderDrawColor(renderer, 200, 100, 60, 255); break;
                case EnemyType::Tank: SDL_SetRenderDrawColor(renderer, 120, 120, 140, 255); break;
                case EnemyType::Boss: SDL_SetRenderDrawColor(renderer, 200, 60, 220, 255); break;
            }
        }
        SDL_RenderFillRect(renderer, &rect);
    }

    // Boss: pulsing outer glow to make it visually distinct.
    if (type_ == EnemyType::Boss)
    {
        Uint64 ticks = SDL_GetTicks();
        float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ticks) * 0.005f);
        int glow = static_cast<int>(6.0f + 4.0f * pulse);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 200, 60, 220, static_cast<Uint8>(80 + 80 * pulse));
        SDL_FRect glowRect{rect.x - glow, rect.y - glow, rect.w + glow * 2, rect.h + glow * 2};
        SDL_RenderFillRect(renderer, &glowRect);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    // Health bar
    float ratio = static_cast<float>(health_) / static_cast<float>(maxHealth_);
    float barH = (type_ == EnemyType::Boss) ? 7.0f : 4.0f;
    float barY = rect.y - (type_ == EnemyType::Boss ? 10.0f : 6.0f);
    SDL_FRect bg{rect.x, barY, rect.w, barH};
    SDL_SetRenderDrawColor(renderer, 40, 40, 40, 255);
    SDL_RenderFillRect(renderer, &bg);
    SDL_FRect fg{rect.x, barY, rect.w * ratio, barH};
    SDL_SetRenderDrawColor(renderer, (type_ == EnemyType::Boss) ? 200 : 220,
                           (type_ == EnemyType::Boss) ? 60 : 60,
                           (type_ == EnemyType::Boss) ? 220 : 60, 255);
    SDL_RenderFillRect(renderer, &fg);
}

void Enemy::TakeDamage(int amount)
{
    health_ -= amount;
    // Single flash, not a strobe. Reset the timer on every hit so rapid
    // damage keeps the enemy red continuously rather than re-triggering a
    // blink cycle.
    damageFlash_ = 0.15f;
    if (health_ <= 0)
    {
        health_ = 0;
        active_ = false;
    }
}
