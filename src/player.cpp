#include "player.h"
#include "decorations.h"

#include <SDL3/SDL.h>
#include <cmath>

#include "pixel.h"

namespace {
    constexpr float kHooverRadius = 120.0f;
    constexpr float kHooverRate = 100.0f;
    constexpr float kFuelPerPixel = 2.0f;           // 50 pixels = full base bar
    constexpr float kOverchargeDuration = 10.0f;

    // One-shot white damage flash timer (file scope so Player's size is stable).
    float g_hitFlash = 0.0f;
    constexpr float kOverchargeMultiplier = 2.0f;   // 100 -> 200
    constexpr float kOverchargeCooldown = 5.0f;
}

Player::Player(float x, float y, int screenWidth, int screenHeight)
    : screenWidth_(screenWidth), screenHeight_(screenHeight)
{
    position_.x = x;
    position_.y = y;
    size_.x = 28.0f;
    size_.y = 36.0f;
    // Fallback collider (no texture): a little narrower/shorter than the
    // sprite so the feet rest on the ground without clipping.
    colliderW_ = 20.0f;
    colliderH_ = 32.0f;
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
    if (whiteTex_ != nullptr)
    {
        SDL_DestroyTexture(whiteTex_);
        whiteTex_ = nullptr;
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
        // The texture is a horizontal strip of frameCount_ frames. Size the
        // player from a single frame, not the whole sheet.
        frameWidth_ = static_cast<int>(w) / frameCount_;
        frameHeight_ = static_cast<int>(h);
        // Cap the rendered sprite to ~1.5x2 tiles so it fits the level scale.
        constexpr float kMaxW = 48.0f;
        constexpr float kMaxH = 64.0f;
        float scale = 1.0f;
        if (frameWidth_ > kMaxW) scale = kMaxW / static_cast<float>(frameWidth_);
        if (frameHeight_ * scale > kMaxH) scale = kMaxH / static_cast<float>(frameHeight_);
        size_.x = static_cast<float>(frameWidth_) * scale;
        size_.y = static_cast<float>(frameHeight_) * scale;
        // Collider tracks the sprite: narrow and slightly shorter than the
        // sprite so the feet rest on the ground. Bottom-aligned in Update.
        colliderW_ = size_.x * 0.65f;
        colliderH_ = size_.y * 0.90f;

        // Repack into a half-display-size sheet: same on-screen size, chunky
        // 2x2 texels, integer frame widths (no drift).
        const int halfW = std::max(1, static_cast<int>(size_.x * 0.5f));
        const int halfH = std::max(1, static_cast<int>(size_.y * 0.5f));
        SDL_Texture* half = MakeHalfResSheet(renderer, texture_, frameCount_, 1, halfW, halfH);
        if (half != texture_)
        {
            SDL_DestroyTexture(texture_);
            texture_ = half;
            SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
        }
        frameWidth_ = halfW;
        frameHeight_ = halfH;

        // White silhouette for the one-frame damage flash.
        if (whiteTex_ != nullptr) { SDL_DestroyTexture(whiteTex_); whiteTex_ = nullptr; }
        whiteTex_ = MakeWhiteSilhouette(renderer, texture_);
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
    // Settled debris (loose_) and solid props both count as ground; map terrain
    // always blocks.
    if (PropSolidAt(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f))
    {
        return true;
    }
    return terrain.RectSolid(bounds.x + 2.0f, bounds.y + 2.0f, bounds.w - 4.0f, bounds.h - 4.0f);
}

bool Player::OverlapsSolid(PixelTerrain& terrain) const
{
    // Collider is bottom-aligned to the sprite (matches Update).
    const SDL_FRect cb{position_.x + (size_.x - colliderW_) / 2.0f,
                       position_.y + size_.y - colliderH_,
                       colliderW_, colliderH_};
    return PixelsSolid(terrain, cb);
}

void Player::ChangeState(PlayerState newState)
{
    if (state_ == newState) return;
    state_ = newState;
}

void Player::HandleInput(const PlayerInput& input, float deltaTime)
{
    lastInput_ = input;
    aimX_ = input.aimX;
    aimY_ = input.aimY;

    // Discrete jump trigger.
    if (input.jump && grounded_)
    {
        velocity_.y = -jumpSpeed_;
        grounded_ = false;
        jumpPending_ = true;
    }

    // Hoover is stubbed out for now: it no longer vacuums debris or refuels,
    // so the hoover-fed boost/overcharge power path is disabled.
    hooverMode_ = false;

    // Previously these were hard-coded to 0.016s per frame, which made dash and fire rate run
    // 2.4x faster on a 144 Hz display than on 60 Hz.
    dashCooldown_  -= deltaTime;
    shootCooldown_ -= deltaTime;
    if (dashCooldown_  < 0.0f) dashCooldown_  = 0.0f;
    if (shootCooldown_ < 0.0f) shootCooldown_ = 0.0f;

    // Dash trigger (needs more than half the shared boost meter; drains it).
    if (input.dash && dashCooldown_ <= 0.0f && dashTimer_ <= 0.0f && fuel_ > 50.0f)
    {
        float inputX = lastInput_.moveX;
        float dir = (inputX != 0.0f) ? inputX : ((aimX_ > position_.x) ? 1.0f : -1.0f);
        dashTimer_ = 0.12f;
        dashCooldown_ = 0.7f;
        dashHitWall_ = false;
        fuel_ = 0.0f;
        velocity_.x = dir * maxSpeed_ * 2.4f;
        velocity_.y = 0.0f;
    }
}

void Player::UpdateIdle(float deltaTime)
{
    ApplyHorizontalMovement(lastInput_.moveX, deltaTime);
}

void Player::UpdateRun(float deltaTime)
{
    ApplyHorizontalMovement(lastInput_.moveX, deltaTime);
}

void Player::UpdateJump(float deltaTime)
{
    ApplyHorizontalMovement(lastInput_.moveX, deltaTime);
}

void Player::UpdateFall(float deltaTime)
{
    ApplyHorizontalMovement(lastInput_.moveX, deltaTime);
}

void Player::UpdateHover(float deltaTime)
{
    // Fuel consumption moved to Update() where `hovering` is computed, so the
    // first frame of each hover is no longer free and the last frame is no
    // longer paid. State handler keeps the horizontal-movement call.
    ApplyHorizontalMovement(lastInput_.moveX, deltaTime);
}

void Player::UpdateDash(float deltaTime)
{
    if (dashTimer_ > 0.0f)
    {
        dashTimer_ -= deltaTime;
    }
}

void Player::SetHooverMode(bool on)
{
    hooverMode_ = on;
    if (!on) hooverAccum_ = 0.0f;
}

void Player::UpdateOvercharge(float deltaTime)
{
    // Overcharge / boost-to-power is disabled for now (it was fed by hoovering,
    // which is stubbed out). Basic hover boost and ground fuel regen still work.
    (void)deltaTime;
    return;

    if (overchargeCooldown_ > 0.0f)
    {
        overchargeCooldown_ -= deltaTime;
        if (overchargeCooldown_ < 0.0f) overchargeCooldown_ = 0.0f;
    }

    if (overchargeTimer_ > 0.0f)
    {
        overchargeTimer_ -= deltaTime;
        if (overchargeTimer_ <= 0.0f)
        {
            // Overcharge ended: revert maxFuel_ and clamp fuel down to it.
            // Whatever you built above 100 while overcharged is lost — the
            // temporary cap is the reward, not permanent fuel.
            overchargeTimer_ = 0.0f;
            maxFuel_ = 100.0f;
            // Clamp to the same 2x hard cap used by hoover / ground regen, not
            // to maxFuel_. This preserves overflow fuel that accumulated
            // during overcharge, so boost time actually scales with it: 200
            // fuel = 5s hover vs 100 fuel = 2.5s. Previously any amount above
            // 100 was silently discarded here, making the overflow UI
            // cosmetic on overcharge end.
            const float hardCap = maxFuel_ * 2.0f;
            if (fuel_ > hardCap) fuel_ = hardCap;
            overchargeCooldown_ = kOverchargeCooldown;
        }
    }

    // Trigger overcharge when fuel fills while off cooldown. maxFuel_ rises,
    // but current fuel is not topped up — you keep earning toward the new cap.
    if (overchargeTimer_ <= 0.0f &&
        overchargeCooldown_ <= 0.0f &&
        fuel_ >= maxFuel_)
    {
        overchargeTimer_ = kOverchargeDuration;
        maxFuel_ = 100.0f * kOverchargeMultiplier;
    }
}

void Player::UpdateHoover(float deltaTime, PixelTerrain& terrain,
                          std::vector<PixelTerrain::DebrisSpawn>& outHoovered)
{
    if (!hooverMode_)
    {
        hooverAccum_ = 0.0f;
        return;
    }

    hooverAccum_ += kHooverRate * deltaTime;
    // Cap accumulation to prevent burst-sucking after a lag spike. Without
    // this, a 0.3s stall queues 30 pixels of suction that fire in one tick
    // the moment the game catches up.
    constexpr float kMaxAccum = kHooverRate * 0.25f;
    if (hooverAccum_ > kMaxAccum) hooverAccum_ = kMaxAccum;

    const int want = static_cast<int>(hooverAccum_);
    if (want <= 0) return;

    // Bias the suction origin 15px above the player's geometric centre. Player
    // is ~93x131; centre is 65px above feet, so ground pixels at the player's
    // feet sit at the edge of a 120px radius. 15px upward bias widens ground
    // coverage to ~69px below the feet without affecting horizontal reach.
    const float pcx = position_.x + size_.x / 2.0f;
    const float pcy = position_.y + size_.y / 2.0f - 15.0f;

    const int sucked = terrain.SuckLooseInRadius(pcx, pcy, kHooverRadius, want, outHoovered);

    if (sucked <= 0)
    {
        // Nothing in range: reset so we don't burst when debris comes into
        // reach after a gap.
        hooverAccum_ = 0.0f;
        return;
    }

    hooverAccum_ -= static_cast<float>(sucked);
    if (hooverAccum_ < 0.0f) hooverAccum_ = 0.0f;

    // Add to fuel, capped at 2x maxFuel_. Sucking still clears debris even at
    // cap (the player may want to tidy the level); fuel just doesn't increase.
    fuel_ += static_cast<float>(sucked) * kFuelPerPixel;
    const float hardCap = maxFuel_ * 2.0f;
    if (fuel_ > hardCap) fuel_ = hardCap;
}

void Player::ApplyHorizontalMovement(float inputX, float deltaTime)
{
    // without this, holding a movement key immediately clamps velocity.x back to maxSpeed
    // on the frame the dash fires, nullifying the dash entirely.
    if (dashTimer_ > 0.0f)
    {
        return;
    }

    float targetSpeed = inputX * maxSpeed_;

    const float dt = deltaTime;
    if (inputX != 0.0f)
    {
        velocity_.x += (targetSpeed > velocity_.x ? accel_ : -accel_) * dt;
        if ((targetSpeed > 0 && velocity_.x > targetSpeed) ||
            (targetSpeed < 0 && velocity_.x < targetSpeed))
        {
            velocity_.x = targetSpeed;
        }
    }
    else
    {
        if (velocity_.x > 0)
        {
            velocity_.x -= friction_ * dt;
            if (velocity_.x < 0) velocity_.x = 0;
        }
        else if (velocity_.x < 0)
        {
            velocity_.x += friction_ * dt;
            if (velocity_.x > 0) velocity_.x = 0;
        }
    }
}

void Player::Update(float deltaTime, PixelTerrain& terrain, std::vector<Projectile>& projectiles,
                    std::vector<TerrainCarve>& pendingCarves)
{
    (void)projectiles;
    if (health_ <= 0)
    {
        ChangeState(PlayerState::Dead);
        return;
    }

    // State-specific physics.
    switch (state_)
    {
        case PlayerState::Idle:   UpdateIdle(deltaTime); break;
        case PlayerState::Run:    UpdateRun(deltaTime); break;
        case PlayerState::Jump:   UpdateJump(deltaTime); break;
        case PlayerState::Fall:   UpdateFall(deltaTime); break;
        case PlayerState::Hover:  UpdateHover(deltaTime); break;
        case PlayerState::Dash:   UpdateDash(deltaTime); break;
        case PlayerState::Dead:   break;
    }

    // Overcharge tick (may raise/lower maxFuel_).
    UpdateOvercharge(deltaTime);

    // Horizontal movement integration with momentum, including knockback.
    UpdateKnockback(deltaTime);
    const float effX = velocity_.x + knockbackVel_.x;
    position_.x += effX * deltaTime;

    SDL_FRect cbounds{position_.x + (size_.x - colliderW_) / 2.0f,
                    position_.y + size_.y - colliderH_,
                    colliderW_, colliderH_};
    if (PixelsSolid(terrain, cbounds))
    {
        if (dashTimer_ > 0.0f) dashHitWall_ = true;
        // Auto step-up: when grounded and blocked horizontally, try lifting the
        // collider a little (1px at a time, up to kStepHeight) so small debris
        // piles and single-pixel lips can be walked over without jumping. If a
        // raised position is clear, keep the horizontal move and the lift.
        bool stepped = false;
        if (grounded_)
        {
            constexpr float kStepHeight = 8.0f;
            const float baseX = position_.x + (size_.x - colliderW_) / 2.0f;
            const float baseY = position_.y + size_.y - colliderH_;
            for (float s = 1.0f; s <= kStepHeight; s += 1.0f)
            {
                SDL_FRect test{baseX, baseY - s, colliderW_, colliderH_};
                if (!PixelsSolid(terrain, test))
                {
                    position_.y -= s;
                    stepped = true;
                    break;
                }
            }
        }

        if (!stepped)
        {
            const int impactPower = static_cast<int>(std::abs(effX) / 100.0f);
            if (impactPower >= 3)
            {
                TerrainCarve tc{};
                tc.cx = static_cast<int>(position_.x + size_.x / 2.0f);
                tc.cy = static_cast<int>(position_.y + size_.y / 2.0f);
                tc.radius = 6;
                tc.power = impactPower;
                pendingCarves.push_back(tc);
            }

            position_.x -= effX * deltaTime;
            velocity_.x = 0.0f;
        }
    }

    // Vertical
    bool hovering = false;
    if (!grounded_ && lastInput_.jump && fuel_ > 0.0f)
    {
        hovering = true;
    }

    // Consume fuel on the same frame the hover decision is made. Previously
    // this happened in UpdateHover (state-specific, one frame behind), so the
    // first frame of every hover was free.
    if (hovering)
    {
        fuel_ -= 40.0f * deltaTime;
        if (fuel_ < 0.0f) fuel_ = 0.0f;
    }

    // Hover thrust: pull velocity.y toward a sustained rise speed.
    // Rising faster than target (e.g. fresh from a jump impulse): let
    // normal gravity decay the excess. Rising at target or below (falling
    // or rising slowly): apply strong upward thrust.
    //
    // Previously the game used "reduced gravity" (hoverGravity_ = 220),
    // which only slows the descent — the player still accelerates down
    // after a brief apex. This version actively rises while fuel remains.
    constexpr float kHoverTargetSpeed = -300.0f;   // negative = upward
    constexpr float kHoverThrust      = 3200.0f;   // upward accel
    if (hovering)
    {
        if (velocity_.y > kHoverTargetSpeed)
        {
            velocity_.y -= kHoverThrust * deltaTime;
            if (velocity_.y < kHoverTargetSpeed) velocity_.y = kHoverTargetSpeed;
        }
        else
        {
            velocity_.y += gravity_ * deltaTime;
            if (velocity_.y > kHoverTargetSpeed) velocity_.y = kHoverTargetSpeed;
        }
    }
    else
    {
        velocity_.y += gravity_ * deltaTime;
        if (velocity_.y > 600.0f) velocity_.y = 600.0f;
    }

    const float effY = velocity_.y + knockbackVel_.y;
    position_.y += effY * deltaTime;
    SDL_FRect cbounds2{position_.x + (size_.x - colliderW_) / 2.0f,
                       position_.y + size_.y - colliderH_,
                       colliderW_, colliderH_};
    if (PixelsSolid(terrain, cbounds2))
    {
        if (velocity_.y > 0.0f)
        {
            grounded_ = true;
        }
        position_.y -= effY * deltaTime;
        velocity_.y = 0.0f;
        // Same reasoning as X: don't zero knockbackVel_.y.
    }
    else
    {
        grounded_ = false;
    }

    // Ground regen fills only up to the base capacity (100). The overflow
    // zone (fuel > 100) can only be filled by hoovering debris, so waiting
    // around cannot push the bar past 100%. The check is "fill only" — it
    // never clamps fuel *down*, so hoover-earned overflow is preserved when
    // the player lands and stands still.
    // Shared boost meter: refills over time; flash when it tops out.
    if (fuelFlash_ > 0.0f) fuelFlash_ -= deltaTime;
    if (grounded_ && fuel_ < 100.0f)
    {
        fuel_ += 60.0f * deltaTime;
        if (fuel_ >= 100.0f)
        {
            fuel_ = 100.0f;
            fuelFlash_ = 0.6f;
        }
    }

    // World bounds
    if (position_.x < 0) position_.x = 0;
    if (position_.y < 0) position_.y = 0;

    // State machine transition (priority: Dead, Dash, Hover, Jump/Fall, Run/Idle)
    if (dashTimer_ > 0.0f)
    {
        ChangeState(PlayerState::Dash);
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
        if (frameTimer_ > 0.10f)
        {
            frameTimer_ = 0.0f;
            frame_ = (frame_ + 1) % frameCount_;
            // Footstep triggers at the two widest-stance frames of the walk
            // cycle. Using quarters of the cycle works for any frame count
            // (12-frame cycle -> frames 3 and 9; 8-frame -> frames 2 and 6).
            if (grounded_ && std::fabs(velocity_.x) > 10.0f)
            {
                const int footstepA = frameCount_ / 4;
                const int footstepB = (frameCount_ * 3) / 4;
                if (frame_ == footstepA || frame_ == footstepB)
                {
                    footstepPending_ = true;
                }
            }
        }
    }
    else
    {
        frame_ = 0;
        frameTimer_ = 0.0f;
    }

    // Track facing direction. Prefer input direction when present (so pushing
    // against a wall keeps the correct facing even when velocity is 0); fall
    // back to velocity for momentum-driven movement. Retain last facing when
    // neither is active — previously the sprite snapped to face right
    // whenever velocity.x reached 0.
    if (lastInput_.moveX < -0.1f) facingLeft_ = true;
    else if (lastInput_.moveX > 0.1f) facingLeft_ = false;
    else if (velocity_.x < -10.0f) facingLeft_ = true;
    else if (velocity_.x > 10.0f) facingLeft_ = false;

    // Invuln
    if (invuln_ > 0.0f)
    {
        invuln_ -= deltaTime;
    }
    if (g_hitFlash > 0.0f)
    {
        g_hitFlash -= deltaTime;
        if (g_hitFlash < 0.0f) g_hitFlash = 0.0f;
    }

    // Dash timer friction override handled in handle input

    // Shooting
    // We need shoot state; stored? We'll handle via separate method? For simplicity, auto-fire if mouse held? 
    // We'll implement in Game by calling Fire methods when clicked. Here cooldowns only.
}

void Player::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    SDL_FRect rect{Snap2(position_.x - cameraX), Snap2(position_.y - cameraY),
                   EvenSize(size_.x), EvenSize(size_.y)};

    // Dashed laser sight from the head to the raycast endpoint (set by Game).
    // Drawn before the sprite so it sits behind the player.
    {
        const Vec2 head = GetHeadPos();
        const float hx = head.x;
        const float hy = head.y;
        float dx = aimX_ - hx;
        float dy = aimY_ - hy;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 0.5f)
        {
            dx /= len;
            dy /= len;

            // Endpoint: raycast hit if valid, otherwise a short fallback.
            float maxLen = 200.0f;
            if (laserValid_)
            {
                const float ex = laserEndX_ - hx;
                const float ey = laserEndY_ - hy;
                maxLen = std::sqrt(ex * ex + ey * ey);
            }

            const float sx = hx - cameraX;
            const float sy = hy - cameraY;

            // 2x2 blocks on the pixel grid: 2px dash, 2px gap.
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 255, 90, 90, 200);
            for (float d = 0.0f; d < maxLen; d += 2.0f)
            {
                if ((static_cast<int>(d / 2.0f) & 1) != 0) continue;
                SDL_FRect blk{Snap2(sx + dx * d), Snap2(sy + dy * d), 2.0f, 2.0f};
                SDL_RenderFillRect(renderer, &blk);
            }

            // Bright 2x2 tip at the impact point.
            SDL_SetRenderDrawColor(renderer, 255, 200, 200, 255);
            SDL_FRect tip{Snap2(sx + dx * maxLen), Snap2(sy + dy * maxLen), 2.0f, 2.0f};
            SDL_RenderFillRect(renderer, &tip);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        }
    }

#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        // Flash red during invulnerability. SDL_SetTextureColorMod multiplies
        // the sprite in-place, so the player stays fully visible (position
        // readable) while clearly reacting to damage. Restore the mod after
        // drawing so it does not leak into subsequent draws of this texture.
        SDL_FRect src{static_cast<float>(frame_ * frameWidth_), 0.0f,
                     static_cast<float>(frameWidth_), static_cast<float>(frameHeight_)};
        SDL_FlipMode flip = facingLeft_ ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
        // Honour alpha so transparent margins don't paint over the terrain.
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderTextureRotated(renderer, texture_, &src, &rect, 0.0, nullptr, flip);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    else
#endif
    {
        // Fallback path (no texture loaded): same flash pattern, but the
        // rectangle is drawn red instead of hidden. Matches the textured
        // path's tint-visibility tradeoff.
        if (invuln_ > 0.0f && static_cast<int>(invuln_ * 20.0f) % 2 == 0)
        {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer, 60, 180, 220, 255);
        }
        SDL_RenderFillRect(renderer, &rect);
    }

    // Hoover / overcharge aura.
    if (hooverMode_ || overchargeTimer_ > 0.0f)
    {
        const Uint64 ticks = SDL_GetTicks();
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ticks) * 0.008f);
        const Uint8 alpha = static_cast<Uint8>(80 + 60 * pulse);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        if (overchargeTimer_ > 0.0f)
        {
            // Overcharge pulse: magenta.
            SDL_SetRenderDrawColor(renderer, 220, 100, 255, alpha);
        }
        else if (fuel_ >= maxFuel_ * 2.0f)
        {
            // Hoover with fuel at the hard cap: amber, "you're wasting fuel".
            SDL_SetRenderDrawColor(renderer, 255, 190, 80, alpha);
        }
        else
        {
            // Hoover, fuel has room: cyan.
            SDL_SetRenderDrawColor(renderer, 100, 200, 255, alpha);
        }
        SDL_FRect aura{rect.x - 8, rect.y - 8, rect.w + 16, rect.h + 16};
        SDL_RenderRect(renderer, &aura);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
}

void Player::RenderFlash(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
#ifdef HAVE_SDL_IMAGE
    if (whiteTex_ == nullptr) return;
    const SDL_FRect rect{Snap2(position_.x - cameraX), Snap2(position_.y - cameraY),
                         EvenSize(size_.x), EvenSize(size_.y)};
    const SDL_FRect src{static_cast<float>(frame_ * frameWidth_), 0.0f,
                        static_cast<float>(frameWidth_), static_cast<float>(frameHeight_)};
    const SDL_FlipMode flip = facingLeft_ ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderTextureRotated(renderer, whiteTex_, &src, &rect, 0.0f, nullptr, flip);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
#else
    (void)renderer; (void)cameraX; (void)cameraY;
#endif
}

void Player::RenderGhost(SDL_Renderer* renderer, float cameraX, float cameraY,
                         float worldX, float worldY, int frame, bool facingLeft,
                         float alpha) const
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ == nullptr || alpha <= 0.0f) return;
    const SDL_FRect rect{Snap2(worldX - cameraX), Snap2(worldY - cameraY),
                         EvenSize(size_.x), EvenSize(size_.y)};
    const SDL_FRect src{static_cast<float>(frame * frameWidth_), 0.0f,
                        static_cast<float>(frameWidth_), static_cast<float>(frameHeight_)};
    const SDL_FlipMode flip = facingLeft ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    SDL_SetTextureColorMod(texture_, 80, 140, 210);
    SDL_SetTextureAlphaMod(texture_, static_cast<Uint8>(alpha * 255.0f));
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
    SDL_RenderTextureRotated(renderer, texture_, &src, &rect, 0.0f, nullptr, flip);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetTextureColorMod(texture_, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture_, 255);
#else
    (void)renderer; (void)cameraX; (void)cameraY; (void)worldX; (void)worldY;
    (void)frame; (void)facingLeft; (void)alpha;
#endif
}

bool Player::ConsumeFootstepTrigger()
{
    const bool p = footstepPending_;
    footstepPending_ = false;
    return p;
}

bool Player::ConsumeJumpTrigger()
{
    const bool p = jumpPending_;
    jumpPending_ = false;
    return p;
}

void Player::TakeDamage(int amount)
{
    if (invuln_ > 0.0f)
    {
        return;
    }
    health_ -= amount;
    if (health_ < 0) health_ = 0;
    invuln_ = 0.8f;
    g_hitFlash = 0.06f;   // single one-shot white flash
}

bool Player::IsWhiteFlashing() const
{
    return g_hitFlash > 0.0f;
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

void Player::SetStats(int health, int maxHealth, int ammo, float fuel, float maxFuel, int weaponLevel)
{
    health_ = health;
    maxHealth_ = maxHealth;
    ammo_ = ammo;
    fuel_ = fuel;
    maxFuel_ = maxFuel;
    weaponLevel_ = weaponLevel;
}

bool Player::FirePrimary(ProjectilePool& pool, float aimX, float aimY)
{
    // Hoover mode disables all weapons. The vacuum is a commitment — drop the
    // suction first to shoot.
    if (hooverMode_) return false;
    if (shootCooldown_ > 0.0f) return false;

    const Vec2 head = GetHeadPos();
    float cx = head.x;
    float cy = head.y;
    float dx = aimX - cx;
    float dy = aimY - cy;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f) return false;
    dx /= len;
    dy /= len;
    // Spawn just ahead of the head so shots don't start inside the sprite.
    const float muzzle = size_.x * 0.3f;
    cx += dx * muzzle;
    cy += dy * muzzle;

    // Vulcan: spread of bullets that scales with weapon level.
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

bool Player::FireMissile(ProjectilePool& pool, float aimX, float aimY)
{
    // Hoover mode disables all weapons, missiles included. The vacuum is a
    // commitment — drop the suction first to shoot.
    if (hooverMode_) return false;
    if (ammo_ <= 0) return false;
    if (shootCooldown_ > 0.0f) return false;

    const Vec2 head = GetHeadPos();
    float cx = head.x;
    float cy = head.y;
    float dx = aimX - cx;
    float dy = aimY - cy;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0f)
    {
        return false;
    }
    dx /= len;
    dy /= len;
    const float muzzle = size_.x * 0.3f;
    cx += dx * muzzle;
    cy += dy * muzzle;

    if (pool.Acquire(cx, cy, dx * 360.0f, dy * 360.0f, 20, true, ProjectileType::Missile) == nullptr)
    {
        return false;
    }
    ammo_--;
    shootCooldown_ = 0.35f;
    return true;
}

