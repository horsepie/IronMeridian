#pragma once

#include <SDL3/SDL.h>

// 8x8 monospace bitmap font (ASCII 32..126), ported from yengine's
// font_bitmap.h + ui_sw_draw_text_bitmap. Integer-scaled and drawn with
// nearest-neighbour fill rects, so text stays crisp at any scale (no TTF
// antialiasing blur). Glyphs outside the printable ASCII range are skipped
// but still advance one cell.
namespace Font
{
    constexpr int kGlyphW = 8;
    constexpr int kGlyphH = 8;
    constexpr int kFirstChar = 32;
    constexpr int kCharCount = 95;

    // Draw `text` with its top-left at (x, y). `scale` is an integer pixel
    // multiplier (1 = 8px tall, 2 = 16px, ...). Uses the renderer's current
    // draw colour; set it with SDL_SetRenderDrawColor before calling.
    void Draw(SDL_Renderer* renderer, float x, float y, const char* text,
              SDL_Color color, int scale = 1);

    // Monospace advance width in pixels (glyphs outside the range still count).
    int Width(const char* text, int scale = 1);

    // Line height in pixels.
    int Height(int scale = 1);
}