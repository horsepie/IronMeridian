#include "decorations.h"

#include "tilemap.h"
#include "levelgen.h"
#include "pixel.h"

#include <cmath>
#include <vector>

namespace
{
    struct Decoration
    {
        int type = 0;   // 0 grate, 1 vent, 2 sign, 3 cable
        float x = 0.0f;
        float y = 0.0f;
        float phase = 0.0f;
        float len = 0.0f;
    };

    struct Prop
    {
        int type = 0;   // 0 crate, 1 barrel, 2 crystal
        float x = 0.0f;
        float y = 0.0f;
        int hp = 1;
        bool alive = true;
    };

    constexpr float kPropSize = 16.0f;

    std::vector<Decoration> g_decors;
    std::vector<Prop> g_props;
    std::vector<PropDestroyed> g_destroyed;
    int g_decTheme = 0;

    int PropHp(int type)
    {
        switch (type)
        {
            case 0: return 30;   // crate
            case 1: return 20;   // barrel
            default: return 15;  // crystal
        }
    }

    void DestroyProp(std::size_t i)
    {
        Prop& p = g_props[i];
        if (!p.alive) return;
        p.alive = false;
        g_destroyed.push_back({p.type, p.x + kPropSize * 0.5f, p.y + kPropSize * 0.5f});
    }
}

void ClearDecorations()
{
    g_decors.clear();
    g_props.clear();
    g_destroyed.clear();
}

void PlaceDecorations(const TileMap& map, int theme)
{
    g_decors.clear();
    g_props.clear();
    g_destroyed.clear();
    g_decTheme = theme;

    const int ts = map.GetTileSize();
    const auto& rooms = GetGeneratedRooms();
    auto solid = [&](int tx, int ty) { return map.IsSolid(tx, ty); };

    unsigned int seed = 0x1234567u + static_cast<unsigned int>(theme) * 99991u;
    auto rnd = [&](int n) -> int {
        if (n <= 0) return 0;
        seed = seed * 1664525u + 1013904223u;
        return static_cast<int>((seed >> 8) % static_cast<unsigned int>(n));
    };

    for (const auto& r : rooms)
    {
        // Floor grates.
        for (int k = 0; k < 2; ++k)
        {
            const int tx = r.x + 1 + rnd(std::max(1, r.w - 2));
            const int ty = r.y + r.h - 1;
            if (!solid(tx, ty) && solid(tx, ty + 1))
            {
                g_decors.push_back({0, static_cast<float>(tx * ts + ts / 2),
                                    static_cast<float>((ty + 1) * ts),
                                    rnd(628) / 100.0f, 0.0f});
            }
        }
        // Hanging cables.
        for (int k = 0; k < 2; ++k)
        {
            const int tx = r.x + 1 + rnd(std::max(1, r.w - 2));
            const int ty = r.y;
            if (!solid(tx, ty) && solid(tx, ty - 1))
            {
                g_decors.push_back({3, static_cast<float>(tx * ts + ts / 2),
                                    static_cast<float>(ty * ts),
                                    rnd(628) / 100.0f, static_cast<float>(16 + rnd(24))});
            }
        }
        // Wall vents.
        for (int k = 0; k < 2; ++k)
        {
            const int ty = r.y + 1 + rnd(std::max(1, r.h - 2));
            const int txL = r.x;
            if (!solid(txL, ty) && solid(txL - 1, ty))
            {
                g_decors.push_back({1, static_cast<float>(txL * ts),
                                    static_cast<float>(ty * ts + ts / 2),
                                    rnd(628) / 100.0f, 0.0f});
            }
            const int txR = r.x + r.w - 1;
            if (!solid(txR, ty) && solid(txR + 1, ty))
            {
                g_decors.push_back({1, static_cast<float>((txR + 1) * ts),
                                    static_cast<float>(ty * ts + ts / 2),
                                    rnd(628) / 100.0f, 0.0f});
            }
        }
        // Hazard sign.
        {
            const int ty = r.y + 1 + rnd(std::max(1, r.h - 2));
            const int tx = r.x;
            if (!solid(tx, ty) && solid(tx - 1, ty))
            {
                g_decors.push_back({2, static_cast<float>(tx * ts + 2),
                                    static_cast<float>(ty * ts + ts / 2),
                                    rnd(628) / 100.0f, 0.0f});
            }
        }
        // Destructible solid props on the floor.
        for (int k = 0; k < 3; ++k)
        {
            const int tx = r.x + 1 + rnd(std::max(1, r.w - 2));
            const int ty = r.y + r.h - 1;
            if (solid(tx, ty) || solid(tx, ty + 1)) continue;
            const int type = rnd(3);
            const float px = Snap2(static_cast<float>(tx * ts) + (ts - kPropSize) * 0.5f);
            const float py = Snap2(static_cast<float>((ty + 1) * ts) - kPropSize);
            g_props.push_back({type, px, py, PropHp(type), true});
        }
        if (g_decors.size() > 400) break;
    }
}

bool PropSolidAt(float x, float y, float w, float h)
{
    for (const auto& p : g_props)
    {
        if (!p.alive) continue;
        if (x < p.x + kPropSize && x + w > p.x && y < p.y + kPropSize && y + h > p.y)
        {
            return true;
        }
    }
    return false;
}

bool HitPropsRect(float x, float y, float w, float h, int dmg)
{
    bool hit = false;
    for (std::size_t i = 0; i < g_props.size(); ++i)
    {
        Prop& p = g_props[i];
        if (!p.alive) continue;
        if (x < p.x + kPropSize && x + w > p.x && y < p.y + kPropSize && y + h > p.y)
        {
            p.hp -= dmg;
            hit = true;
            if (p.hp <= 0) DestroyProp(i);
        }
    }
    return hit;
}

void HitPropsRadius(float cx, float cy, float radius, int dmg)
{
    const float r2 = radius * radius;
    for (std::size_t i = 0; i < g_props.size(); ++i)
    {
        Prop& p = g_props[i];
        if (!p.alive) continue;
        const float dx = p.x + kPropSize * 0.5f - cx;
        const float dy = p.y + kPropSize * 0.5f - cy;
        if (dx * dx + dy * dy > r2) continue;
        p.hp -= dmg;
        if (p.hp <= 0) DestroyProp(i);
    }
}

void ConsumeDestroyedProps(std::vector<PropDestroyed>& out)
{
    out.insert(out.end(), g_destroyed.begin(), g_destroyed.end());
    g_destroyed.clear();
}

void RenderDecorations(SDL_Renderer* renderer, float cameraX, float cameraY)
{
    const Theme& th = GetTheme(g_decTheme);
    const float tt = static_cast<float>(SDL_GetTicks()) / 1000.0f;

    // Decorations (2px grid).
    for (const auto& d : g_decors)
    {
        const float sx = Snap2(d.x - cameraX);
        const float sy = Snap2(d.y - cameraY);
        switch (d.type)
        {
            case 0:  // floor grate
            {
                SDL_SetRenderDrawColor(renderer, th.plateLine[0], th.plateLine[1], th.plateLine[2], 255);
                SDL_FRect plate{sx - 8.0f, sy - 4.0f, 16.0f, 4.0f};
                SDL_RenderFillRect(renderer, &plate);
                SDL_SetRenderDrawColor(renderer, th.plateRivet[0], th.plateRivet[1], th.plateRivet[2], 255);
                for (int i = -6; i <= 6; i += 4)
                {
                    SDL_FRect s{sx + i, sy - 2.0f, 2.0f, 2.0f};
                    SDL_RenderFillRect(renderer, &s);
                }
                break;
            }
            case 1:  // wall vent
            {
                SDL_SetRenderDrawColor(renderer, th.plateLine[0], th.plateLine[1], th.plateLine[2], 255);
                SDL_FRect plate{sx - 2.0f, sy - 6.0f, 6.0f, 10.0f};
                SDL_RenderFillRect(renderer, &plate);
                SDL_SetRenderDrawColor(renderer, th.plateRivet[0], th.plateRivet[1], th.plateRivet[2], 255);
                for (int i = -4; i <= 4; i += 4)
                {
                    SDL_FRect s{sx - 2.0f, sy + i, 6.0f, 2.0f};
                    SDL_RenderFillRect(renderer, &s);
                }
                break;
            }
            case 2:  // hazard sign (2x2 blocks)
            {
                SDL_SetRenderDrawColor(renderer, 20, 20, 24, 255);
                SDL_FRect plate{sx - 4.0f, sy - 4.0f, 8.0f, 8.0f};
                SDL_RenderFillRect(renderer, &plate);
                SDL_SetRenderDrawColor(renderer, 230, 200, 60, 255);
                for (int yy = -4; yy < 4; yy += 2)
                {
                    for (int xx = -4; xx < 4; xx += 2)
                    {
                        if (((xx + yy) & 7) < 3)
                        {
                            SDL_FRect p{sx + xx, sy + yy, 2.0f, 2.0f};
                            SDL_RenderFillRect(renderer, &p);
                        }
                    }
                }
                break;
            }
            case 3:  // hanging cable (sways)
            {
                const float sway = std::sin(tt * 2.0f + d.phase) * 2.0f;
                SDL_SetRenderDrawColor(renderer, th.plateLine[0], th.plateLine[1], th.plateLine[2], 255);
                SDL_FRect mount{sx - 2.0f, sy - 2.0f, 4.0f, 4.0f};
                SDL_RenderFillRect(renderer, &mount);
                SDL_SetRenderDrawColor(renderer, th.plateShade[0], th.plateShade[1], th.plateShade[2], 255);
                for (float yy = 0.0f; yy < d.len; yy += 2.0f)
                {
                    const float off = sway * (d.len > 0.0f ? yy / d.len : 0.0f);
                    SDL_FRect seg{Snap2(sx + off), Snap2(sy + yy), 2.0f, 2.0f};
                    SDL_RenderFillRect(renderer, &seg);
                }
                break;
            }
            default:
                break;
        }
    }

    // Destructible props (2px pixel-art).
    for (const auto& p : g_props)
    {
        if (!p.alive) continue;
        const float sx = Snap2(p.x - cameraX);
        const float sy = Snap2(p.y - cameraY);
        switch (p.type)
        {
            case 0:  // crate: panelled box
            {
                SDL_SetRenderDrawColor(renderer, th.plateLine[0], th.plateLine[1], th.plateLine[2], 255);
                SDL_FRect box{sx, sy, kPropSize, kPropSize};
                SDL_RenderFillRect(renderer, &box);
                SDL_SetRenderDrawColor(renderer, th.plateBase[0], th.plateBase[1], th.plateBase[2], 255);
                SDL_FRect inner{sx + 2.0f, sy + 2.0f, kPropSize - 4.0f, kPropSize - 4.0f};
                SDL_RenderFillRect(renderer, &inner);
                SDL_SetRenderDrawColor(renderer, th.plateShade[0], th.plateShade[1], th.plateShade[2], 255);
                SDL_FRect h{sx + 2.0f, sy + 6.0f, kPropSize - 4.0f, 2.0f};
        SDL_RenderFillRect(renderer, &h);
                SDL_FRect v{sx + 6.0f, sy + 2.0f, 2.0f, kPropSize - 4.0f};
                SDL_RenderFillRect(renderer, &v);
                break;
            }
            case 1:  // barrel: banded cylinder
            {
                SDL_SetRenderDrawColor(renderer, th.plateLine[0], th.plateLine[1], th.plateLine[2], 255);
                SDL_FRect body{sx + 2.0f, sy, kPropSize - 4.0f, kPropSize};
                SDL_RenderFillRect(renderer, &body);
                SDL_SetRenderDrawColor(renderer, th.plateBase[0], th.plateBase[1], th.plateBase[2], 255);
                SDL_FRect inner{sx + 4.0f, sy + 2.0f, kPropSize - 8.0f, kPropSize - 4.0f};
                SDL_RenderFillRect(renderer, &inner);
                SDL_SetRenderDrawColor(renderer, th.plateShade[0], th.plateShade[1], th.plateShade[2], 255);
                SDL_FRect b1{sx + 2.0f, sy + 4.0f, kPropSize - 4.0f, 2.0f};
                SDL_RenderFillRect(renderer, &b1);
                SDL_FRect b2{sx + 2.0f, sy + 10.0f, kPropSize - 4.0f, 2.0f};
                SDL_RenderFillRect(renderer, &b2);
                break;
            }
            default:  // crystal: glowing shard (pulses)
            {
                const float pulse = 0.5f + 0.5f * std::sin(tt * 4.0f + p.x * 0.1f);
                SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(renderer, th.plateLight[0], th.plateLight[1], th.plateLight[2],
                                       static_cast<Uint8>(120 + 100 * pulse));
                SDL_FRect glow{sx - 2.0f, sy - 2.0f, kPropSize + 4.0f, kPropSize + 4.0f};
                SDL_RenderFillRect(renderer, &glow);
                SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
                SDL_SetRenderDrawColor(renderer, th.plateRivet[0], th.plateRivet[1], th.plateRivet[2], 255);
                SDL_FRect shard{sx + 6.0f, sy + 2.0f, 4.0f, 12.0f};
                SDL_RenderFillRect(renderer, &shard);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_FRect core{sx + 6.0f, sy + 4.0f, 2.0f, 6.0f};
                SDL_RenderFillRect(renderer, &core);
                break;
            }
        }
    }
}