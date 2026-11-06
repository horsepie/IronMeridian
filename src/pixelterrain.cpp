#include "pixelterrain.h"

#include "tilemap.h"
#include "pixel.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>

PixelTerrain::~PixelTerrain()
{
    Shutdown();
}

void PixelTerrain::Shutdown()
{
    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
    }
}

bool PixelTerrain::InitFromTileMap(const TileMap& tileMap, SDL_Renderer* renderer, int scale, bool doCollapse, int theme)
{
    dirtyFull_ = true;
    hasDirty_ = false;
    scale_ = scale;
    width_ = tileMap.GetPixelWidth() / scale_;
    height_ = tileMap.GetPixelHeight() / scale_;
    if (width_ <= 0 || height_ <= 0) return false;

    solid_.assign(static_cast<std::size_t>(width_) * height_, 0);
    loose_.assign(static_cast<std::size_t>(width_) * height_, 0);
    hardness_.assign(static_cast<std::size_t>(width_) * height_, 0);
    color_.assign(static_cast<std::size_t>(width_) * height_, 0);

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);
    const Theme& th = GetTheme(theme);

    for (int ty = 0; ty < tileMap.GetHeight(); ++ty)
    {
        for (int tx = 0; tx < tileMap.GetWidth(); ++tx)
        {
            if (!tileMap.IsSolid(tx, ty)) continue;

            const int type = tileMap.GetTileType(tx, ty);
            uint8_t hardness = 255;

            switch (type)
            {
                case 1: // solid indestructible (#)
                    hardness = 255;
                    break;
                case 2: // destructible (D)
                    hardness = 1;
                    break;
                case 3: // reinforced (R)
                    hardness = 2;
                    break;
                case 4: // indestructible distinct (X)
                    hardness = 255;
                    break;
                default:
                    continue;
            }

            int startX = tx * tileMap.GetTileSize() / scale_;
            int startY = ty * tileMap.GetTileSize() / scale_;
            int endX = (tx + 1) * tileMap.GetTileSize() / scale_;
            int endY = (ty + 1) * tileMap.GetTileSize() / scale_;

            // True 2-edge Wang: every edge has a colour (0/1) derived from the
            // edge's own coordinates, so the two tiles sharing an edge always
            // agree. Horizontal edges are identified by (boundary row, column);
            // vertical edges by (boundary column, row).
            const int topC    = EdgeColorH(tx, ty);       // top edge, boundary row ty
            const int bottomC = EdgeColorH(tx, ty + 1);   // bottom edge, boundary row ty+1
            const int leftC   = EdgeColorV(tx, ty);        // left edge, boundary col tx
            const int rightC  = EdgeColorV(tx + 1, ty);    // right edge, boundary col tx+1
            (void)topC; (void)bottomC; (void)leftC; (void)rightC;

            // Exposed edges (neighbour empty) get a dark outline + bevel.
            const bool openTop    = !tileMap.IsSolid(tx, ty - 1);
            const bool openBottom = !tileMap.IsSolid(tx, ty + 1);
            const bool openLeft   = !tileMap.IsSolid(tx - 1, ty);
            const bool openRight  = !tileMap.IsSolid(tx + 1, ty);

            // Base colours per tile type (crisp, survive scale=2). Darker
            // grassy-green metal across the indestructible family.
            Uint8 baseR = 70, baseG = 70, baseB = 80;
            Uint8 shadeR = 50, shadeG = 50, shadeB = 60;
            Uint8 lightR = 90, lightG = 90, lightB = 100;
            Uint8 lineR = 14, lineG = 20, lineB = 12;   // dark outline/seam
            Uint8 rivetR = 96, rivetG = 124, rivetB = 84; // rivet/bolt

            switch (type)
            {
                case 1: // solid indestructible (#) - dark alloy (theme shade)
                    baseR = th.plateShade[0]; baseG = th.plateShade[1]; baseB = th.plateShade[2];
                    shadeR = static_cast<Uint8>(th.plateShade[0] * 3 / 4);
                    shadeG = static_cast<Uint8>(th.plateShade[1] * 3 / 4);
                    shadeB = static_cast<Uint8>(th.plateShade[2] * 3 / 4);
                    lightR = th.plateBase[0]; lightG = th.plateBase[1]; lightB = th.plateBase[2];
                    lineR = th.plateLine[0]; lineG = th.plateLine[1]; lineB = th.plateLine[2];
                    rivetR = th.plateRivet[0]; rivetG = th.plateRivet[1]; rivetB = th.plateRivet[2];
                    break;
                case 2: // destructible (D) - futuristic carbon with energy cracks
                    baseR = 30; baseG = 34; baseB = 44;
                    shadeR = 18; shadeG = 20; shadeB = 28;
                    lightR = 48; lightG = 56; lightB = 72;
                    lineR = 10; lineG = 10; lineB = 16;
                    rivetR = 64; rivetG = 72; rivetB = 90;
                    break;
                case 3: // reinforced (R) - lighter alloy (theme light)
                    baseR = th.plateLight[0]; baseG = th.plateLight[1]; baseB = th.plateLight[2];
                    shadeR = th.plateBase[0]; shadeG = th.plateBase[1]; shadeB = th.plateBase[2];
                    lightR = static_cast<Uint8>(std::min(255, th.plateLight[0] + 20));
                    lightG = static_cast<Uint8>(std::min(255, th.plateLight[1] + 20));
                    lightB = static_cast<Uint8>(std::min(255, th.plateLight[2] + 20));
                    lineR = th.plateLine[0]; lineG = th.plateLine[1]; lineB = th.plateLine[2];
                    rivetR = th.plateRivet[0]; rivetG = th.plateRivet[1]; rivetB = th.plateRivet[2];
                    break;
                case 4: // indestructible (X) - main plate (theme base)
                default:
                    baseR = th.plateBase[0]; baseG = th.plateBase[1]; baseB = th.plateBase[2];
                    shadeR = th.plateShade[0]; shadeG = th.plateShade[1]; shadeB = th.plateShade[2];
                    lightR = th.plateLight[0]; lightG = th.plateLight[1]; lightB = th.plateLight[2];
                    lineR = th.plateLine[0]; lineG = th.plateLine[1]; lineB = th.plateLine[2];
                    rivetR = th.plateRivet[0]; rivetG = th.plateRivet[1]; rivetB = th.plateRivet[2];
                    break;
            }

            const int tileW = endX - startX;
            const int tileH = endY - startY;

            // Deterministic per-tile panel layout: 0=single, 1=vertical split,
            // 2=horizontal split, 3=2x2 grid. Biased by theme so each stage
            // arranges its plates differently, and staggered by tile hash.
            const unsigned int tv = HashCoords(tx, ty);
            const int layout = static_cast<int>(((tv >> 5) + static_cast<unsigned int>(theme) * 2u) & 3u);
            const bool splitX = (layout == 1 || layout == 3);  // vertical divider
            const bool splitY = (layout == 2 || layout == 3);  // horizontal divider

            for (int py = startY; py < endY && py < height_; ++py)
            {
                for (int px = startX; px < endX && px < width_; ++px)
                {
                    const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
                    solid_[idx] = 1;
                    hardness_[idx] = hardness;

                    const unsigned int hv = HashCoords(px, py);
                    Uint8 r = baseR, g = baseG, b = baseB;

                    // Subtle deterministic grain.
                    if ((hv % 16) == 0)
                    {
                        r = static_cast<Uint8>(std::max(0, static_cast<int>(r) - 6));
                        g = static_cast<Uint8>(std::max(0, static_cast<int>(g) - 6));
                        b = static_cast<Uint8>(std::max(0, static_cast<int>(b) - 6));
                    }

                    const int lx = px - startX;
                    const int ly = py - startY;

                    // Sub-panel seam (internal to this tile): 1px shade, drawn
                    // once. Positions come from the per-tile layout.
                    const bool halfX = (lx == tileW / 2);
                    const bool halfY = (ly == tileH / 2);
                    if ((splitX && halfX) || (splitY && halfY))
                    {
                        r = shadeR; g = shadeG; b = shadeB;
                    }

                    // Edge strips. A seam between two solid tiles is drawn by ONE
                    // tile only: horizontal seams on the upper tile's bottom edge,
                    // vertical seams on the left tile's right edge. Exposed edges
                    // always draw a 1px dark outline. This kills double outlines.
                    if (ly == 0)  // top edge
                    {
                        if (openTop) { r = lineR; g = lineG; b = lineB; }
                        // solid above: lower tile owns this seam -> leave base/shade
                    }
                    else if (ly == tileH - 1)  // bottom edge
                    {
                        if (openBottom) { r = lineR; g = lineG; b = lineB; }
                        else { r = shadeR; g = shadeG; b = shadeB; if (lx % 4 == 0) { r = rivetR; g = rivetG; b = rivetB; } }
                    }

                    if (lx == 0)  // left edge
                    {
                        if (openLeft) { r = lineR; g = lineG; b = lineB; }
                        // solid left: left tile owns this seam -> leave base/shade
                    }
                    else if (lx == tileW - 1)  // right edge
                    {
                        if (openRight) { r = lineR; g = lineG; b = lineB; }
                        else { r = shadeR; g = shadeG; b = shadeB; if (ly % 4 == 0) { r = rivetR; g = rivetG; b = rivetB; } }
                    }

                    // Exposed-edge bevel (just inside the outline).
                    if (ly == 1 && openTop) { r = lightR; g = lightG; b = lightB; }
                    if (ly == tileH - 2 && openBottom) { r = shadeR; g = shadeG; b = shadeB; }
                    if (lx == 1 && openLeft) { r = lightR; g = lightG; b = lightB; }
                    if (lx == tileW - 2 && openRight) { r = shadeR; g = shadeG; b = shadeB; }

                    // Corner rivets (skip the outline pixels themselves).
                    const bool onOutline = (lx == 0 || lx == tileW - 1) || (ly == 0 || ly == tileH - 1);
                    const bool corner = (lx <= 1 || lx >= tileW - 2) && (ly <= 1 || ly >= tileH - 2);
                    if (corner && !onOutline) { r = rivetR; g = rivetG; b = rivetB; }

                    // Per-theme surface detail on a hash subset of tiles, so each
                    // stage's plates read differently (vents / seams / chevrons /
                    // grates / rivet bands).
                    if (!onOutline && type != 2 && ((tv >> 11) % 3u) == 0u)
                    {
                        switch (theme)
                        {
                            case 1:  // blue: vent slats
                                if (ly % 4 == 0) { r = lineR; g = lineG; b = lineB; }
                                break;
                            case 2:  // purple: bright seam cross
                                if (lx == tileW / 2 || ly == tileH / 2) { r = lightR; g = lightG; b = lightB; }
                                break;
                            case 3:  // rust: hazard chevrons
                                if (((lx + ly) & 7) < 2) { r = lineR; g = lineG; b = lineB; }
                                break;
                            case 4:  // teal: grate dots
                                if ((lx & 3) == 2 && (ly & 3) == 2) { r = rivetR; g = rivetG; b = rivetB; }
                                break;
                            default: // green: rivet band
                                if (ly == tileH / 2 && (lx & 1) == 0) { r = rivetR; g = rivetG; b = rivetB; }
                                break;
                        }
                    }

                    // Carbon destructible: glowing energy cracks (cyan/orange).
                    if (type == 2 && !onOutline && lx > 1 && ly > 1 && lx < tileW - 2 && ly < tileH - 2)
                    {
                        if ((hv % 37) == 0) { r = 80; g = 220; b = 255; }
                        else if ((hv % 53) == 0) { r = 255; g = 140; b = 40; }
                    }

                    color_[idx] = SDL_MapRGBA(fmt, nullptr, r, g, b, 255);
                }
            }
        }
    }

    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
    }
    texture_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width_, height_);
    if (texture_ == nullptr) return false;
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND);

    RebuildTexture(renderer);

    // Clean up pre-existing floating terrain that was never in a dirty region.
    // Skipped when doCollapse is false (e.g. editor reloads).
    if (doCollapse)
    {
        CollapseAllUnsupported(2);
        if (dirtyFull_)
        {
            RebuildTexture(renderer);
        }
    }

    dirtyFull_ = false;
    hasDirty_ = false;
    return true;
}

bool PixelTerrain::IsSolid(int px, int py) const
{
    if (px < 0 || py < 0 || px >= width_ || py >= height_) return true;
    return solid_[py * width_ + px] == 1;
}

Uint32 PixelTerrain::GetColor(int px, int py) const
{
    if (px < 0 || py < 0 || px >= width_ || py >= height_) return 0;
    return color_[py * width_ + px];
}

void PixelTerrain::Carve(int cx, int cy, int radiusX, int radiusY, int power, CarveShape shape)
{
    int tcx = cx / scale_;
    int tcy = cy / scale_;
    int trX = std::max(1, radiusX / scale_);
    int trY = std::max(1, radiusY / scale_);

    int minX = std::max(0, tcx - trX);
    int maxX = std::min(width_ - 1, tcx + trX);
    int minY = std::max(0, tcy - trY);
    int maxY = std::min(height_ - 1, tcy + trY);

    for (int py = minY; py <= maxY; ++py)
    {
        for (int px = minX; px <= maxX; ++px)
        {
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            if (!solid_[idx]) continue;
            if (power < hardness_[idx]) continue;

            const float dx = static_cast<float>(px - tcx);
            const float dy = static_cast<float>(py - tcy);
            const float rx = static_cast<float>(trX);
            const float ry = static_cast<float>(trY);

            bool hit = false;
            if (shape == CarveShape::Circle)
            {
                const float r = (rx < ry) ? rx : ry;
                hit = (dx * dx + dy * dy <= r * r);
            }
            else if (shape == CarveShape::Ellipse)
            {
                const float nx = dx / rx;
                const float ny = dy / ry;
                hit = (nx * nx + ny * ny <= 1.0f);
            }
            else
            {
                const float nx = dx / rx;
                const float ny = dy / ry;
                const float base = nx * nx + ny * ny;
                if (base > 1.0f) continue;
                const unsigned int h = HashCoords(px, py);
                const float jitter = 0.75f + 0.5f * (static_cast<float>(h % 100) / 100.0f);
                hit = (base <= jitter * jitter);
            }

            if (hit)
            {
                solid_[idx] = 0;
                loose_[idx] = 0;
                color_[idx] = 0;
            }
        }
    }

    if (!hasDirty_)
    {
        dirtyX_ = minX; dirtyY_ = minY; dirtyW_ = maxX - minX + 1; dirtyH_ = maxY - minY + 1;
        hasDirty_ = true;
    }
    else
    {
        int nx = std::min(dirtyX_, minX);
        int ny = std::min(dirtyY_, minY);
        int nx2 = std::max(dirtyX_ + dirtyW_ - 1, maxX);
        int ny2 = std::max(dirtyY_ + dirtyH_ - 1, maxY);
        dirtyX_ = nx; dirtyY_ = ny; dirtyW_ = nx2 - nx + 1; dirtyH_ = ny2 - ny + 1;
    }
}

bool PixelTerrain::HasSupport(int px, int py, int supportRadiusX) const
{
    const int below = py + 1;
    if (below >= height_) return true;  // bottom edge rests on ground
    for (int dx = -supportRadiusX; dx <= supportRadiusX; ++dx)
    {
        if (IsSolid(px + dx, below)) return true;
    }
    return false;
}

std::vector<PixelTerrain::DebrisSpawn> PixelTerrain::CollapseUnsupported(int supportRadiusX)
{
    std::vector<DebrisSpawn> debris;

    if (!hasDirty_ && !dirtyFull_) return debris;

    // Scan upward beyond the dirty rect so pixels whose support was removed
    // by the previous carve (or previous collapse pass) are re-checked.
    // HasSupport consults py+1 over a window of width 2*supportRadiusX+1, so
    // clearing a pixel can destabilise any pixel up to supportRadiusX rows
    // above it. The +1 guarantees we include the row immediately above a
    // carve even when supportRadiusX == 0.
    const int scanMarginUp = supportRadiusX + 1;

    int startX = dirtyFull_ ? 0 : dirtyX_;
    int endX = dirtyFull_ ? width_ - 1 : dirtyX_ + dirtyW_ - 1;
    int startY = dirtyFull_ ? 0 : std::max(0, dirtyY_ - scanMarginUp);
    int endY = dirtyFull_ ? height_ - 1 : dirtyY_ + dirtyH_ - 1;

    if (startX < 0) startX = 0;
    if (endX >= width_) endX = width_ - 1;
    if (startY < 0) startY = 0;
    if (endY >= height_) endY = height_ - 1;
    if (startX > endX || startY > endY) return debris;

    // Collect unsupported pixels first, then clear in a second pass.
    std::vector<std::pair<int, int>> toClear;
    toClear.reserve(64);

    for (int py = startY; py <= endY; ++py)
    {
        for (int px = startX; px <= endX; ++px)
        {
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            if (!solid_[idx]) continue;
            if (HasSupport(px, py, supportRadiusX)) continue;
            toClear.emplace_back(px, py);
        }
    }

    for (auto& [px, py] : toClear)
    {
        const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
        debris.push_back({px * scale_, py * scale_, color_[idx]});
        solid_[idx] = 0;
        loose_[idx] = 0;
        hardness_[idx] = 0;
        color_[idx] = 0;
    }

    if (!debris.empty())
    {
        hasDirty_ = true;
        // Grow the dirty region upward so the next iteration of
        // CollapseUnsupportedIterative catches deeper cascades. Each pass
        // expands the scan top by (supportRadiusX + 1); with the default
        // maxIterations = 10 and supportRadiusX = 2 that resolves cascades
        // up to 30 rows tall in a single frame.
        const int ny = std::max(0, dirtyY_ - scanMarginUp);
        const int ny2 = dirtyY_ + dirtyH_ - 1;
        dirtyY_ = ny;
        dirtyH_ = ny2 - ny + 1;
    }

    return debris;
}

std::vector<PixelTerrain::DebrisSpawn> PixelTerrain::CollapseUnsupportedIterative(int maxIterations)
{
    std::vector<DebrisSpawn> allDebris;

    for (int i = 0; i < maxIterations; ++i)
    {
        auto debris = CollapseUnsupported(2);
        if (debris.empty()) break;
        allDebris.insert(allDebris.end(), debris.begin(), debris.end());
    }

    return allDebris;
}

std::vector<PixelTerrain::DebrisSpawn> PixelTerrain::CollapseAllUnsupported(int supportRadiusX)
{
    std::vector<DebrisSpawn> debris;

    // Scan the entire grid for unsupported solid pixels.
    std::vector<std::pair<int, int>> toClear;
    toClear.reserve(128);

    for (int py = 0; py < height_; ++py)
    {
        for (int px = 0; px < width_; ++px)
        {
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            if (!solid_[idx]) continue;
            if (HasSupport(px, py, supportRadiusX)) continue;
            toClear.emplace_back(px, py);
        }
    }

    for (auto& [px, py] : toClear)
    {
        const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
        debris.push_back({px * scale_, py * scale_, color_[idx]});
        solid_[idx] = 0;
        loose_[idx] = 0;
        hardness_[idx] = 0;
        color_[idx] = 0;
    }

    if (!debris.empty())
    {
        // Mark the whole grid dirty so the texture rebuilds.
        dirtyFull_ = true;
    }

    return debris;
}

void PixelTerrain::SetPixelSolid(int px, int py, Uint8 r, Uint8 g, Uint8 b, uint8_t hardness)
{
    if (px < 0 || py < 0 || px >= width_ || py >= height_) return;

    const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
    solid_[idx] = 1;
    loose_[idx] = 1;   // pixels deposited by debris are loose and pushable
    hardness_[idx] = hardness;

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);
    color_[idx] = SDL_MapRGBA(fmt, nullptr, r, g, b, 255);

    // Expand dirty region to include this pixel.
    if (!hasDirty_)
    {
        dirtyX_ = px; dirtyY_ = py; dirtyW_ = 1; dirtyH_ = 1;
        hasDirty_ = true;
    }
    else
    {
        int nx = std::min(dirtyX_, px);
        int ny = std::min(dirtyY_, py);
        int nx2 = std::max(dirtyX_ + dirtyW_ - 1, px);
        int ny2 = std::max(dirtyY_ + dirtyH_ - 1, py);
        dirtyX_ = nx; dirtyY_ = ny; dirtyW_ = nx2 - nx + 1; dirtyH_ = ny2 - ny + 1;
    }
}

void PixelTerrain::Render(SDL_Renderer* renderer, float cameraX, float cameraY)
{
    if (texture_ == nullptr) return;

    if (dirtyFull_)
    {
        RebuildTexture(renderer);
        dirtyFull_ = false;
        hasDirty_ = false;
    }
    else if (hasDirty_)
    {
        SDL_Rect rect{dirtyX_, dirtyY_, dirtyW_, dirtyH_};
        const Uint32* ptr = color_.data() + dirtyY_ * width_ + dirtyX_;
        SDL_UpdateTexture(texture_, &rect, ptr, width_ * sizeof(Uint32));
        hasDirty_ = false;
    }

    SDL_FRect dst{-cameraX, -cameraY,
                  static_cast<float>(width_ * scale_),
                  static_cast<float>(height_ * scale_)};
    SDL_RenderTexture(renderer, texture_, nullptr, &dst);
}

bool PixelTerrain::RectSolid(float x, float y, float w, float h) const
{
    int startX = static_cast<int>(x / scale_);
    int startY = static_cast<int>(y / scale_);
    int endX = static_cast<int>((x + w - 1) / scale_);
    int endY = static_cast<int>((y + h - 1) / scale_);

    for (int py = startY; py <= endY; ++py)
    {
        for (int px = startX; px <= endX; ++px)
        {
            if (IsSolid(px, py)) return true;
        }
    }
    return false;
}

bool PixelTerrain::RectSolidNonLoose(float x, float y, float w, float h) const
{
    int startX = static_cast<int>(x / scale_);
    int startY = static_cast<int>(y / scale_);
    int endX = static_cast<int>((x + w - 1) / scale_);
    int endY = static_cast<int>((y + h - 1) / scale_);

    for (int py = startY; py <= endY; ++py)
    {
        for (int px = startX; px <= endX; ++px)
        {
            if (px < 0 || py < 0 || px >= width_ || py >= height_) return true;
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            // Solid terrain blocks; settled debris (loose_) does not.
            if (solid_[idx] && !loose_[idx]) return true;
        }
    }
    return false;
}

int PixelTerrain::SuckLooseInRadius(float cx, float cy, float radius, int maxPixels,
                                    std::vector<DebrisSpawn>& outSucked)
{
    if (maxPixels <= 0) return 0;

    const float tcx = cx / static_cast<float>(scale_);
    const float tcy = cy / static_cast<float>(scale_);
    const float tr  = radius / static_cast<float>(scale_);
    const float tr2 = tr * tr;

    const int startX = std::max(0, static_cast<int>(tcx - tr));
    const int endX   = std::min(width_ - 1, static_cast<int>(tcx + tr) + 1);
    const int startY = std::max(0, static_cast<int>(tcy - tr));
    const int endY   = std::min(height_ - 1, static_cast<int>(tcy + tr) + 1);

    // Nothing to do if the bounding box is empty (empty terrain or level not
    // loaded). Avoids the vector/candidates allocation entirely in the common
    // "hoovering with no debris nearby" case.
    if (startX > endX || startY > endY) return 0;

    struct Cand { int px, py; float d2; Uint32 color; };
    std::vector<Cand> candidates;
    candidates.reserve(static_cast<std::size_t>((endX - startX + 1) * (endY - startY + 1)) / 4);

    for (int py = startY; py <= endY; ++py)
    {
        for (int px = startX; px <= endX; ++px)
        {
            const std::size_t idx = static_cast<std::size_t>(py) * width_ + px;
            if (!solid_[idx] || !loose_[idx]) continue;
            const float dx = static_cast<float>(px) - tcx;
            const float dy = static_cast<float>(py) - tcy;
            const float d2 = dx * dx + dy * dy;
            if (d2 > tr2) continue;
            candidates.push_back({px, py, d2, color_[idx]});
        }
    }

    if (candidates.empty()) return 0;

    const int wantedCount = static_cast<int>(candidates.size());
    const int count = std::min(wantedCount, maxPixels);

    // Partial sort: we only need the `count` nearest pixels, not all of them
    // ordered. std::nth_element is O(N) vs std::sort's O(N log N), which
    // matters on dense piles (hundreds of loose pixels in range).
    if (count < wantedCount)
    {
        std::nth_element(candidates.begin(), candidates.begin() + count, candidates.end(),
                         [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
    }

    for (int i = 0; i < count; ++i)
    {
        const Cand& c = candidates[static_cast<std::size_t>(i)];
        const std::size_t idx = static_cast<std::size_t>(c.py) * width_ + c.px;
        outSucked.push_back({c.px * scale_, c.py * scale_, c.color});
        solid_[idx]    = 0;
        loose_[idx]    = 0;
        hardness_[idx] = 0;
        color_[idx]    = 0;

        if (!hasDirty_)
        {
            dirtyX_ = c.px; dirtyY_ = c.py; dirtyW_ = 1; dirtyH_ = 1;
            hasDirty_ = true;
        }
        else
        {
            const int nx  = std::min(dirtyX_, c.px);
            const int ny  = std::min(dirtyY_, c.py);
            const int nx2 = std::max(dirtyX_ + dirtyW_ - 1, c.px);
            const int ny2 = std::max(dirtyY_ + dirtyH_ - 1, c.py);
            dirtyX_ = nx; dirtyY_ = ny;
            dirtyW_ = nx2 - nx + 1;
            dirtyH_ = ny2 - ny + 1;
        }
    }

    return count;
}

void PixelTerrain::RebuildTexture(SDL_Renderer* renderer)
{
    (void)renderer;
    if (texture_ == nullptr) return;
    SDL_UpdateTexture(texture_, nullptr, color_.data(), width_ * sizeof(Uint32));
}

void PixelTerrain::UpdateTextureRect(SDL_Renderer* renderer, int x, int y, int w, int h)
{
    (void)renderer; (void)x; (void)y; (void)w; (void)h;
    if (texture_ == nullptr) return;
    SDL_Rect rect{x, y, w, h};
    const Uint32* ptr = color_.data() + y * width_ + x;
    SDL_UpdateTexture(texture_, &rect, ptr, width_ * sizeof(Uint32));
}
