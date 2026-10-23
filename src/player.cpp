#include "player.h"

#include <SDL3/SDL.h>

Player::Player(float x, float y, int screenWidth, int screenHeight)
    : screenWidth_(screenWidth), screenHeight_(screenHeight)
{
    x_ = x;
    y_ = y;
    width_ = 32.0f;
    height_ = 32.0f;
}

Player::~Player()
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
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
        SDL_Log("IMG_LoadTexture failed: %s", SDL_GetError());
        return false;
    }

    if (texture_ != nullptr)
    {
        SDL_DestroyTexture(texture_);
    }
    texture_ = loaded;

    float w = 0.0f;
    float h = 0.0f;
    SDL_GetTextureSize(texture_, &w, &h);
    if (w > 0.0f && h > 0.0f)
    {
        width_ = w;
        height_ = h;
    }
    return true;
#else
    (void)renderer;
    (void)path;
    return false;
#endif
}

void Player::HandleInput(const bool* keys)
{
    velocityX_ = 0.0f;
    velocityY_ = 0.0f;

    if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])
    {
        velocityY_ -= speed_;
    }
    if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])
    {
        velocityY_ += speed_;
    }
    if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])
    {
        velocityX_ -= speed_;
    }
    if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT])
    {
        velocityX_ += speed_;
    }
}

void Player::Update(float deltaTime)
{
    x_ += velocityX_ * deltaTime;
    y_ += velocityY_ * deltaTime;

    // Clamp to window bounds.
    if (x_ < 0.0f)
    {
        x_ = 0.0f;
    }
    if (y_ < 0.0f)
    {
        y_ = 0.0f;
    }
    if (x_ + width_ > static_cast<float>(screenWidth_))
    {
        x_ = static_cast<float>(screenWidth_) - width_;
    }
    if (y_ + height_ > static_cast<float>(screenHeight_))
    {
        y_ = static_cast<float>(screenHeight_) - height_;
    }
}

void Player::Render(SDL_Renderer* renderer) const
{
#ifdef HAVE_SDL_IMAGE
    if (texture_ != nullptr)
    {
        SDL_FRect rect{x_, y_, width_, height_};
        SDL_RenderTexture(renderer, texture_, nullptr, &rect);
        return;
    }
#endif

    SDL_FRect rect{x_, y_, width_, height_};
    SDL_SetRenderDrawColor(renderer, 80, 200, 120, 255);
    SDL_RenderFillRect(renderer, &rect);
}
