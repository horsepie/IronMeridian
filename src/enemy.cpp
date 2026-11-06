#include "enemy.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

#include "pixel.h"
#include "decorations.h"


static bool PixelsSolidForEnemy(PixelTerrain& terrain, const SDL_FRect& bounds)
{
    // Settled debris and solid props both count as ground.
    if (PropSolidAt(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f))
    {
        return true;
    }
    return terrain.RectSolid(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f);
}

bool Enemy::OverlapsSolid(PixelTerrain& terrain) const
{
    return PixelsSolidForEnemy(terrain, GetBounds());
}

bool Enemy::HasLineOfSight(PixelTerrain& terrain, const Vec2& target) const
{
    const float x0 = position_.x + size_.x / 2.0f;
    const float y0 = position_.y + size_.y / 2.0f;
    const float dx = target.x - x0;
    const float dy = target.y - y0;
    const float dist = std::sqrt(dx * dx + dy * dy);
    if (dist <= 1.0f) return true;

    // Sample along the ray; map terrain blocks sight (loose debris does not).
    const int steps = static_cast<int>(dist / 4.0f);
    for (int i = 1; i < steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float px = x0 + dx * t;
        const float py = y0 + dy * t;
        if (terrain.RectSolidNonLoose(px, py, 1.0f, 1.0f))
        {
            return false;
        }
    }
    return true;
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
            health_ = maxHealth_ = 250;
            speed_ = 60.0f;
            fireRate_ = 0.5f;
            break;
    }
    hoverY_ = position_.y;
    hoverPhase_ = static_cast<float>(rand()) / RAND_MAX * 6.28f;
}

Enemy::~Enemy()
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr && !sharedTex_) { SDL_DestroyTexture(texture_); texture_ = nullptr; }
    if (whiteTex_ != nullptr) { SDL_DestroyTexture(whiteTex_); whiteTex_ = nullptr; }
    if (hueTex_ != nullptr) { SDL_DestroyTexture(hueTex_); hueTex_ = nullptr; }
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
    if (jumpCooldown_ > 0.0f) jumpCooldown_ -= deltaTime;

    UpdateKnockback(deltaTime);

    const float dx = playerPos.x - position_.x;
    const float dy = playerPos.y - position_.y;
    const float dist = std::sqrt(dx * dx + dy * dy);

    fireCooldown_ -= deltaTime;

    // Turrets are stationary horizontally, but still obey gravity so one
    // spawned in the air falls to the ground instead of floating.
    if (type_ == EnemyType::Turret)
    {
        velocity_.x = 0.0f;
        velocity_.y += 900.0f * deltaTime;
        if (velocity_.y > 500.0f) velocity_.y = 500.0f;
        position_.y += velocity_.y * deltaTime;
        if (PixelsSolidForEnemy(terrain, GetBounds()))
        {
            if (velocity_.y > 0.0f) grounded_ = true;
            position_.y -= velocity_.y * deltaTime;
            velocity_.y = 0.0f;
        }
        else
        {
            grounded_ = false;
        }

        if (dist < aggroRange_ && fireCooldown_ <= 0.0f && HasLineOfSight(terrain, playerPos))
        {
            FireAt(playerPos, pool);
            fireCooldown_ = fireRate_;
        }
        return;
    }

    // Boss: a flying mech. Hovers toward the player (both axes), no gravity.
    if (type_ == EnemyType::Boss)
    {
        float fdx = dx;
        float fdy = dy;
        const float flen = std::sqrt(fdx * fdx + fdy * fdy);
        if (flen > 1.0f) { fdx /= flen; fdy /= flen; }
        velocity_.x = fdx * speed_;
        velocity_.y = fdy * speed_ * 0.6f;

        const Vec2 eff = GetEffectiveVelocity();
        const float levelW = static_cast<float>(terrain.GetPixelWidth());
        const float levelH = static_cast<float>(terrain.GetPixelHeight());

        position_.x += eff.x * deltaTime;
        if (PixelsSolidForEnemy(terrain, GetBounds()))
        {
            position_.x -= eff.x * deltaTime;
            velocity_.x = 0.0f;
        }
        position_.y += eff.y * deltaTime;
        if (PixelsSolidForEnemy(terrain, GetBounds()))
        {
            position_.y -= eff.y * deltaTime;
            velocity_.y = 0.0f;
        }
        position_.x = std::max(0.0f, std::min(position_.x, levelW - size_.x));
        position_.y = std::max(0.0f, std::min(position_.y, levelH - size_.y));

        frameTimer_ += deltaTime;
        if (frameTimer_ > 0.10f)
        {
            frameTimer_ = 0.0f;
            frame_ = (frame_ + 1) % frameCount_;
        }

        if (dist < aggroRange_ && fireCooldown_ <= 0.0f && HasLineOfSight(terrain, playerPos))
        {
            FireAt(playerPos, pool);
            fireCooldown_ = fireRate_;
        }
        return;
    }

    // All other enemies are ground units (drones included for now): always
    // chase the player horizontally.
    if (std::fabs(dx) > 6.0f)
    {
        velocity_.x = (dx > 0.0f ? speed_ : -speed_);
    }
    else
    {
        velocity_.x = 0.0f;
    }

    // Boss: periodically charge (rush) toward the player to close distance and
    // mix up the fight instead of standing still as a bullet sponge.
    if (type_ == EnemyType::Boss)
    {
        if (!bossPhase2_ && health_ * 2 < maxHealth_)
        {
            bossPhase2_ = true;
            fireRate_ = 0.28f;   // enraged: faster attacks
        }
        if (chargeCooldown_ > 0.0f) chargeCooldown_ -= deltaTime;
        if (chargeTimer_ > 0.0f) chargeTimer_ -= deltaTime;
        if (chargeTimer_ <= 0.0f && chargeCooldown_ <= 0.0f &&
            std::fabs(dx) < 420.0f && std::fabs(dx) > 40.0f)
        {
            chargeTimer_ = 0.35f;
            chargeCooldown_ = 2.6f;
        }
        if (chargeTimer_ > 0.0f)
        {
            velocity_.x = (dx > 0.0f ? 1.0f : -1.0f) * speed_ * 4.0f;
        }
    }

    // Gravity applies to every ground unit.
    velocity_.y += 900.0f * deltaTime;
    if (velocity_.y > 500.0f) velocity_.y = 500.0f;

    // Horizontal integration + terrain collision.
    const Vec2 effVelH = GetEffectiveVelocity();
    position_.x += effVelH.x * deltaTime;

    SDL_FRect ebounds = GetBounds();
    if (PixelsSolidForEnemy(terrain, ebounds))
    {
        // Only a strong knockback impulse carves; walking speed does not.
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

        // Don't grind into walls: step up a small ledge, or hop over it.
        if (grounded_)
        {
            const float step = 6.0f;
            const SDL_FRect lifted{position_.x + effVelH.x * deltaTime,
                                   position_.y - step, size_.x, size_.y};
            if (!PixelsSolidForEnemy(terrain, lifted))
            {
                position_.y -= step;
                position_.x += effVelH.x * deltaTime;
            }
            else if (jumpCooldown_ <= 0.0f)
            {
                velocity_.y = -jumpSpeed_;
                jumpCooldown_ = 0.5f;
                grounded_ = false;
            }
        }
    }

    // Jump toward a player who is above us.
    if (grounded_ && jumpCooldown_ <= 0.0f && playerPos.y < position_.y - 8.0f &&
        std::fabs(dx) < 220.0f)
    {
        velocity_.y = -jumpSpeed_;
        jumpCooldown_ = 0.6f;
        grounded_ = false;
    }

    // Side-view animation: flip row based on movement direction.
    if (velocity_.x > 0.0f) row_ = 1;
    else if (velocity_.x < 0.0f) row_ = 0;

    // Animation loops at all times (it is the propulsion cycle).
    frameTimer_ += deltaTime;
    if (frameTimer_ > 0.10f)
    {
        frameTimer_ = 0.0f;
        frame_ = (frame_ + 1) % frameCount_;
    }

    // Vertical integration + ground collision. Enemies hover a little above
    // the surface (they are suspended), so test a bounds shifted down by the
    // hover height and stop there.
    const Vec2 effVelV = GetEffectiveVelocity();
    position_.y += effVelV.y * deltaTime;

    SDL_FRect bounds = GetBounds();
    const float kHover = 14.0f;
    SDL_FRect hoverBounds{bounds.x, bounds.y + kHover, bounds.w, bounds.h};
    if (PixelsSolidForEnemy(terrain, hoverBounds))
    {
        if (effVelV.y > 0.0f) grounded_ = true;
        position_.y -= effVelV.y * deltaTime;
        velocity_.y = 0.0f;
    }
    else
    {
        grounded_ = false;
    }

    // Fire only with range and clear line of sight (never into a wall).
    if (dist < aggroRange_ && fireCooldown_ <= 0.0f && HasLineOfSight(terrain, playerPos))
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
        if (singleSprite_)
        {
            // One static 128px pose, downscaled so each texel is 2px on screen.
            frameWidth_ = static_cast<int>(w);
            cellH_ = static_cast<int>(h);
            float target = (type_ == EnemyType::Boss) ? 48.0f : 40.0f;
            const float sc = target / static_cast<float>(std::max(frameWidth_, cellH_));
            size_.x = static_cast<float>(frameWidth_) * sc;
            size_.y = static_cast<float>(cellH_) * sc;
            renderScale_ = (type_ == EnemyType::Boss) ? 2.0f : 1.0f;

            // Downscale to half the on-screen size → 2px texels at the same scale.
            const int hw = std::max(1, static_cast<int>(size_.x * renderScale_ * 0.5f));
            const int hh = std::max(1, static_cast<int>(size_.y * renderScale_ * 0.5f));
            SDL_Texture* half = MakeHalfResSheet(renderer, texture_, 1, 1, hw, hh);
            if (half != texture_)
            {
                SDL_DestroyTexture(texture_);
                texture_ = half;
                SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
            }
            frameWidth_ = hw;
            cellH_ = hh;
        }
        else
        {
            // Side-on sheet: 8 columns (walk frames) x 2 rows (dir2 right, dir6 left).
            int fw = static_cast<int>(w) / frameCount_;
            int ch = static_cast<int>(h) / 2;
            if (fw < 1) fw = 1;
            if (ch < 1) ch = 1;
            frameWidth_ = fw;
            cellH_ = ch;
            size_.x = static_cast<float>(fw);
            size_.y = static_cast<float>(ch);
            renderScale_ = (type_ == EnemyType::Boss) ? 2.0f : 1.0f;

            if (type_ != EnemyType::Boss)
            {
                // Repack into a half-display-size sheet: 2px texels at 1x size.
                const int halfW = std::max(1, static_cast<int>(size_.x * 0.5f));
                const int halfH = std::max(1, static_cast<int>(size_.y * 0.5f));
                SDL_Texture* half = MakeHalfResSheet(renderer, texture_, frameCount_, 2, halfW, halfH);
                if (half != texture_)
                {
                    SDL_DestroyTexture(texture_);
                    texture_ = half;
                    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
                }
                frameWidth_ = halfW;
                cellH_ = halfH;
            }
        }

        // White silhouette for the one-frame damage flash.
        if (whiteTex_ != nullptr) { SDL_DestroyTexture(whiteTex_); whiteTex_ = nullptr; }
        whiteTex_ = MakeWhiteSilhouette(renderer, texture_);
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

void Enemy::SetHueShift(SDL_Renderer* renderer, float hueOffset, float valueScale)
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ == nullptr) return;
    if (hueTex_ != nullptr) { SDL_DestroyTexture(hueTex_); hueTex_ = nullptr; }
    hueTex_ = MakeHueShifted(renderer, texture_, hueOffset, valueScale);
#else
    (void)renderer; (void)hueOffset; (void)valueScale;
#endif
}

void Enemy::SetAnimation(SDL_Renderer* renderer, SDL_Texture* sheet, int frameCount,
                         int frameW, int frameH, float targetW, float targetH)
{
#ifdef HAVE_SDL_IMAGE
    if (sheet == nullptr) return;
    texture_ = sheet;
    sharedTex_ = true;
    singleSprite_ = false;
    singleRow_ = true;
    frameCount_ = frameCount > 0 ? frameCount : 1;
    frameWidth_ = frameW;
    cellH_ = frameH;
    size_.x = targetW > 0.0f ? targetW : static_cast<float>(frameW) * 2.0f;
    size_.y = targetH > 0.0f ? targetH : static_cast<float>(frameH) * 2.0f;
    renderScale_ = 1.0f;
    if (whiteTex_ != nullptr) { SDL_DestroyTexture(whiteTex_); whiteTex_ = nullptr; }
    whiteTex_ = MakeWhiteSilhouette(renderer, texture_);
#else
    (void)renderer; (void)sheet; (void)frameCount; (void)frameW; (void)frameH; (void)targetW; (void)targetH;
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
    fired_ = true;

    float speed = 260.0f;
    int dmg = 10;
    if (type_ == EnemyType::Tank) { speed = 320.0f; dmg = 15; }
    if (type_ == EnemyType::Boss) { speed = 300.0f; dmg = 20; }

    // Spawn the projectile just outside the collider so it never starts
    // inside terrain (which would carve a hole and drop debris on us).
    const float muzzle = std::max(size_.x, size_.y) * 0.5f + 4.0f;

    if (type_ == EnemyType::Boss)
    {
        // Boss fires a 3-round spread so it pressures the player instead of
        // being a slow single-shot sponge.
        const float base = std::atan2(dy, dx);
        const float offsets[3] = {-0.20f, 0.0f, 0.20f};
        for (float off : offsets)
        {
            const float a = base + off;
            pool.Acquire(cx + std::cos(a) * muzzle, cy + std::sin(a) * muzzle,
                         std::cos(a) * speed, std::sin(a) * speed, dmg, false,
                         ProjectileType::Bullet);
        }
        // Phase 2: enraged radial burst in addition to the aimed spread.
        if (bossPhase2_)
        {
            for (int k = 0; k < 8; ++k)
            {
                const float a = k * 0.785398f;
                pool.Acquire(cx + std::cos(a) * muzzle, cy + std::sin(a) * muzzle,
                             std::cos(a) * speed, std::sin(a) * speed, dmg, false,
                             ProjectileType::Bullet);
            }
        }
        return;
    }

    pool.Acquire(cx + dx * muzzle, cy + dy * muzzle,
                 dx * speed, dy * speed, dmg, false, ProjectileType::Bullet);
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
    const float rw = EvenSize(size_.x) * renderScale_;
    const float rh = EvenSize(size_.y) * renderScale_;
    SDL_FRect rect{Snap2(position_.x - cameraX - (rw - size_.x) * 0.5f),
                   Snap2(position_.y - cameraY + size_.y - rh),
                   rw, rh};

#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        float tw = 0.0f, th = 0.0f;
        SDL_GetTextureSize(texture_, &tw, &th);
        const int srcRow = (singleSprite_ || singleRow_) ? 0 : row_;
        SDL_FRect src = ClampSourceRect(
            static_cast<float>(frame_ * frameWidth_),
            static_cast<float>(srcRow * cellH_),
            static_cast<float>(frameWidth_),
            static_cast<float>(cellH_),
            tw, th);

        SDL_Texture* drawTex = (hueTex_ != nullptr) ? hueTex_ : texture_;
        SDL_FlipMode flip = SDL_FLIP_NONE;
        if (singleSprite_ || singleRow_)
        {
            // Flip to face travel direction.
            if (velocity_.x < -1.0f) flip = SDL_FLIP_HORIZONTAL;
        }
        // Honour alpha so transparent margins don't paint over the terrain.
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderTextureRotated(renderer, drawTex, &src, &rect, 0.0f, nullptr, flip);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    else
#endif
    {
        // Fallback: solid colored rect. Override with a single white flash on
        // damage so the feedback is visible without a texture.
        const bool whiteFlash = damageFlash_ > 0.0f;
        if (whiteFlash)
        {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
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

    // Boss: flames licking up over the sprite itself, with smoke rising above.
    if (type_ == EnemyType::Boss)
    {
        const float t = static_cast<float>(SDL_GetTicks()) / 1000.0f;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
        auto flameColumn = [&](float fx, float baseY, float seed) {
            const float h = 10.0f + 6.0f * std::sin(t * 9.0f + seed)
                              + 3.0f * std::sin(t * 17.0f + seed * 1.7f);
            for (float fy = 0.0f; fy < h; fy += 2.0f)
            {
                const unsigned int n = static_cast<unsigned int>(fx * 7 + fy * 13 + seed * 100);
                if ((n % 7) == 0) continue;
                const float fr = h > 0.0f ? fy / h : 0.0f;
                Uint8 cr, cg, cb;
                if (fr < 0.4f) { cr = 232; cg = 38; cb = 42; }
                else if (fr < 0.75f) { cr = 255; cg = 122; cb = 0; }
                else { cr = 255; cg = 210; cb = 63; }
                SDL_SetRenderDrawColor(renderer, cr, cg, cb, 200);
                SDL_FRect cell{Snap2(fx), Snap2(baseY - fy), 2.0f, 2.0f};
                SDL_RenderFillRect(renderer, &cell);
            }
        };
        // Flames rise from the boss's feet, over the lower body of the sprite.
        for (float fx = rect.x + 2.0f; fx < rect.x + rect.w - 2.0f; fx += 4.0f)
        {
            flameColumn(fx, rect.y + rect.h, fx * 0.3f);
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        // Smoke drifting up from the head.
        for (int s = 0; s < 5; ++s)
        {
            const float rise = 6.0f + s * 7.0f + 3.0f * std::sin(t * 2.5f + s);
            const unsigned int sn = static_cast<unsigned int>(s * 53 + 11);
            const float px = rect.x + rect.w * (0.2f + 0.15f * s) + (sn % 5) - 2;
            const Uint8 g = static_cast<Uint8>(45 + (sn % 25));
            SDL_SetRenderDrawColor(renderer, g, g, g + 6, 110);
            SDL_FRect puff{Snap2(px), Snap2(rect.y - rise), 4.0f, 4.0f};
            SDL_RenderFillRect(renderer, &puff);
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
}

void Enemy::RenderFlash(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
#ifdef HAVE_SDL_IMAGE
    if (whiteTex_ == nullptr) return;
    const float rw = EvenSize(size_.x) * renderScale_;
    const float rh = EvenSize(size_.y) * renderScale_;
    const SDL_FRect rect{Snap2(position_.x - cameraX - (rw - size_.x) * 0.5f),
                         Snap2(position_.y - cameraY + size_.y - rh), rw, rh};
    const SDL_FRect src{static_cast<float>(frame_ * frameWidth_), 0.0f,
                        static_cast<float>(frameWidth_), static_cast<float>(cellH_)};
    const SDL_FlipMode flip = ((singleSprite_ || singleRow_) && velocity_.x < -1.0f) ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderTextureRotated(renderer, whiteTex_, &src, &rect, 0.0f, nullptr, flip);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
#else
    (void)renderer; (void)cameraX; (void)cameraY;
#endif
}

void Enemy::RenderHealthBar(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    if (!active_) return;

    const SDL_FRect rect{Snap2(position_.x - cameraX), Snap2(position_.y - cameraY),
                         EvenSize(size_.x), EvenSize(size_.y)};
    const float ratio = GetHealthRatio();
    const float barH = (type_ == EnemyType::Boss) ? 7.0f : 4.0f;
    const float barY = rect.y - (type_ == EnemyType::Boss ? 10.0f : 6.0f);

    // 1px dark border around the trough so the bar reads over any background.
    SDL_FRect border{rect.x - 1.0f, barY - 1.0f, rect.w + 2.0f, barH + 2.0f};
    SDL_SetRenderDrawColor(renderer, 10, 12, 18, 255);
    SDL_RenderFillRect(renderer, &border);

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
