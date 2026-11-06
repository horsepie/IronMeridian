#include "pickup.h"

#include <cmath>
#include <cstdlib>

#include "pixel.h"

namespace
{
    // 8x8 pixel-art icons, drawn at 2px per cell (16x16 on screen). '.' is
    // transparent; 'X'/'B'/'Y' map to the primary colour, 'R'/'T' to the
    // secondary colour.
    const char* const kMedkit[8] = {
        ".XXXXXX.",
        "X......X",
        "X..RR..X",
        "X.RRRR.X",
        "X.RRRR.X",
        "X..RR..X",
        "X......X",
        ".XXXXXX.",
    };
    const char* const kAmmo[8] = {
        "TT.TT.TT",
        "TT.TT.TT",
        "BB.BB.BB",
        "BB.BB.BB",
        "BB.BB.BB",
        "BB.BB.BB",
        "BB.BB.BB",
        "........",
    };
    const char* const kPower[8] = {
        "....YY..",
        "...YY...",
        "..YYY...",
        ".YYYYYY.",
        "...YY...",
        "..YY....",
        ".YY.....",
        "........",
    };

    struct IconDef
    {
        const char* const* rows;
        Uint8 primary[3];
        Uint8 secondary[3];
        Uint8 glow[3];
    };

    const IconDef kIcons[3] = {
        {kMedkit, {235, 235, 235}, {220, 40, 40}, {90, 220, 130}},
        {kAmmo,   {230, 180, 60},  {130, 130, 140}, {255, 200, 80}},
        {kPower,  {255, 220, 80},  {255, 240, 160}, {120, 180, 255}},
    };

    int TypeIndex(PickupType t)
    {
        switch (t)
        {
            case PickupType::Health: return 0;
            case PickupType::Ammo:   return 1;
            case PickupType::Power:  return 2;
        }
        return 0;
    }
}

Pickup::Pickup(PickupType type, float x, float y)
    : type_(type)
{
    position_.x = x;
    position_.y = y;
    baseY_ = y;
    baseX_ = x;
    size_ = {16.0f, 16.0f};
    bobPhase_ = static_cast<float>(rand()) / RAND_MAX * 6.28f;
}

void Pickup::Update(float deltaTime)
{
    if (!active_) return;
    bobPhase_ += deltaTime * 3.0f;
    position_.y = baseY_ + std::sin(bobPhase_) * 4.0f;
    // Gentle horizontal sway, offset in phase so it doesn't look like a
    // rigid pendulum.
    position_.x = baseX_ + std::sin(bobPhase_ * 0.6f) * 2.5f;
}

void Pickup::Render(SDL_Renderer* renderer, float cameraX, float cameraY) const
{
    if (!active_) return;

    const IconDef& def = kIcons[TypeIndex(type_)];
    const int px = 2;

    const float sx = Snap2(position_.x - cameraX);
    const float sy = Snap2(position_.y - cameraY);
    const float cx = sx + 8.0f;
    const float cy = sy + 8.0f;

    // Ground shadow (dithered dark ellipse) at the resting baseline.
    {
        const float shadowY = Snap2(baseY_ + size_.y - cameraY);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        for (int gy = -2; gy <= 2; gy += px)
        {
            for (int gx = -8; gx <= 8; gx += px)
            {
                const float nx = gx / 8.0f;
                const float ny = gy / 3.0f;
                if (nx * nx + ny * ny > 1.0f) continue;
                if (((gx / px) + (gy / px)) & 1) continue;  // checkerboard
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 90);
                SDL_FRect cell{cx + gx, shadowY + gy, static_cast<float>(px), static_cast<float>(px)};
                SDL_RenderFillRect(renderer, &cell);
            }
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    // Pulsing glow ring.
    {
        const float pulse = 0.5f + 0.5f * std::sin(bobPhase_ * 1.5f);
        const float radius = 10.0f + pulse * 2.0f;
        const Uint8 alpha = static_cast<Uint8>(70 + 70 * pulse);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, def.glow[0], def.glow[1], def.glow[2], alpha);
        const int r0 = static_cast<int>(radius) + 2;
        for (int gy = -r0; gy <= r0; gy += px)
        {
            for (int gx = -r0; gx <= r0; gx += px)
            {
                const float d = std::sqrt(static_cast<float>(gx * gx + gy * gy));
                if (std::fabs(d - radius) > 1.6f) continue;
                SDL_FRect cell{cx + gx, cy + gy, static_cast<float>(px), static_cast<float>(px)};
                SDL_RenderFillRect(renderer, &cell);
            }
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    // Pixel-art icon.
    for (int gy = 0; gy < 8; ++gy)
    {
        const char* row = def.rows[gy];
        for (int gx = 0; gx < 8; ++gx)
        {
            const char c = row[gx];
            if (c == '.') continue;
            const bool secondary = (c == 'R' || c == 'T');
            const Uint8* col = secondary ? def.secondary : def.primary;
            SDL_SetRenderDrawColor(renderer, col[0], col[1], col[2], 255);
            SDL_FRect cell{sx + gx * px, sy + gy * px,
                           static_cast<float>(px), static_cast<float>(px)};
            SDL_RenderFillRect(renderer, &cell);
        }
    }
}