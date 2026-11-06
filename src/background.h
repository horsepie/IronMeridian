#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <vector>

class TileMap;

// Decorative parallax backdrop: a level-sized texture of dark-blue Wang pipes.
// Pipes connect seamlessly across tile boundaries (shared edge colours) and the
// whole layer is drawn at a fraction of the camera speed for depth.
class BackgroundTerrain
{
public:
    ~BackgroundTerrain();
    void Shutdown();

    bool InitFromTileMap(const TileMap& tileMap, SDL_Renderer* renderer, int scale = 2, int theme = 0);

    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }
    int GetScale() const { return scale_; }
    int GetPixelWidth() const { return width_ * scale_; }
    int GetPixelHeight() const { return height_ * scale_; }

    void Render(SDL_Renderer* renderer, float cameraX, float cameraY);

private:
    int width_ = 0;
    int height_ = 0;
    int scale_ = 2;
    std::vector<Uint32> color_;
    SDL_Texture* texture_ = nullptr;

    void RebuildTexture(SDL_Renderer* renderer);
};