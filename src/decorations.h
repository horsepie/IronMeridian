#pragma once

#include <SDL3/SDL.h>
#include <vector>

class TileMap;

struct PropDestroyed
{
    int type = 0;   // 0 crate, 1 barrel, 2 crystal
    float x = 0.0f;
    float y = 0.0f;
};

// Non-colliding 2px decorations (grates, vents, signs, cables) plus solid,
// destructible props (crates, barrels, crystals). File-scope storage keeps
// Game's layout unchanged. Themed per stage.
void PlaceDecorations(const TileMap& map, int theme);
void RenderDecorations(SDL_Renderer* renderer, float cameraX, float cameraY);
void ClearDecorations();

// Solid-prop collision (blocks player and enemies).
bool PropSolidAt(float x, float y, float w, float h);

// Damage props overlapping a rect / within a radius. Destroyed props are queued.
bool HitPropsRect(float x, float y, float w, float h, int dmg);
void HitPropsRadius(float cx, float cy, float radius, int dmg);

// Drain the queue of props destroyed since the last call (for FX/score/drops).
void ConsumeDestroyedProps(std::vector<PropDestroyed>& out);