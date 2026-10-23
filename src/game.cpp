#include "game.h"

#include <SDL3/SDL.h>

#include "file_manager.h"
#include "player.h"

Game::Game() = default;

Game::~Game()
{
    Shutdown();
}

bool Game::Initialize(const std::string& configPath)
{
    if (const char* path = SDL_GetBasePath())
    {
        basePath_ = path;
    }

    LoadConfig(configPath);

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    window_ = SDL_CreateWindow(title_.c_str(), width_, height_, 0);
    if (window_ == nullptr)
    {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }

    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (renderer_ == nullptr)
    {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        SDL_Quit();
        return false;
    }

    SDL_SetRenderVSync(renderer_, 1);
#ifdef HAVE_SDL_TTF
    if (TTF_Init())
    {
        const std::string fontPath = basePath_.empty() ? "assets/font.ttf" : basePath_ + "assets/font.ttf";
        font_ = TTF_OpenFont(fontPath.c_str(), 24);
        if (font_ == nullptr)
        {
            SDL_Log("TTF_OpenFont failed: %s", SDL_GetError());
        }
    }
    else
    {
        SDL_Log("TTF_Init failed: %s", SDL_GetError());
    }
#endif

    auto player = std::make_unique<Player>(
        static_cast<float>(width_) / 2.0f - 16.0f,
        static_cast<float>(height_) / 2.0f - 16.0f,
        width_, height_);

#ifdef HAVE_SDL_IMAGE
    const std::string texturePath = basePath_.empty() ? "assets/guy.png" : basePath_ + "assets/guy.png";
    player->LoadTexture(renderer_, texturePath);
#endif

    objects_.push_back(std::move(player));

    isRunning_ = true;
    return true;
}

void Game::Run()
{
    Uint64 lastTicks = SDL_GetTicks();

    while (isRunning_)
    {
        const Uint64 now = SDL_GetTicks();
        float deltaTime = static_cast<float>(now - lastTicks) / 1000.0f;
        lastTicks = now;

        // Cap delta time to avoid large jumps.
        if (deltaTime > 0.1f)
        {
            deltaTime = 0.1f;
        }

        HandleEvents();
        Update(deltaTime);
        Render();

        SDL_Delay(16);
    }
}

void Game::Shutdown()
{
    objects_.clear();

#ifdef HAVE_SDL_TTF
    if (font_ != nullptr)
    {
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
    TTF_Quit();
#endif

    if (renderer_ != nullptr)
    {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr)
    {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    SDL_Quit();
    isRunning_ = false;
}

void Game::HandleEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            isRunning_ = false;
        }
        else if (event.type == SDL_EVENT_KEY_DOWN)
        {
            if (event.key.key == SDLK_ESCAPE)
            {
                isRunning_ = false;
            }
            else if (event.key.key == SDLK_P)
            {
                state_ = (state_ == State::Playing) ? State::Paused : State::Playing;
            }
        }
    }
}

void Game::Update(float deltaTime)
{
    if (state_ != State::Playing)
    {
        return;
    }

    const bool* keys = SDL_GetKeyboardState(nullptr);
    for (const auto& object : objects_)
    {
        object->HandleInput(keys);
        object->Update(deltaTime);
    }
}

void Game::Render()
{
    SDL_SetRenderDrawColor(renderer_, 24, 24, 32, 255);
    SDL_RenderClear(renderer_);

    for (const auto& object : objects_)
    {
        object->Render(renderer_);
    }

#ifdef HAVE_SDL_TTF
    if (font_ != nullptr)
    {
        const char* lines[] = {"SDL3 Game Template", "WASD: move   P: pause   ESC: quit"};
        float y = 10.0f;
        SDL_Color color{230, 230, 230, 255};
        for (const char* line : lines)
        {
            SDL_Surface* surface = TTF_RenderText_Blended(font_, line, 0, color);
            if (surface != nullptr)
            {
                SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
                if (texture != nullptr)
                {
                    SDL_FRect destination{10.0f, y,
                                          static_cast<float>(surface->w),
                                          static_cast<float>(surface->h)};
                    SDL_RenderTexture(renderer_, texture, nullptr, &destination);
                    SDL_DestroyTexture(texture);
                }
                SDL_DestroySurface(surface);
            }
            y += 24.0f;
        }
    }
#endif

    if (state_ == State::Paused)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 150);
        SDL_FRect overlay{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);

#ifdef HAVE_SDL_TTF
        if (font_ != nullptr)
        {
            SDL_Color color{255, 255, 255, 255};
            SDL_Surface* surface = TTF_RenderText_Blended(font_, "Paused", 0, color);
            if (surface != nullptr)
            {
                SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
                if (texture != nullptr)
                {
                    SDL_FRect destination{
                        (static_cast<float>(width_) - static_cast<float>(surface->w)) / 2.0f,
                        (static_cast<float>(height_) - static_cast<float>(surface->h)) / 2.0f,
                        static_cast<float>(surface->w),
                        static_cast<float>(surface->h)};
                    SDL_RenderTexture(renderer_, texture, nullptr, &destination);
                    SDL_DestroyTexture(texture);
                }
                SDL_DestroySurface(surface);
            }
        }
#endif
    }

    SDL_RenderPresent(renderer_);
}

void Game::LoadConfig(const std::string& path)
{
    std::string resolvedPath = path;
    if (!basePath_.empty() && !path.empty() && path[0] != '/' && !(path.size() > 1 && path[1] == ':'))
    {
        resolvedPath = basePath_ + path;
    }

    const auto values = FileManager::ReadKeyValueFile(resolvedPath);
    if (values.empty())
    {
        return;
    }

    const auto titleIt = values.find("title");
    if (titleIt != values.end() && !titleIt->second.empty())
    {
        title_ = titleIt->second;
    }

    const auto widthIt = values.find("width");
    if (widthIt != values.end())
    {
        try
        {
            const int parsed = std::stoi(widthIt->second);
            if (parsed > 0)
            {
                width_ = parsed;
            }
        }
        catch (...)
        {
            // Keep default width on parse failure.
        }
    }

    const auto heightIt = values.find("height");
    if (heightIt != values.end())
    {
        try
        {
            const int parsed = std::stoi(heightIt->second);
            if (parsed > 0)
            {
                height_ = parsed;
            }
        }
        catch (...)
        {
            // Keep default height on parse failure.
        }
    }
}
