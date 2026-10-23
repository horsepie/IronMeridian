#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <vector>

#include "game_object.h"

#ifdef HAVE_SDL_TTF
#include <SDL3_ttf/SDL_ttf.h>
#endif

class Game
{
public:
    Game();
    ~Game();

    bool Initialize(const std::string& configPath);
    void Run();
    void Shutdown();

    bool IsRunning() const { return isRunning_; }

private:
    void HandleEvents();
    void Update(float deltaTime);
    void Render();
    void LoadConfig(const std::string& path);

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    bool isRunning_ = false;

    std::string title_ = "SDL3 Game Template";
    int width_ = 800;
    int height_ = 600;

    std::string basePath_;

    std::vector<std::unique_ptr<GameObject>> objects_;

    enum class State
    {
        Menu,
        Playing,
        Paused,
        GameOver
    };
    State state_ = State::Playing;

#ifdef HAVE_SDL_TTF
    TTF_Font* font_ = nullptr;
#endif
};
