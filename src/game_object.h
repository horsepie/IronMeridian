#pragma once

#include <SDL3/SDL.h>

// Base class for all game objects. Uses polymorphism for Update/Render.
class GameObject
{
public:
    virtual ~GameObject() = default;

    virtual void HandleInput(const bool* keys) { (void)keys; }
    virtual void Update(float deltaTime) = 0;
    virtual void Render(SDL_Renderer* renderer) const = 0;

    float GetX() const { return x_; }
    float GetY() const { return y_; }
    float GetWidth() const { return width_; }
    float GetHeight() const { return height_; }

protected:
    float x_ = 0.0f;
    float y_ = 0.0f;
    float width_ = 32.0f;
    float height_ = 32.0f;
};
