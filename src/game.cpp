#include "game.h"
#include "file_manager.h"
#include "player_input.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

Game::Game() = default;

Game::~Game()
{
    Shutdown();
}

bool Game::Initialize(const std::string& configPath)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
    {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    if (const char* p = SDL_GetBasePath())
    {
        basePath_ = p;
    }

    int gpCount = 0;
    SDL_JoystickID* gpIds = SDL_GetGamepads(&gpCount);
    if (gpIds != nullptr && gpCount > 0)
    {
        gamepad_ = SDL_OpenGamepad(gpIds[0]);
    }
    SDL_free(gpIds);

    LoadConfig(configPath);

    window_ = SDL_CreateWindow(title_.c_str(), width_, height_, 0);
    if (window_ == nullptr)
    {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }

    SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "nearest");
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
    SDL_SetDefaultTextureScaleMode(renderer_, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderLogicalPresentation(renderer_, 320, 240, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);

#ifdef HAVE_SDL_TTF
    if (TTF_Init())
    {
        const std::string fontPath = basePath_.empty() ? "assets/font.ttf" : basePath_ + "assets/font.ttf";
        font_ = TTF_OpenFont(fontPath.c_str(), 18);
        if (font_ == nullptr)
        {
            SDL_Log("TTF_OpenFont failed: %s", SDL_GetError());
        }
    }
#endif

#ifdef HAVE_SDL_IMAGE
    // Player texture loaded after level reset.
#endif

    levelPaths_.clear();
    levelPaths_.push_back("assets/level1.txt");
    levelPaths_.push_back("assets/level2.txt");
    LoadLevel(0);
    const std::string snd = basePath_.empty() ? "assets/sounds/" : basePath_ + "assets/sounds/";
    audio_.LoadSound("shoot", snd + "shoot.wav");
    audio_.LoadSound("missile", snd + "missile.wav");
    audio_.LoadSound("explosion", snd + "explosion.wav");
    audio_.LoadSound("pickup", snd + "pickup.wav");
    audio_.LoadSound("hit", snd + "hit.wav");

    ResetLevel();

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
        if (deltaTime > 0.1f) deltaTime = 0.1f;

        HandleEvents();
        Update(deltaTime);
        Render();

        SDL_Delay(1);
    }
}

void Game::Shutdown()
{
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

    if (gamepad_ != nullptr)
    {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
    }
    audio_.Shutdown();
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
                if (state_ == State::Playing) state_ = State::Paused;
                else if (state_ == State::Paused) state_ = State::Playing;
            }
            else if (event.key.key == SDLK_R)
            {
                if (state_ == State::GameOver || state_ == State::Victory)
                {
                    ResetLevel();
                    state_ = State::Playing;
                }
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION)
        {
            SDL_ConvertEventToRenderCoordinates(renderer_, &event);
            mouseX_ = event.motion.x;
            mouseY_ = event.motion.y;
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        {
            SDL_ConvertEventToRenderCoordinates(renderer_, &event);
            if (event.button.button == SDL_BUTTON_LEFT) mouseLeft_ = true;
            if (event.button.button == SDL_BUTTON_RIGHT) mouseRight_ = true;
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
        {
            SDL_ConvertEventToRenderCoordinates(renderer_, &event);
            if (event.button.button == SDL_BUTTON_LEFT) mouseLeft_ = false;
            if (event.button.button == SDL_BUTTON_RIGHT) mouseRight_ = false;
        }
        else if (event.type == SDL_EVENT_GAMEPAD_ADDED)
        {
            if (gamepad_ == nullptr)
            {
                gamepad_ = SDL_OpenGamepad(event.gdevice.which);
            }
        }
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED)
        {
            if (gamepad_ != nullptr && SDL_GetGamepadID(gamepad_) == event.gdevice.which)
            {
                SDL_CloseGamepad(gamepad_);
                gamepad_ = nullptr;
            }
        }
        else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
        {
            if (gamepad_ == nullptr || SDL_GetGamepadID(gamepad_) != event.gaxis.which) continue;
            float v = static_cast<float>(event.gaxis.value) / 32767.0f;
            if (v > -0.2f && v < 0.2f) v = 0.0f;
            switch (event.gaxis.axis)
            {
                case SDL_GAMEPAD_AXIS_LEFTX: gpLeftX_ = v; break;
                case SDL_GAMEPAD_AXIS_LEFTY: gpLeftY_ = v; break;
                case SDL_GAMEPAD_AXIS_RIGHTX: gpRightX_ = v; break;
                case SDL_GAMEPAD_AXIS_RIGHTY: gpRightY_ = v; break;
                default: break;
            }
        }
        else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        {
            if (gamepad_ == nullptr || SDL_GetGamepadID(gamepad_) != event.gbutton.which) continue;
            switch (event.gbutton.button)
            {
                case SDL_GAMEPAD_BUTTON_SOUTH: gpJump_ = true; break;
                case SDL_GAMEPAD_BUTTON_EAST: gpShield_ = true; break;
                case SDL_GAMEPAD_BUTTON_WEST: gpFirePrimary_ = true; break;
                case SDL_GAMEPAD_BUTTON_NORTH: gpFireSecondary_ = true; break;
                case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: gpWeaponSelect_ = (gpWeaponSelect_ <= 1) ? 3 : gpWeaponSelect_ - 1; break;
                case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: gpWeaponSelect_ = (gpWeaponSelect_ >= 3) ? 1 : gpWeaponSelect_ + 1; break;
                case SDL_GAMEPAD_BUTTON_START:
                    if (state_ == State::Playing) state_ = State::Paused;
                    else if (state_ == State::Paused) state_ = State::Playing;
                    else if (state_ == State::GameOver || state_ == State::Victory)
                    {
                        ResetLevel();
                        state_ = State::Playing;
                    }
                    break;
                case SDL_GAMEPAD_BUTTON_BACK:
                    if (state_ == State::GameOver || state_ == State::Victory)
                    {
                        ResetLevel();
                        state_ = State::Playing;
                    }
                    break;
                default: break;
            }
        }
        else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
        {
            if (gamepad_ == nullptr || SDL_GetGamepadID(gamepad_) != event.gbutton.which) continue;
            switch (event.gbutton.button)
            {
                case SDL_GAMEPAD_BUTTON_SOUTH: gpJump_ = false; break;
                case SDL_GAMEPAD_BUTTON_EAST: gpShield_ = false; break;
                case SDL_GAMEPAD_BUTTON_WEST: gpFirePrimary_ = false; break;
                case SDL_GAMEPAD_BUTTON_NORTH: gpFireSecondary_ = false; break;
                default: break;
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

    gameTime_ += deltaTime;
    if (shakeTimer_ > 0.0f) shakeTimer_ -= deltaTime;
    eventQueue_.clear();

    const bool* keys = SDL_GetKeyboardState(nullptr);

    if (player_ == nullptr || !player_->IsAlive())
    {
        state_ = State::GameOver;
        return;
    }

    PlayerInput input{};
    if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]) input.moveX -= 1.0f;
    if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) input.moveX += 1.0f;
    if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) input.moveY += 1.0f;
    input.moveX += gpLeftX_;
    input.moveY += gpLeftY_;
    if (input.moveX < -1.0f) input.moveX = -1.0f;
    if (input.moveX > 1.0f) input.moveX = 1.0f;

    // Aim: mouse by default, right stick overrides when active
    float aimX = mouseX_ + cameraX_;
    float aimY = mouseY_ + cameraY_;
    float rMag = std::sqrt(gpRightX_ * gpRightX_ + gpRightY_ * gpRightY_);
    if (rMag > 0.2f)
    {
        float pcx = player_->GetPosition().x + player_->GetSize().x / 2.0f;
        float pcy = player_->GetPosition().y + player_->GetSize().y / 2.0f;
        aimX = pcx + gpRightX_ * 200.0f;
        aimY = pcy + gpRightY_ * 200.0f;
    }
    input.aimX = aimX;
    input.aimY = aimY;
    input.firePrimary = mouseLeft_ || gpFirePrimary_;
    input.fireSecondary = mouseRight_ || gpFireSecondary_;
    input.jump = keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP] || gpJump_;
    input.dash = keys[SDL_SCANCODE_SPACE] || gpDash_;
    input.shield = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT] || gpShield_;
    if (keys[SDL_SCANCODE_1]) input.weaponSelect = 1;
    if (keys[SDL_SCANCODE_2]) input.weaponSelect = 2;
    if (keys[SDL_SCANCODE_3]) input.weaponSelect = 3;
    if (gpWeaponSelect_ != 0) input.weaponSelect = gpWeaponSelect_;
    gpWeaponSelect_ = 0;

    aimX = input.aimX;
    aimY = input.aimY;

    player_->HandleInput(input, deltaTime);

    // Shooting
    if (input.firePrimary)
    {
        player_->FirePrimary(projectiles_, aimX, aimY);
        audio_.Play("shoot");
        float pcx = player_->GetPosition().x + player_->GetSize().x / 2.0f;
        float pcy = player_->GetPosition().y + player_->GetSize().y / 2.0f;
        particles_.Spawn(pcx, pcy, 0, 0, 0.08f, 255, 240, 120, 4.0f);
    }
    if (input.fireSecondary)
    {
        player_->FireMissile(projectiles_, aimX, aimY);
        audio_.Play("missile");
    }

    player_->Update(deltaTime, pixelTerrain_, projectiles_);

    // Enemies
    Vec2 playerPos = player_->GetPosition();
    playerPos.x += player_->GetSize().x / 2.0f;
    playerPos.y += player_->GetSize().y / 2.0f;

    for (auto& enemy : enemies_)
    {
        if (!enemy.IsAlive()) continue;
        enemy.Update(deltaTime, playerPos, pixelTerrain_, projectiles_);
    }

    // Projectiles
    for (auto& p : projectiles_)
    {
        if (!p.IsActive()) continue;
        p.Update(deltaTime);

        // World bounds
        if (p.GetPosition().x < 0 || p.GetPosition().y < 0 ||
            p.GetPosition().x > pixelTerrain_.GetPixelWidth() ||
            p.GetPosition().y > pixelTerrain_.GetPixelHeight())
        {
            p.SetActive(false);
            continue;
        }

        // Pixel terrain collision
        SDL_FRect pb = p.GetBounds();
        float cx = pb.x + pb.w / 2.0f;
        float cy = pb.y + pb.h / 2.0f;
        if (pixelTerrain_.RectSolid(pb.x, pb.y, pb.w, pb.h))
        {
            GameEvent carve{};
            carve.type = GameEvent::Type::TerrainCarved;
            carve.cx = static_cast<int>(cx);
            carve.cy = static_cast<int>(cy);
            carve.radius = 12;
            carve.power = p.GetPower();
            eventQueue_.push_back(carve);

            GameEvent explosion{};
            explosion.type = GameEvent::Type::Explosion;
            explosion.x = cx;
            explosion.y = cy;
            explosion.count = 12;
            eventQueue_.push_back(explosion);

            GameEvent shake{};
            shake.type = GameEvent::Type::CameraShake;
            shake.duration = 0.12f;
            shake.magnitude = 4.0f;
            eventQueue_.push_back(shake);

            score_ += 1;
            p.SetActive(false);
            continue;
        }

        // Entity collisions
        if (p.IsFromPlayer())
        {
            for (auto& enemy : enemies_)
            {
                if (!enemy.IsAlive()) continue;
                SDL_FRect eb = enemy.GetBounds();
                SDL_FRect inter{};
                if (SDL_GetRectIntersectionFloat(&pb, &eb, &inter))
                {
                    enemy.TakeDamage(p.GetDamage());
                    p.SetActive(false);

                    GameEvent explosion{};
                    explosion.type = GameEvent::Type::Explosion;
                    explosion.x = pb.x;
                    explosion.y = pb.y;
                    explosion.count = 8;
                    eventQueue_.push_back(explosion);

                    if (!enemy.IsAlive())
                    {
                        GameEvent shake{};
                        shake.type = GameEvent::Type::CameraShake;
                        shake.duration = 0.15f;
                        shake.magnitude = 5.0f;
                        eventQueue_.push_back(shake);

                        score_ += 50;
                        // random pickup
                        if (rand() % 3 == 0)
                        {
                            GameEvent pickup{};
                            pickup.type = GameEvent::Type::SpawnPickup;
                            pickup.x = enemy.GetPosition().x;
                            pickup.y = enemy.GetPosition().y;
                            pickup.pickupType = PickupType::Health;
                            eventQueue_.push_back(pickup);
                        }
                        else if (rand() % 3 == 1)
                        {
                            GameEvent pickup{};
                            pickup.type = GameEvent::Type::SpawnPickup;
                            pickup.x = enemy.GetPosition().x;
                            pickup.y = enemy.GetPosition().y;
                            pickup.pickupType = PickupType::Ammo;
                            eventQueue_.push_back(pickup);
                        }
                    }
                    break;
                }
            }
        }
        else
        {
            SDL_FRect playerBounds = player_->GetBounds();
            SDL_FRect inter{};
            if (SDL_GetRectIntersectionFloat(&pb, &playerBounds, &inter))
            {
                player_->TakeDamage(p.GetDamage());
                audio_.Play("hit");
                p.SetActive(false);
                GameEvent explosion{};
                explosion.type = GameEvent::Type::Explosion;
                explosion.x = pb.x;
                explosion.y = pb.y;
                explosion.count = 6;
                eventQueue_.push_back(explosion);
            }
        }
    }

    // Pickups
    SDL_FRect playerBounds = player_->GetBounds();
    for (auto& pk : pickups_)
    {
        if (!pk.IsActive()) continue;
        pk.Update(deltaTime);
        SDL_FRect pkBounds = pk.GetBounds();
        SDL_FRect inter{};
        if (SDL_GetRectIntersectionFloat(&playerBounds, &pkBounds, &inter))
        {
            switch (pk.GetType())
            {
                case PickupType::Health: player_->Heal(25); break;
                case PickupType::Ammo: player_->AddAmmo(6); break;
                case PickupType::Power: player_->PowerUpWeapon(); break;
            }
            pk.SetActive(false);
            audio_.Play("pickup");
            score_ += 10;
        }
    }

    // Particles
    particles_.Update(deltaTime, tileMap_);

    // Cleanup inactive
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                 [](const Enemy& e) { return !e.IsAlive() && !e.IsActive(); }), enemies_.end());
    // Enemy::IsAlive false sets active false; remove
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                 [](const Enemy& e) { return !e.IsActive(); }), enemies_.end());

    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
                                     [](const Projectile& p) { return !p.IsActive(); }), projectiles_.end());
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(),
                                 [](const Pickup& p) { return !p.IsActive(); }), pickups_.end());

    FlushEvents();
    UpdateCamera();

    // Victory condition: no enemies and player near right end
    bool bossAlive = false;
    for (auto& e : enemies_) if (e.GetType() == EnemyType::Boss) bossAlive = true;
    if (!bossAlive && enemies_.empty() && player_->GetPosition().x > pixelTerrain_.GetPixelWidth() - 200.0f)
    {
        if (currentLevelIndex_ + 1 < static_cast<int>(levelPaths_.size()))
        {
            if (LoadLevel(currentLevelIndex_ + 1))
            {
                ResetLevel();
            }
            else
            {
                state_ = State::Victory;
            }
        }
        else
        {
            state_ = State::Victory;
        }
    }
}

void Game::FlushEvents()
{
    for (const auto& ev : eventQueue_)
    {
        switch (ev.type)
        {
            case GameEvent::Type::TerrainCarved:
                pixelTerrain_.Carve(ev.cx, ev.cy, ev.radius, ev.radius, ev.power, PixelTerrain::CarveShape::Circle);
                break;
            case GameEvent::Type::Explosion:
                particles_.SpawnExplosion(ev.x, ev.y, ev.count);
                audio_.Play("explosion");
                break;
            case GameEvent::Type::SpawnPickup:
                pickups_.emplace_back(ev.pickupType, ev.x, ev.y);
                break;
            case GameEvent::Type::CameraShake:
                shakeTimer_ = ev.duration;
                shakeMagnitude_ = ev.magnitude;
                break;
        }
    }
    eventQueue_.clear();
}

void Game::UpdateCamera()
{
    if (player_ == nullptr) return;

    float pcx = player_->GetPosition().x + player_->GetSize().x / 2.0f;
    float pcy = player_->GetPosition().y + player_->GetSize().y / 2.0f;
    float aimX = mouseX_ + cameraX_;
    float aimY = mouseY_ + cameraY_;
    float targetX = pcx + (aimX - pcx) * 0.35f - width_ / 2.0f;
    float targetY = pcy + (aimY - pcy) * 0.35f - height_ / 2.0f;

    // Smooth follow
    cameraX_ += (targetX - cameraX_) * 0.12f;
    cameraY_ += (targetY - cameraY_) * 0.12f;

    if (cameraX_ < 0) cameraX_ = 0;
    if (cameraY_ < 0) cameraY_ = 0;
    if (shakeTimer_ > 0.0f)
    {
        cameraX_ += (static_cast<float>(rand()) / RAND_MAX - 0.5f) * shakeMagnitude_;
        cameraY_ += (static_cast<float>(rand()) / RAND_MAX - 0.5f) * shakeMagnitude_;
    }

    if (cameraX_ > pixelTerrain_.GetPixelWidth() - width_) cameraX_ = static_cast<float>(pixelTerrain_.GetPixelWidth() - width_);
    if (cameraY_ > pixelTerrain_.GetPixelHeight() - height_) cameraY_ = static_cast<float>(pixelTerrain_.GetPixelHeight() - height_);
    if (cameraX_ < 0) cameraX_ = 0;
    if (cameraY_ < 0) cameraY_ = 0;
}

void Game::Render()
{
    SDL_SetRenderDrawColor(renderer_, 18, 22, 30, 255);
    SDL_RenderClear(renderer_);

    pixelTerrain_.Render(renderer_, cameraX_, cameraY_);

    for (auto& pk : pickups_) pk.Render(renderer_, cameraX_, cameraY_);
    for (auto& e : enemies_) e.Render(renderer_, cameraX_, cameraY_);
    for (auto& p : projectiles_) p.Render(renderer_, cameraX_, cameraY_);
    if (player_) player_->Render(renderer_, cameraX_, cameraY_);
    particles_.Render(renderer_, cameraX_, cameraY_);

    RenderHUD();

    if (state_ == State::Paused)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 150);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
#ifdef HAVE_SDL_TTF
        if (font_)
        {
            SDL_Color c{255, 255, 255, 255};
            SDL_Surface* s = TTF_RenderText_Blended(font_, "PAUSED", 0, c);
            if (s)
            {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
                if (t)
                {
                    SDL_FRect d{(width_ - s->w) / 2.0f, (height_ - s->h) / 2.0f, (float)s->w, (float)s->h};
                    SDL_RenderTexture(renderer_, t, nullptr, &d);
                    SDL_DestroyTexture(t);
                }
                SDL_DestroySurface(s);
            }
        }
#endif
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    if (state_ == State::GameOver)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 180);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
#ifdef HAVE_SDL_TTF
        if (font_)
        {
            SDL_Color c{255, 80, 80, 255};
            SDL_Surface* s = TTF_RenderText_Blended(font_, "GAME OVER - Press R to restart", 0, c);
            if (s)
            {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
                if (t)
                {
                    SDL_FRect d{(width_ - s->w) / 2.0f, (height_ - s->h) / 2.0f, (float)s->w, (float)s->h};
                    SDL_RenderTexture(renderer_, t, nullptr, &d);
                    SDL_DestroyTexture(t);
                }
                SDL_DestroySurface(s);
            }
        }
#endif
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    if (state_ == State::Victory)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 180);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
#ifdef HAVE_SDL_TTF
        if (font_)
        {
            SDL_Color c{120, 240, 120, 255};
            SDL_Surface* s = TTF_RenderText_Blended(font_, "MISSION COMPLETE - Press R to replay", 0, c);
            if (s)
            {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
                if (t)
                {
                    SDL_FRect d{(width_ - s->w) / 2.0f, (height_ - s->h) / 2.0f, (float)s->w, (float)s->h};
                    SDL_RenderTexture(renderer_, t, nullptr, &d);
                    SDL_DestroyTexture(t);
                }
                SDL_DestroySurface(s);
            }
        }
#endif
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    SDL_RenderPresent(renderer_);
}

void Game::RenderHUD()
{
    if (player_ == nullptr) return;

    // Health bar
    float ratio = static_cast<float>(player_->GetHealth()) / static_cast<float>(player_->GetMaxHealth());
    SDL_FRect bg{10, 10, 200, 16};
    SDL_SetRenderDrawColor(renderer_, 40, 40, 40, 255);
    SDL_RenderFillRect(renderer_, &bg);
    SDL_FRect fg{10, 10, 200 * ratio, 16};
    SDL_SetRenderDrawColor(renderer_, 80, 220, 120, 255);
    SDL_RenderFillRect(renderer_, &fg);

    // Fuel bar
    SDL_FRect fbg{10, 30, 200, 10};
    SDL_SetRenderDrawColor(renderer_, 40, 40, 40, 255);
    SDL_RenderFillRect(renderer_, &fbg);
    SDL_FRect ffg{10, 30, 200 * (player_->GetFuel() / 100.0f), 10};
    SDL_SetRenderDrawColor(renderer_, 120, 180, 255, 255);
    SDL_RenderFillRect(renderer_, &ffg);

#ifdef HAVE_SDL_TTF
    if (font_)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "Score: %d   Ammo: %d   Weapon: %s",
                      score_, player_->GetAmmo(),
                      player_->GetWeapon() == 0 ? "Vulcan" : (player_->GetWeapon() == 1 ? "Laser" : "Punch"));
        SDL_Color c{230, 230, 230, 255};
        SDL_Surface* s = TTF_RenderText_Blended(font_, buf, 0, c);
        if (s)
        {
            SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
            if (t)
            {
                SDL_FRect d{10, 46, (float)s->w, (float)s->h};
                SDL_RenderTexture(renderer_, t, nullptr, &d);
                SDL_DestroyTexture(t);
            }
            SDL_DestroySurface(s);
        }
    }
#endif
}

void Game::LoadConfig(const std::string& path)
{
    std::string resolvedPath = path;
    if (!basePath_.empty() && !path.empty() && path[0] != '/' && !(path.size() > 1 && path[1] == ':'))
    {
        resolvedPath = basePath_ + path;
    }

    // basePath_ may not be set yet if called before SDL_Init; set it here too.
    if (basePath_.empty())
    {
        if (const char* p = SDL_GetBasePath())
        {
            basePath_ = p;
        }
    }

    auto values = FileManager::ReadKeyValueFile(resolvedPath);
    if (values.empty()) return;

    const auto titleIt = values.find("title");
    if (titleIt != values.end() && !titleIt->second.empty()) title_ = titleIt->second;

    const auto widthIt = values.find("width");
    if (widthIt != values.end())
    {
        try { int v = std::stoi(widthIt->second); if (v > 0) width_ = v; } catch (...) {}
    }
    const auto heightIt = values.find("height");
    if (heightIt != values.end())
    {
        try { int v = std::stoi(heightIt->second); if (v > 0) height_ = v; } catch (...) {}
    }
}

bool Game::LoadLevel(const std::string& path)
{
    std::string resolvedPath = path;
    if (!basePath_.empty() && !path.empty() && path[0] != '/' && !(path.size() > 1 && path[1] == ':'))
    {
        resolvedPath = basePath_ + path;
    }

    std::ifstream check(resolvedPath);
    if (!check.is_open())
    {
        SDL_Log("LoadLevel: cannot open %s", resolvedPath.c_str());
        return false;
    }
    check.close();

    if (!tileMap_.LoadFromFile(resolvedPath))
    {
        SDL_Log("LoadLevel: failed to parse %s", resolvedPath.c_str());
        return false;
    }
    if (!pixelTerrain_.InitFromTileMap(tileMap_, renderer_))
    {
        SDL_Log("LoadLevel: failed to build terrain for %s", resolvedPath.c_str());
        return false;
    }

    // Parse spawns
    spawns_.clear();
    std::ifstream file(resolvedPath);
    std::string line;
    bool inSpawns = false;
    while (std::getline(file, line))
    {
        if (line == "spawns:")
        {
            inSpawns = true;
            continue;
        }
        if (!inSpawns || line.empty()) continue;

        std::istringstream iss(line);
        Spawn sp;
        if (iss >> sp.type >> sp.x >> sp.y)
        {
            if (sp.x < 0 || sp.y < 0 ||
                sp.x >= tileMap_.GetWidth() || sp.y >= tileMap_.GetHeight())
            {
                SDL_Log("LoadLevel: spawn out of bounds: %s %.0f %.0f", sp.type.c_str(), sp.x, sp.y);
                continue;
            }
            spawns_.push_back(sp);
        }
    }
    return true;
}

bool Game::LoadLevel(int index)
{
    if (index < 0 || index >= static_cast<int>(levelPaths_.size()))
    {
        SDL_Log("LoadLevel: index %d out of range", index);
        return false;
    }
    currentLevelIndex_ = index;
    return LoadLevel(levelPaths_[index]);
}

void Game::ResetLevel()
{
    enemies_.clear();
    projectiles_.clear();
    pickups_.clear();
    particles_ = ParticleSystem();

    // Player spawn
    float px = 2.0f * tileMap_.GetTileSize();
    float py = 18.0f * tileMap_.GetTileSize();
    for (auto& sp : spawns_)
    {
        if (sp.type == "player")
        {
            px = sp.x * tileMap_.GetTileSize();
            py = sp.y * tileMap_.GetTileSize();
        }
    }
    player_ = std::make_unique<Player>(px, py, width_, height_);

#ifdef HAVE_SDL_IMAGE
    const std::string texturePath = basePath_.empty() ? "assets/player.png" : basePath_ + "assets/player.png";
    player_->LoadTexture(renderer_, texturePath);
    const std::string armPath = basePath_.empty() ? "assets/arm.png" : basePath_ + "assets/arm.png";
    player_->LoadArmTexture(renderer_, armPath);
#endif

    // Enemies
    for (auto& sp : spawns_)
    {
        if (sp.type.rfind("enemy_", 0) == 0)
        {
            std::string t = sp.type.substr(6);
            EnemyType et = EnemyType::Soldier;
            if (t == "turret") et = EnemyType::Turret;
            else if (t == "drone") et = EnemyType::Drone;
            else if (t == "tank") et = EnemyType::Tank;
            else if (t == "boss") et = EnemyType::Boss;
            enemies_.emplace_back(et, sp.x * tileMap_.GetTileSize(), sp.y * tileMap_.GetTileSize());
            Enemy& e = enemies_.back();
            std::string sprite = "assets/enemy.png";
            if (et == EnemyType::Tank) sprite = "assets/tank.png";
            else if (et == EnemyType::Drone) sprite = "assets/drone.png";
            else if (et == EnemyType::Boss) sprite = "assets/boss.png";
            const std::string path = basePath_.empty() ? sprite : basePath_ + sprite;
            e.LoadTexture(renderer_, path);
        }
        else if (sp.type.rfind("pickup_", 0) == 0)
        {
            std::string t = sp.type.substr(7);
            PickupType pt = PickupType::Health;
            if (t == "ammo") pt = PickupType::Ammo;
            else if (t == "power") pt = PickupType::Power;
            pickups_.emplace_back(pt, sp.x * tileMap_.GetTileSize(), sp.y * tileMap_.GetTileSize());
        }
    }

    cameraX_ = 0;
    cameraY_ = 0;
    score_ = 0;
    gameTime_ = 0;
    state_ = State::Playing;
}
