#pragma once

#include "game_object.h"
#include <string>

#ifdef HAVE_SDL_IMAGE
#include <SDL3_image/SDL_image.h>
#endif

class Player : public GameObject
{
public:
    Player(float x, float y, int screenWidth, int screenHeight);
    ~Player() override;

    bool LoadTexture(SDL_Renderer* renderer, const std::string& path);

    void HandleInput(const bool* keys) override;
    void Update(float deltaTime) override;
    void Render(SDL_Renderer* renderer) const override;

private:
    float speed_ = 200.0f;
    float velocityX_ = 0.0f;
    float velocityY_ = 0.0f;
    int screenWidth_ = 800;
    int screenHeight_ = 600;

#ifdef HAVE_SDL_IMAGE
    SDL_Texture* texture_ = nullptr;
#endif
};
