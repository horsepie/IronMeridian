#include "game.h"
#include "file_manager.h"
#include "player_input.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>

Game::Game() : editor_(tileMap_, pixelTerrain_)
{
}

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

    // Seed the RNG once so variant selection, pitch jitter, pickup drops,
    // and debris randomness vary across runs. Previously unseeded -> every
    // playthrough sounded and behaved identically.
    srand(static_cast<unsigned int>(SDL_GetTicks()));

    if (const char* p = SDL_GetBasePath())
    {
        basePath_ = p;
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

    window_ = SDL_CreateWindow(title_.c_str(), width_, height_, SDL_WINDOW_FULLSCREEN);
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
    SDL_SetRenderLogicalPresentation(renderer_, width_, height_, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);

    frameTarget_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888,
                                     SDL_TEXTUREACCESS_TARGET, width_, height_);
    if (frameTarget_ == nullptr)
    {
        // A null frame target breaks the logical-presentation round-trip added
        // for R1 (mouse coordinates would end up in window pixels) and makes
        // Render fall through to a half-initialised path. Fail early so the
        // failure is visible rather than producing a subtly broken game.
        SDL_Log("SDL_CreateTexture(frameTarget_) failed: %s", SDL_GetError());
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        SDL_Quit();
        return false;
    }
    SDL_SetTextureScaleMode(frameTarget_, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(frameTarget_, SDL_BLENDMODE_BLEND);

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

    // Text level files are retired; the level is generated procedurally. A
    // config seed pins the layout; otherwise a fresh seed is used each run.
    levelPaths_.clear();
    if (!hasSeed_)
    {
        levelSeed_ = static_cast<uint32_t>(SDL_GetTicks());
    }
    if (!LoadProceduralLevel())
    {
        SDL_Log("Game::Initialize: failed to generate level (seed %u)", levelSeed_);
        if (frameTarget_) { SDL_DestroyTexture(frameTarget_); frameTarget_ = nullptr; }
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        SDL_Quit();
        return false;
    }
    const std::string snd = basePath_.empty() ? "assets/sounds/" : basePath_ + "assets/sounds/";
    audio_.LoadSound("shoot", snd + "shoot.wav");
    audio_.LoadSound("shoot_1", snd + "shoot_1.wav");
    audio_.LoadSound("shoot_2", snd + "shoot_2.wav");
    audio_.LoadSound("missile", snd + "missile.wav");
    audio_.LoadSound("explosion", snd + "explosion.wav");
    audio_.LoadSound("explosion_1", snd + "explosion_1.wav");
    audio_.LoadSound("explosion_2", snd + "explosion_2.wav");
    audio_.LoadSound("pickup", snd + "pickup.wav");
    audio_.LoadSound("pickup_1", snd + "pickup_1.wav");
    audio_.LoadSound("pickup_2", snd + "pickup_2.wav");
    audio_.LoadSound("hit", snd + "hit.wav");
    audio_.LoadSound("hit_1", snd + "hit_1.wav");
    audio_.LoadSound("hit_2", snd + "hit_2.wav");
    audio_.LoadSound("footstep",   snd + "footstep.wav");
    audio_.LoadSound("jump",       snd + "jump.wav");

    // Runtime volume config. Missing file is fine — everything defaults to
    // 1.0. Editing the file mid-session takes effect within one frame; see
    // AudioManager::UpdateVolumes, called from Game::Run.
    const std::string audioCfg = basePath_.empty() ? "assets/audio.txt"
                                                  : basePath_ + "assets/audio.txt";
    audio_.LoadVolumes(audioCfg);

    // Background music (vendored libxmp handles the .xm module).
    const std::string musicPath = basePath_.empty() ? "assets/music/ambient_starfield.xm"
                                                    : basePath_ + "assets/music/ambient_starfield.xm";
    if (audio_.LoadMusic(musicPath, 30))
    {
        audio_.PlayMusic();
    }

    ResetLevel();

    // Initialize the in-game map editor.
    editor_.SetRenderContext(renderer_, font_);
    editor_.SetWindowSize(width_, height_);
    if (!editor_.LoadLevel(currentLevelPath_))
    {
        // No saved level on disk: keep the generated/procedural map. Only
        // create a blank level if there is genuinely no map (this fallback
        // must NOT clobber an existing tile map — the editor shares it).
        if (tileMap_.GetWidth() == 0 || tileMap_.GetHeight() == 0)
        {
            editor_.NewLevel(40, 24, 32);
        }
    }
    // Respawn game entities from the loaded tile map so the in-game player
    // matches the editor's tile map (avoids position jump on first editor toggle).
    SpawnEntitiesFromTileMap();

    isRunning_ = true;
    return true;
}

void Game::Run()
{
    Uint64 lastTicks = SDL_GetTicks();
    Uint64 frameCount = 0;
    float updateTimeAccum = 0.0f;
    float renderTimeAccum = 0.0f;
    const Uint64 perfFreq = SDL_GetPerformanceFrequency();

    while (isRunning_)
    {
        const Uint64 now = SDL_GetTicks();
        float deltaTime = static_cast<float>(now - lastTicks) / 1000.0f;
        lastTicks = now;
        if (deltaTime > 0.1f) deltaTime = 0.1f;

        const Uint64 uStart = SDL_GetPerformanceCounter();
        HandleEvents();
        // Poll the volume config here (not inside Update) so edits to
        // assets/audio.txt take effect while the game is paused too.
        audio_.UpdateVolumes();
        audio_.UpdateMusic();
        Update(deltaTime);
        const Uint64 uEnd = SDL_GetPerformanceCounter();

        const Uint64 rStart = SDL_GetPerformanceCounter();
        Render();
        const Uint64 rEnd = SDL_GetPerformanceCounter();

        updateTimeAccum += static_cast<float>(uEnd - uStart) * 1000.0f / static_cast<float>(perfFreq);
        renderTimeAccum += static_cast<float>(rEnd - rStart) * 1000.0f / static_cast<float>(perfFreq);
        ++frameCount;

        if (frameCount % 120 == 0)
        {
            SDL_Log("Frame profile: update=%.2fms render=%.2fms over %llu frames",
                    updateTimeAccum / static_cast<float>(frameCount),
                    renderTimeAccum / static_cast<float>(frameCount),
                    static_cast<unsigned long long>(frameCount));
            updateTimeAccum = 0.0f;
            renderTimeAccum = 0.0f;
            frameCount = 0;
        }

        SDL_Delay(1);
    }
}

bool Game::RunValidation(int frames)
{
    for (int i = 0; i < frames && isRunning_; ++i)
    {
        HandleEvents();
        audio_.UpdateVolumes();
        audio_.UpdateMusic();
        Update(0.016f);
        Render();
        SDL_Delay(1);
    }

    const bool levelOk = ValidateLevel();
    const bool frameOk = ValidateFrame();
    if (!levelOk) SDL_Log("VALIDATE: level checks FAILED");
    if (!frameOk) SDL_Log("VALIDATE: rendered frame appears BLANK");
    return levelOk && frameOk;
}

bool Game::ValidateLevel() const
{
    if (tileMap_.GetWidth() <= 0 || tileMap_.GetHeight() <= 0)
    {
        SDL_Log("VALIDATE: level has zero dimensions");
        return false;
    }

    bool hasPlayer = false;
    bool hasBoss = false;
    int ptx = -1, pty = -1, btx = -1, bty = -1;
    for (const auto& e : tileMap_.GetEntities())
    {
        if (e.type == EntityType::Player) { hasPlayer = true; ptx = e.tx; pty = e.ty; }
        if (e.type == EntityType::Boss) { hasBoss = true; btx = e.tx; bty = e.ty; }
    }
    if (!hasPlayer) { SDL_Log("VALIDATE: no player spawn"); return false; }
    if (!hasBoss) { SDL_Log("VALIDATE: no boss"); return false; }

    const int ts = tileMap_.GetTileSize();
    const SDL_FRect pbox{static_cast<float>(ptx * ts), static_cast<float>(pty * ts),
                         static_cast<float>(ts), static_cast<float>(ts)};
    if (pixelTerrain_.RectSolid(pbox.x + 2, pbox.y + 2, pbox.w - 4, pbox.h - 4))
    {
        SDL_Log("VALIDATE: player spawn is embedded in terrain");
        return false;
    }

    // Flood fill over non-indestructible tiles (destructible can be smashed).
    const int W = tileMap_.GetWidth();
    const int H = tileMap_.GetHeight();
    std::vector<char> visited(static_cast<std::size_t>(W) * H, 0);
    std::vector<int> stack;
    stack.push_back(pty * W + ptx);
    visited[stack.back()] = 1;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    while (!stack.empty())
    {
        const int idx = stack.back();
        stack.pop_back();
        const int x = idx % W;
        const int y = idx / W;
        for (int k = 0; k < 4; ++k)
        {
            const int nx = x + dx[k];
            const int ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            const int nidx = ny * W + nx;
            if (visited[nidx]) continue;
            const int t = tileMap_.GetTileRef(nx, ny).type;
            if (t == 1 || t == 4) continue;  // indestructible blocks
            visited[nidx] = 1;
            stack.push_back(nidx);
        }
    }
    if (!visited[static_cast<std::size_t>(bty) * W + btx])
    {
        SDL_Log("VALIDATE: boss is unreachable from the player spawn");
        return false;
    }

    return true;
}

bool Game::ValidateFrame()
{
    if (renderer_ == nullptr || frameTarget_ == nullptr) return false;

    SDL_SetRenderTarget(renderer_, frameTarget_);
    SDL_Rect rect{0, 0, width_, height_};
    SDL_Surface* surf = SDL_RenderReadPixels(renderer_, &rect);
    SDL_SetRenderTarget(renderer_, nullptr);
    if (surf == nullptr) return false;

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(surf->format);
    if (fmt == nullptr)
    {
        SDL_DestroySurface(surf);
        return false;
    }

    const long total = static_cast<long>(surf->w) * surf->h;
    long nonBg = 0;
    for (int y = 0; y < surf->h; ++y)
    {
        const Uint8* row = static_cast<const Uint8*>(surf->pixels) + y * surf->pitch;
        for (int x = 0; x < surf->w; ++x)
        {
            const Uint32 px = *reinterpret_cast<const Uint32*>(row + x * fmt->bytes_per_pixel);
            Uint8 r = 0, g = 0, b = 0, a = 0;
            SDL_GetRGBA(px, fmt, nullptr, &r, &g, &b, &a);
            if (std::abs(static_cast<int>(r) - 18) + std::abs(static_cast<int>(g) - 22) +
                std::abs(static_cast<int>(b) - 30) > 24)
            {
                ++nonBg;
            }
        }
    }
    SDL_DestroySurface(surf);

    const double ratio = static_cast<double>(nonBg) / static_cast<double>(total);
    SDL_Log("VALIDATE: non-background pixel ratio = %.3f", ratio);
    return ratio > 0.02;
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

    // Release renderer-owned textures BEFORE the renderer is destroyed
    player_.reset();
    enemies_.clear();
    pixelTerrain_.Shutdown();

    if (frameTarget_ != nullptr)
    {
        SDL_DestroyTexture(frameTarget_);
        frameTarget_ = nullptr;
    }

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

void Game::EnterEditor()
{
    state_ = State::Editing;
    editor_.SetEditing(true);
}

void Game::ExitEditor()
{
    SyncEditorToGame();
    state_ = State::Playing;
    editor_.SetEditing(false);
}

void Game::SpawnEntitiesFromTileMap()
{
    // Rebuild entity lists from tileMap_ entities so they appear in-game.
    enemies_.clear();
    pickups_.clear();

    // Find player start position.
    float px = static_cast<float>(tileMap_.GetTileSize()) * 2.0f;
    float py = static_cast<float>(tileMap_.GetTileSize()) * 18.0f;

    for (const auto& e : tileMap_.GetEntities())
    {
        float ex = static_cast<float>(e.tx * tileMap_.GetTileSize());
        float ey = static_cast<float>(e.ty * tileMap_.GetTileSize());

        switch (e.type)
        {
            case EntityType::Player:
                px = ex;
                py = ey;
                break;

            case EntityType::Soldier:
            case EntityType::Turret:
            case EntityType::Drone:
            case EntityType::Tank:
            case EntityType::Boss:
            {
                EnemyType et = EnemyType::Soldier;
                if (e.type == EntityType::Turret) et = EnemyType::Turret;
                else if (e.type == EntityType::Drone) et = EnemyType::Drone;
                else if (e.type == EntityType::Tank) et = EnemyType::Tank;
                else if (e.type == EntityType::Boss) et = EnemyType::Boss;
                auto enemy = std::make_unique<Enemy>(et, ex, ey);
                std::string sprite = "assets/enemy.png";
                if (et == EnemyType::Tank) sprite = "assets/tank.png";
                else if (et == EnemyType::Drone) sprite = "assets/drone.png";
                else if (e.type == EntityType::Boss) sprite = "assets/boss.png";
                bool texLoaded = false;
                const std::string prefixed = basePath_.empty() ? sprite : basePath_ + sprite;
                if (!prefixed.empty())
                    texLoaded = enemy->LoadTexture(renderer_, prefixed);
                if (!texLoaded)
                    texLoaded = enemy->LoadTexture(renderer_, sprite);
                (void)texLoaded;
                enemies_.push_back(std::move(enemy));
                // Spawn safety: never start embedded in terrain (e.g. a low
                // ceiling). Step downward until the enemy's bounds are clear.
                Enemy& spawned = *enemies_.back();
                int guard = 0;
                while (spawned.OverlapsSolid(pixelTerrain_) && guard++ < tileMap_.GetHeight())
                {
                    spawned.SetPosition(spawned.GetPosition().x,
                                        spawned.GetPosition().y + static_cast<float>(tileMap_.GetTileSize()));
                }
                break;
            }

            case EntityType::Health:
                pickups_.emplace_back(PickupType::Health, ex, ey);
                break;
            case EntityType::Ammo:
                pickups_.emplace_back(PickupType::Ammo, ex, ey);
                break;
            case EntityType::Power:
                pickups_.emplace_back(PickupType::Power, ex, ey);
                break;

            default:
                break;
        }
    }

    player_ = std::make_unique<Player>(px, py, width_, height_);

#ifdef HAVE_SDL_IMAGE
    const std::string texturePath = basePath_.empty() ? "assets/player.png" : basePath_ + "assets/player.png";
    if (!player_->LoadTexture(renderer_, texturePath))
    {
        player_->LoadTexture(renderer_, "assets/player.png");
    }
#endif

    // Align the player's feet with the bottom of the spawn tile so the sprite
    // rests on the cell floor rather than clipping into it. The tile-map
    // coordinate is the top-left of the cell; offset down by one tile and up
    // by the sprite height.
    player_->SetPosition(px, py + tileMap_.GetTileSize() - player_->GetSize().y);

    // Spawn safety: if the spawn cell has insufficient headroom (e.g. a low
    // ceiling), the player would start embedded in terrain. Step downward one
    // tile at a time until the collider is clear, bounded by the level height.
    const int ts = tileMap_.GetTileSize();
    int guard = 0;
    while (player_->OverlapsSolid(pixelTerrain_) && guard++ < tileMap_.GetHeight())
    {
        player_->SetPosition(player_->GetPosition().x, player_->GetPosition().y + static_cast<float>(ts));
    }
}

void Game::SyncEditorToGame()
{
    // Rebuild terrain from the edited tile map (no collapse, so intentional
    // floating terrain survives).
    pixelTerrain_.InitFromTileMap(tileMap_, renderer_, 2, false);
    SpawnEntitiesFromTileMap();

    cameraX_ = 0;
    cameraY_ = 0;
    score_ = 0;
    gameTime_ = 0;
    bossDefeated_ = false;
    state_ = State::Playing;
}

void Game::HandleEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        // F2 toggles editor mode at any time.
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F2)
        {
            if (state_ == State::Editing)
                ExitEditor();
            else
                EnterEditor();
            continue;
        }

        // When editing, route events to the editor first.
        if (state_ == State::Editing && editor_.HandleEvent(event))
        {
            continue;
        }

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
            else if (event.key.key == SDLK_F11)
            {
                fullscreen_ = !fullscreen_;
                SDL_SetWindowFullscreen(window_, fullscreen_);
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
                    RestartRun();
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
            if (event.button.button == SDL_BUTTON_MIDDLE) mouseMiddle_ = true;
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
        {
            SDL_ConvertEventToRenderCoordinates(renderer_, &event);
            if (event.button.button == SDL_BUTTON_LEFT) mouseLeft_ = false;
            if (event.button.button == SDL_BUTTON_RIGHT) mouseRight_ = false;
            if (event.button.button == SDL_BUTTON_MIDDLE) mouseMiddle_ = false;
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
                        RestartRun();
                    }
                    break;
                case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
                    gpDash_ = true;
                    break;
                case SDL_GAMEPAD_BUTTON_BACK:
                    if (state_ == State::GameOver || state_ == State::Victory)
                    {
                        RestartRun();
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
                case SDL_GAMEPAD_BUTTON_RIGHT_STICK: gpDash_ = false; break;
                default: break;
            }
        }
    }
}

void Game::Update(float deltaTime)
{
    if (state_ == State::Editing)
    {
        editor_.Update(deltaTime);
        return;
    }

    if (state_ != State::Playing)
    {
        return;
    }

    gameTime_ += deltaTime;
    if (screenFlash_ > 0.0f) screenFlash_ -= deltaTime;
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
    input.hoover = mouseMiddle_;
    if (keys[SDL_SCANCODE_1]) input.weaponSelect = 1;
    if (keys[SDL_SCANCODE_2]) input.weaponSelect = 2;
    if (keys[SDL_SCANCODE_3]) input.weaponSelect = 3;
    if (gpWeaponSelect_ != 0) input.weaponSelect = gpWeaponSelect_;
    gpWeaponSelect_ = 0;

    aimX = input.aimX;
    aimY = input.aimY;

    player_->HandleInput(input, deltaTime);

    if (player_->ConsumeJumpTrigger())
    {
        audio_.Play("jump", 0.5f);
    }

    // Shooting
    if (input.firePrimary)
    {
        if (player_->FirePrimary(projectilePool_, aimX, aimY))
        {
            audio_.PlayVariantPitch("shoot", 2, 0.7f, 0.10f);
            const Vec2 head = player_->GetHeadPos();
            particles_.Spawn(head.x, head.y, 0, 0, 0.08f, 255, 240, 120, 4.0f);
        }
    }
    if (input.fireSecondary)
    {
        if (player_->FireMissile(projectilePool_, aimX, aimY))
        {
            audio_.PlayPitch("missile", 0.8f, 1.0f + (static_cast<float>(rand()) / RAND_MAX - 0.5f) * 0.05f);
        }
    }

    std::vector<TerrainCarve> pendingCarves;
    player_->Update(deltaTime, pixelTerrain_, projectilePool_.GetAll(), pendingCarves);

    // Laser sight raycast: march from the head toward the aim point until the
    // first solid (terrain or debris) or live enemy, else the level edge.
    {
        const Vec2 head = player_->GetHeadPos();
        float dx = aimX - head.x;
        float dy = aimY - head.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 0.5f)
        {
            dx /= len;
            dy /= len;
            const float maxRange = std::sqrt(
                static_cast<float>(pixelTerrain_.GetPixelWidth()) * pixelTerrain_.GetPixelWidth() +
                static_cast<float>(pixelTerrain_.GetPixelHeight()) * pixelTerrain_.GetPixelHeight());
            const float step = 3.0f;
            float ex = head.x;
            float ey = head.y;
            for (float d = step; d <= maxRange; d += step)
            {
                const float px = head.x + dx * d;
                const float py = head.y + dy * d;
                bool hit = pixelTerrain_.RectSolid(px, py, 1.0f, 1.0f);
                if (!hit)
                {
                    for (auto& enemy : enemies_)
                    {
                        if (!enemy->IsAlive()) continue;
                        const SDL_FRect eb = enemy->GetBounds();
                        if (px >= eb.x && px <= eb.x + eb.w && py >= eb.y && py <= eb.y + eb.h)
                        {
                            hit = true;
                            break;
                        }
                    }
                }
                ex = px;
                ey = py;
                if (hit) break;
            }
            player_->SetLaserEnd(ex, ey);
        }
    }

    // Hoover: suck debris within radius, refill fuel, spawn visual particles
    // flying toward the player.
    std::vector<PixelTerrain::DebrisSpawn> hoovered;
    player_->UpdateHoover(deltaTime, pixelTerrain_, hoovered);
    if (!hoovered.empty())
    {
        const float pcx = player_->GetPosition().x + player_->GetSize().x / 2.0f;
        const float pcy = player_->GetPosition().y + player_->GetSize().y / 2.0f;
        constexpr float kSuctionSpeed = 1000.0f;
        for (const auto& d : hoovered)
        {
            const float dx = pcx - static_cast<float>(d.x);
            const float dy = pcy - static_cast<float>(d.y);
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len < 1.0f) continue;
            const Uint8 r = static_cast<Uint8>((d.color >> 16) & 0xFF);
            const Uint8 g = static_cast<Uint8>((d.color >> 8) & 0xFF);
            const Uint8 b = static_cast<Uint8>(d.color & 0xFF);
            // Lifetime = distance / speed so the particle always reaches the
            // player at the same frame it expires. Previously a fixed 0.15s
            // lifetime meant far-away sucked pixels (radius edge ~120px) faded
            // in mid-air before arriving.
            const float life = len / kSuctionSpeed;
            particles_.Spawn(static_cast<float>(d.x), static_cast<float>(d.y),
                             (dx / len) * kSuctionSpeed,
                             (dy / len) * kSuctionSpeed,
                             life, r, g, b, 3.0f, /*dealsDamage=*/false);
        }
    }

    // Footstep: the player sets footstepPending_ in its Update when the walk
    // animation hits frames 3 or 9; consume it here and play the sound.
    if (player_->ConsumeFootstepTrigger())
    {
        audio_.PlayVariantPitch("footstep", 2, 0.35f, 0.1f);
    }

    // Enemies
    Vec2 playerPos = player_->GetPosition();
    playerPos.x += player_->GetSize().x / 2.0f;
    playerPos.y += player_->GetSize().y / 2.0f;

    for (auto& enemy : enemies_)
    {
        if (!enemy->IsAlive()) continue;
        enemy->Update(deltaTime, playerPos, pixelTerrain_, projectilePool_, pendingCarves);
    }

    // Enemy-vs-enemy separation: stop enemies merging into a single blob.
    // Push overlapping pairs apart along the least-penetration axis (reverting
    // any push that would embed them in terrain) and slow crowded enemies.
    for (int iter = 0; iter < 2; ++iter)
    {
        for (std::size_t i = 0; i < enemies_.size(); ++i)
        {
            if (!enemies_[i]->IsAlive()) continue;
            for (std::size_t j = i + 1; j < enemies_.size(); ++j)
            {
                if (!enemies_[j]->IsAlive()) continue;
                SDL_FRect a = enemies_[i]->GetBounds();
                SDL_FRect b = enemies_[j]->GetBounds();
                SDL_FRect inter{};
                if (!SDL_GetRectIntersectionFloat(&a, &b, &inter)) continue;

                float pushX = 0.0f, pushY = 0.0f;
                if (inter.w < inter.h)
                {
                    pushX = (a.x + a.w / 2.0f < b.x + b.w / 2.0f) ? -inter.w : inter.w;
                }
                else
                {
                    pushY = (a.y + a.h / 2.0f < b.y + b.h / 2.0f) ? -inter.h : inter.h;
                }

                const Vec2 pa = enemies_[i]->GetPosition();
                const Vec2 pb = enemies_[j]->GetPosition();
                enemies_[i]->SetPosition(pa.x + pushX * 0.5f, pa.y + pushY * 0.5f);
                enemies_[j]->SetPosition(pb.x - pushX * 0.5f, pb.y - pushY * 0.5f);

                if (enemies_[i]->OverlapsSolid(pixelTerrain_)) enemies_[i]->SetPosition(pa.x, pa.y);
                if (enemies_[j]->OverlapsSolid(pixelTerrain_)) enemies_[j]->SetPosition(pb.x, pb.y);

                enemies_[i]->DampenHorizontal(0.5f);
                enemies_[j]->DampenHorizontal(0.5f);
            }
        }
    }

    // Drain entity-triggered carves into the event queue. This routes player
    // and enemy impact carving through the same TerrainCarved handler that
    // projectiles use, so debris sampling, dirty tracking, and event logging
    // are uniform.
    for (const auto& tc : pendingCarves)
    {
        GameEvent ev{};
        ev.type = GameEvent::Type::TerrainCarved;
        ev.cx = tc.cx;
        ev.cy = tc.cy;
        ev.radius = tc.radius;
        ev.radiusY = tc.radius;
        ev.power = tc.power;
        ev.shape = PixelTerrain::CarveShape::Circle;
        eventQueue_.push_back(ev);
    }

    // Projectiles
    for (auto& p : projectilePool_.GetAll())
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
            // Single carve per hit. Debris is sampled pre-carve by the
            // TerrainCarved handler, so this event is the ONLY thing that
            // destroys terrain — no second carve from the Explosion path.
            //
            // Values:
            //   bullet / laser / punch : r=12, power=1  (was r=8)
            //   missile                : r=80, power=4  (was r=16)
            GameEvent carve{};
            carve.type = GameEvent::Type::TerrainCarved;
            carve.cx = static_cast<int>(cx);
            carve.cy = static_cast<int>(cy);
            carve.power = p.GetPower();
            if (p.GetPower() >= 4)
            {
                carve.radius = 80;
                carve.radiusY = 80;
                carve.shape = PixelTerrain::CarveShape::Irregular;
            }
            else
            {
                carve.radius = 12;
                carve.radiusY = 12;
                carve.shape = PixelTerrain::CarveShape::Circle;
            }
            eventQueue_.push_back(carve);

            // Missiles: full Explosion event -> particles, explosion sound,
            // and knockback (all handled in FlushEvents).
            // Bullets: 3 spark particles, no sound, no knockback.
            if (p.GetPower() >= 4)
            {
                GameEvent explosion{};
                explosion.type = GameEvent::Type::Explosion;
                explosion.x = cx;
                explosion.y = cy;
                explosion.count = 12;
                eventQueue_.push_back(explosion);
            }
            else
            {
                // Small impact burst for bullets/lasers hitting terrain. Kept
                // deliberately tiny so the right-click rocket (big) stands out.
                GameEvent hit{};
                hit.type = GameEvent::Type::Explosion;
                hit.x = cx;
                hit.y = cy;
                hit.count = 4;
                hit.sound = false;
                hit.blastDamage = false;
                eventQueue_.push_back(hit);
            }

            // Missiles shake the camera; bullets don't.
            if (p.GetPower() >= 4)
            {
                GameEvent shake{};
                shake.type = GameEvent::Type::CameraShake;
                // magnitude is now a trauma amount (0..1). 1.0 = full shake.
                // Multiple overlapping explosions add trauma up to 1.0.
                shake.magnitude = 1.0f;
                eventQueue_.push_back(shake);
            }

            score_ += 1;
            p.SetActive(false);
            continue;
        }

        // Entity collisions
        if (p.IsFromPlayer())
        {
            // All player projectiles collide with enemies. Missiles detonate
            // with AoE blast damage; bullets/lasers are direct sparks.
            const bool isMissile = (p.GetType() == ProjectileType::Missile);
            {
                for (auto& enemy : enemies_)
                {
                    if (!enemy->IsAlive()) continue;
                    SDL_FRect eb = enemy->GetBounds();
                    SDL_FRect inter{};
                    if (SDL_GetRectIntersectionFloat(&pb, &eb, &inter))
                    {
                        enemy->TakeDamage(p.GetDamage());
                        p.SetActive(false);

                        GameEvent explosion{};
                        explosion.type = GameEvent::Type::Explosion;
                        explosion.x = pb.x;
                        explosion.y = pb.y;
                        explosion.count = isMissile ? 12 : 6;
                        explosion.sound = isMissile;
                        explosion.blastDamage = isMissile;   // missiles splash
                        eventQueue_.push_back(explosion);

                        if (isMissile)
                        {
                            GameEvent shake{};
                            shake.type = GameEvent::Type::CameraShake;
                            shake.magnitude = 1.0f;
                            eventQueue_.push_back(shake);
                        }

                    if (!enemy->IsAlive())
                    {
                        if (enemy->GetType() == EnemyType::Boss) bossDefeated_ = true;

                        score_ += 50;
                        // random pickup
                        if (rand() % 3 == 0)
                        {
                            GameEvent pickup{};
                            pickup.type = GameEvent::Type::SpawnPickup;
                            pickup.x = enemy->GetPosition().x;
                            pickup.y = enemy->GetPosition().y;
                            pickup.pickupType = PickupType::Health;
                            eventQueue_.push_back(pickup);
                        }
                        else if (rand() % 3 == 1)
                        {
                            GameEvent pickup{};
                            pickup.type = GameEvent::Type::SpawnPickup;
                            pickup.x = enemy->GetPosition().x;
                            pickup.y = enemy->GetPosition().y;
                            pickup.pickupType = PickupType::Ammo;
                            eventQueue_.push_back(pickup);
                            }

                                // Persistent dust from the corpse � lands as
                                // terrain pixels and can be sucked up by hoover.
                                const int dustCount =
                                    (enemy->GetType() == EnemyType::Boss) ? 250 : 80;
                                const float ex = enemy->GetPosition().x + enemy->GetSize().x / 2.0f;
                                const float ey = enemy->GetPosition().y + enemy->GetSize().y / 2.0f;
                                for (int i = 0; i < dustCount; ++i)
                                {
                                    float angle = (static_cast<float>(rand()) / RAND_MAX) * 6.2831853f;
                                    float speed = 20.0f + static_cast<float>(rand() % 60);
                                    float life = 0.3f + static_cast<float>(rand() % 40) / 100.0f;
                                    particles_.Spawn(ex, ey,
                                                     std::cos(angle) * speed,
                                                     std::sin(angle) * speed,
                                                     life, 160, 160, 160, 2.5f,
                                                     /*dealsDamage=*/false,
                                                     /*persistent=*/true);
                                }
                            }
                    break;
                }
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
                audio_.PlayVariantPitch("hit", 2, 0.7f, 0.08f);
                p.SetActive(false);
                GameEvent explosion{};
                explosion.type = GameEvent::Type::Explosion;
                explosion.x = pb.x;
                explosion.y = pb.y;
                explosion.count = 6;
                explosion.sound = false;   // "hit" is the only audio
                explosion.blastDamage = false;   // "hit" is the only effect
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
            audio_.PlayVariantPitch("pickup", 2, 0.6f, 0.08f);
            score_ += 10;
        }
    }

    // Particles
    particles_.Update(deltaTime, tileMap_, pixelTerrain_);

    // Debris vs entity collision: falling rubble deals light damage.
    playerBounds = player_->GetBounds();
    for (auto& p : particles_.GetParticles())
    {
        if (!p.active) continue;
        if (!p.dealsDamage) continue;   // muzzle flash & sparks are visual only
        SDL_FRect pb{ p.x, p.y, p.size, p.size };
        SDL_FRect inter{};
        if (SDL_GetRectIntersectionFloat(&pb, &playerBounds, &inter))
        {
            player_->TakeDamage(1);
            p.active = false;
            continue;
        }
        // Enemies are immune to falling debris: otherwise an enemy firing at
        // point-blank terrain would bury itself in the rubble it created.
    }

    // Convert resting debris back into terrain pixels (rubble piles up).
    const int scale = pixelTerrain_.GetScale();
    const int terrainW = pixelTerrain_.GetWidth();
    const int terrainH = pixelTerrain_.GetHeight();
    const auto& resting = particles_.GetRestingParticles();
    for (const auto& p : resting)
    {
        int px = static_cast<int>(p.x / scale);
        int py = static_cast<int>(p.y / scale);

        // Reject only truly OOB x; clamp y so bottom-edge rests still deposit.
        if (px < 0 || px >= terrainW) continue;
        if (py < 0) py = 0;
        if (py >= terrainH) py = terrainH - 1;

        // Cast down from the particle's current row to find the ground
        // surface. The deposit goes one row above it. This guarantees debris
        // always lands on the visible surface regardless of whether the
        // particle rested on it cleanly, a row above it, or tunnelled into it.
        int groundRow = py;
        while (groundRow < terrainH && !pixelTerrain_.IsSolid(px, groundRow))
        {
            ++groundRow;
        }
        const int depositRow = (groundRow > 0) ? (groundRow - 1) : 0;
        pixelTerrain_.SetPixelSolid(px, depositRow, p.r, p.g, p.b, 1);
    }
    particles_.ClearRestingParticles();

    // Cleanup inactive
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                 [](const std::unique_ptr<Enemy>& e) { return !e->IsActive(); }), enemies_.end());

    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(),
                                 [](const Pickup& p) { return !p.IsActive(); }), pickups_.end());

    FlushEvents();
    UpdateCamera(deltaTime);

    // Victory: boss defeated and player reached the extraction (far right).
    bool bossAlive = false;
    for (auto& e : enemies_) if (e->GetType() == EnemyType::Boss) bossAlive = true;
    if (!bossAlive && player_->GetPosition().x > pixelTerrain_.GetPixelWidth() - 200.0f)
    {
        state_ = State::Victory;
    }
}

void Game::FlushEvents()
{
    for (const auto& ev : eventQueue_)
    {
        switch (ev.type)
        {
            case GameEvent::Type::TerrainCarved:
            {
                // Spawn debris from pixels about to be carved (sample colors first).
                const int scale = pixelTerrain_.GetScale();
                const int tcx = ev.cx / scale;
                const int tcy = ev.cy / scale;
                const int trX = std::max(1, (ev.radius ? ev.radius : 8) / scale);
                const int trY = std::max(1, (ev.radiusY ? ev.radiusY : ev.radius) / scale);
                int spawned = 0;
                const int maxDebris = 12;
                for (int py = tcy - trY; py <= tcy + trY && spawned < maxDebris; ++py)
                {
                    for (int px = tcx - trX; px <= tcx + trX && spawned < maxDebris; ++px)
                    {
                        if (!pixelTerrain_.IsSolid(px, py)) continue;
                        const float dx = static_cast<float>(px - tcx);
                        const float dy = static_cast<float>(py - tcy);
                        const float dist = std::sqrt(dx * dx + dy * dy);
                        if (dist > static_cast<float>(std::max(trX, trY)) * 0.8f) continue;
                        const Uint32 col = pixelTerrain_.GetColor(px, py);
                        if (col == 0) continue;
                        const Uint8 r = (col >> 16) & 0xFF;
                        const Uint8 g = (col >> 8) & 0xFF;
                        const Uint8 b = col & 0xFF;
                        if (rand() % 100 > 55) continue;
                        const float vx = dx * 40.0f + static_cast<float>(rand() % 30 - 15);
                        const float vy = dy * 40.0f + static_cast<float>(rand() % 30 - 15);
                        particles_.Spawn(
                            static_cast<float>(px * scale), static_cast<float>(py * scale),
                            vx, vy, 2.5f + static_cast<float>(rand() % 100) / 100.0f,
                            r, g, b, 3.0f, true);
                        ++spawned;
                    }
                }
                pixelTerrain_.Carve(ev.cx, ev.cy, ev.radius, ev.radiusY ? ev.radiusY : ev.radius,
                                    ev.power, ev.shape);
                break;
            }
            case GameEvent::Type::Explosion:
            {
                // Previously this case carved again (at a larger radius than the caller intended) and sampled debris
                // from the surviving terrain, producing debris from indestructible walls.
                particles_.SpawnExplosion(ev.x, ev.y, ev.count);
                // Small for bullet hits, large only for missiles (count >= 12).
                const bool big = ev.count >= 12;
                const float maxRadius = big ? 36.0f : std::max(8.0f, ev.count * 2.0f);
                particles_.SpawnExplosionVisual(ev.x, ev.y, maxRadius, big);
                if (ev.count >= 12)
                {
                    screenFlash_ = screenFlashMax_;
                }
                if (ev.sound)
                {
                    audio_.Play("explosion", 0.9f);
                }

                const int exRadius = std::max(4, ev.count * 2);
                const float knockRadius = static_cast<float>(exRadius) * 1.5f;
                const auto applyKnockback = [&](Vec2 pos, Vec2 size, float& outVx, float& outVy)
                {
                    float cx2 = pos.x + size.x / 2.0f;
                    float cy2 = pos.y + size.y / 2.0f;
                    float dx2 = cx2 - ev.x;
                    float dy2 = cy2 - ev.y;
                    float dist = std::sqrt(dx2 * dx2 + dy2 * dy2);
                    if (dist <= 0.0f || dist >= knockRadius) return;
                    float force = (1.0f - dist / knockRadius) * 120.0f;
                    outVx = (dx2 / dist) * force;
                    outVy = (dy2 / dist) * force;
                };

                if (player_ && player_->IsAlive())
                {
                    float kvx = 0.0f, kvy = 0.0f;
                    applyKnockback(player_->GetPosition(), player_->GetSize(), kvx, kvy);
                    if (kvx != 0.0f || kvy != 0.0f) player_->ApplyKnockback(kvx, kvy);
                }

                for (auto& enemy : enemies_)
                {
                    if (!enemy->IsAlive()) continue;
                    float kvx = 0.0f, kvy = 0.0f;
                    applyKnockback(enemy->GetPosition(), enemy->GetSize(), kvx, kvy);
                    if (kvx != 0.0f || kvy != 0.0f) enemy->ApplyKnockback(kvx, kvy);
                }

                // Blast damage for real explosions only. Missiles detonating on
                // terrain are the only events that leave blastDamage = true.
                // Distance scaling is linear: maxDamage at the centre, 0 at
                // blastRadius. maxDamage = 80 matches Tank HP, so a Tank at the
                // impact point drops to 0 HP and dies.
                if (ev.blastDamage)
                {
                    const float blastRadius = static_cast<float>(exRadius) * 3.0f;
                    const float maxDamage = 80.0f;
                    for (auto& enemy : enemies_)
                    {
                        if (!enemy->IsAlive()) continue;
                        const float ecx = enemy->GetPosition().x + enemy->GetSize().x / 2.0f;
                        const float ecy = enemy->GetPosition().y + enemy->GetSize().y / 2.0f;
                        const float ddx = ecx - ev.x;
                        const float ddy = ecy - ev.y;
                        const float dist = std::sqrt(ddx * ddx + ddy * ddy);
                        if (dist >= blastRadius) continue;
                        const float t = 1.0f - dist / blastRadius;
                        const int damage = static_cast<int>(maxDamage * t);
                        if (damage > 0) enemy->TakeDamage(damage);
                        if (!enemy->IsAlive())
                        {
                            // Persistent dust from the corpse � lands as
                            // terrain pixels and can be sucked up by hoover.
                            const int dustCount =
                                (enemy->GetType() == EnemyType::Boss) ? 250 : 80;
                            const float ex = enemy->GetPosition().x + enemy->GetSize().x / 2.0f;
                            const float ey = enemy->GetPosition().y + enemy->GetSize().y / 2.0f;
                            for (int i = 0; i < dustCount; ++i)
                            {
                                float angle = (static_cast<float>(rand()) / RAND_MAX) * 6.2831853f;
                                float speed = 20.0f + static_cast<float>(rand() % 60);
                                float life = 0.3f + static_cast<float>(rand() % 40) / 100.0f;
                                particles_.Spawn(ex, ey,
                                                 std::cos(angle) * speed,
                                                 std::sin(angle) * speed,
                                                 life, 160, 160, 160, 2.5f,
                                                 /*dealsDamage=*/false,
                                                 /*persistent=*/true);
                            }
                        }
                    }
                }
                break;
            }
            case GameEvent::Type::SpawnPickup:
                pickups_.emplace_back(ev.pickupType, ev.x, ev.y);
                break;
            case GameEvent::Type::CameraShake:
                trauma_ = std::min(1.0f, trauma_ + ev.magnitude);
                break;
        }
    }

    // Support pass: unsupported terrain collapses into debris. Iterate until
    // stable so cascading collapses resolve in a single frame.
    auto collapseDebris = pixelTerrain_.CollapseUnsupportedIterative(10);
    for (const auto& d : collapseDebris)
    {
        if (rand() % 100 > 55) continue;
        const float vx = static_cast<float>(rand() % 60 - 30);
        const float vy = 50.0f + static_cast<float>(rand() % 40);
        particles_.Spawn(
            static_cast<float>(d.x), static_cast<float>(d.y),
            vx, vy, 3.0f + static_cast<float>(rand() % 100) / 100.0f,
            (d.color >> 16) & 0xFF, (d.color >> 8) & 0xFF, d.color & 0xFF, 3.0f, true);
    }

    eventQueue_.clear();
}

void Game::UpdateCamera(float deltaTime)
{
    if (player_ == nullptr) return;

    // Trauma decay: 1.4 per second means full trauma fades to zero over
    // ~0.7 s. Squared amplitude (below) makes the initial hit sharp and the
    // tail soft.
    trauma_ = std::max(0.0f, trauma_ - 1.4f * deltaTime);

    float pcx = player_->GetPosition().x + player_->GetSize().x / 2.0f;
    float pcy = player_->GetPosition().y + player_->GetSize().y / 2.0f;
    float aimX = mouseX_ + cameraX_;
    float aimY = mouseY_ + cameraY_;
    float targetX = pcx + (aimX - pcx) * 0.35f - width_ / 2.0f;
    float targetY = pcy + (aimY - pcy) * 0.35f - height_ / 2.0f;

    cameraX_ += (targetX - cameraX_) * 0.12f;
    cameraY_ += (targetY - cameraY_) * 0.12f;

    if (cameraX_ < 0) cameraX_ = 0;
    if (cameraY_ < 0) cameraY_ = 0;

    // Earthquake-style shake: two sine waves at different frequencies so the
    // camera wobbles rather than jittering along one axis. Amplitude is
    // trauma^2 (snappy decay). Phase accumulates every frame and wraps
    // occasionally so a very long-running session doesn't lose float precision.
    if (trauma_ > 0.0f)
    {
        const float twoPi = 6.2831853f;
        shakePhaseX_ += deltaTime * twoPi * 12.0f;
        shakePhaseY_ += deltaTime * twoPi *  9.0f;
        if (shakePhaseX_ > twoPi * 1000.0f) shakePhaseX_ -= twoPi * 1000.0f;
        if (shakePhaseY_ > twoPi * 1000.0f) shakePhaseY_ -= twoPi * 1000.0f;

        const float amp = trauma_ * trauma_ * 24.0f;
        cameraX_ += std::sin(shakePhaseX_) * amp;
        cameraY_ += std::sin(shakePhaseY_) * amp;
    }

    if (cameraX_ > pixelTerrain_.GetPixelWidth() - width_) cameraX_ = static_cast<float>(pixelTerrain_.GetPixelWidth() - width_);
    if (cameraY_ > pixelTerrain_.GetPixelHeight() - height_) cameraY_ = static_cast<float>(pixelTerrain_.GetPixelHeight() - height_);
    if (cameraX_ < 0) cameraX_ = 0;
    if (cameraY_ < 0) cameraY_ = 0;
}

void Game::Render()
{
    if (state_ == State::Editing)
    {
        editor_.Render(cameraX_, cameraY_);
        SDL_RenderPresent(renderer_);
        return;
    }

    if (frameTarget_ != nullptr)
    {
        SDL_SetRenderTarget(renderer_, frameTarget_);
        SDL_SetRenderLogicalPresentation(renderer_, width_, height_, SDL_LOGICAL_PRESENTATION_DISABLED);
    }

    SDL_SetRenderDrawColor(renderer_, 18, 22, 30, 255);
    SDL_RenderClear(renderer_);

    pixelTerrain_.Render(renderer_, cameraX_, cameraY_);

    for (auto& pk : pickups_) pk.Render(renderer_, cameraX_, cameraY_);
    for (auto& e : enemies_) e->Render(renderer_, cameraX_, cameraY_);
    for (auto& p : projectilePool_.GetAll()) p.Render(renderer_, cameraX_, cameraY_);
    if (player_) player_->Render(renderer_, cameraX_, cameraY_);
    particles_.Render(renderer_, cameraX_, cameraY_);

    // Full-screen additive flash for big explosions.
    if (screenFlash_ > 0.0f)
    {
        const float a = screenFlash_ / screenFlashMax_;
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_ADD);
        SDL_SetRenderDrawColor(renderer_, 255, 220, 160,
                               static_cast<Uint8>(120.0f * a));
        SDL_FRect full{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &full);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    RenderHUD();

    // Boss defeated: show extraction objective.
    if (state_ == State::Playing && bossDefeated_)
    {
#ifdef HAVE_SDL_TTF
        if (font_)
        {
            SDL_Color c{120, 240, 120, 255};
            SDL_Surface* s = TTF_RenderText_Blended(font_, "BOSS DEFEATED — REACH EXTRACTION", 0, c);
            if (s)
            {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, s);
                if (t)
                {
                    SDL_FRect d{(width_ - s->w) / 2.0f, (float)(height_ / 4), (float)s->w, (float)s->h};
                    SDL_RenderTexture(renderer_, t, nullptr, &d);
                    SDL_DestroyTexture(t);
                }
                SDL_DestroySurface(s);
            }
        }
#endif
    }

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

    if (frameTarget_ != nullptr)
    {
        SDL_SetRenderTarget(renderer_, nullptr);
        // Restore integer-scaled logical presentation to preserve mouse movement across different resolutions
        SDL_SetRenderLogicalPresentation(renderer_, width_, height_,
                                         SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
        SDL_SetRenderDrawColor(renderer_, 18, 22, 30, 255);
        SDL_RenderClear(renderer_);
        SDL_FRect dst{0.0f, 0.0f,
                      static_cast<float>(width_),
                      static_cast<float>(height_)};
        SDL_RenderTexture(renderer_, frameTarget_, nullptr, &dst);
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

    // Fuel bar — doubles as the "energy" resource the hover rocket consumes.
    // During overcharge maxFuel_ is doubled, so the bar correctly represents
    // 0..200 instead of 0..100 without any separate HUD element.
    // Fuel / energy bar. Fill represents 0..maxFuel_ (100 normally, 200
    // during overcharge). Overflow past maxFuel_ shows as an extra segment
    // past the bar's right edge, capped at 1� the bar width (= fuel 2� max).
    {
        const float barX = 10.0f;
        const float barY = 30.0f;
        const float barH = 10.0f;
        const float barW = 200.0f;
        const float overflowW = 100.0f;   // extension for 100..200% overflow

        const float fuelMax = player_->GetMaxFuel();
        const float fuel = player_->GetFuel();
        const float fill = (fuelMax > 0.0f)
            ? std::min(std::max(fuel / fuelMax, 0.0f), 1.0f) : 0.0f;
        const float overflow = (fuelMax > 0.0f)
            ? std::min(std::max((fuel - fuelMax) / fuelMax, 0.0f), 1.0f) : 0.0f;

        // Background
        SDL_FRect bg{barX, barY, barW, barH};
        SDL_SetRenderDrawColor(renderer_, 40, 40, 40, 255);
        SDL_RenderFillRect(renderer_, &bg);

        // Overflow slot (visible only when fuel > maxFuel_)
        if (overflow > 0.0f)
        {
            SDL_FRect obg{barX + barW, barY, overflowW, barH};
            SDL_SetRenderDrawColor(renderer_, 30, 20, 45, 255);
            SDL_RenderFillRect(renderer_, &obg);
        }

        // Primary fill (existing color logic)
        SDL_FRect fg{barX, barY, barW * fill, barH};
        const Uint64 ticks = SDL_GetTicks();
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ticks) * 0.008f);
        if (player_->IsOvercharged())
        {
            SDL_SetRenderDrawColor(renderer_,
                                   200 + static_cast<Uint8>(40 * pulse),
                                   100 + static_cast<Uint8>(100 * pulse),
                                   255, 255);
        }
        else if (player_->IsHoovering())
        {
            SDL_SetRenderDrawColor(renderer_, 100, 200, 255, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer_, 120, 180, 255, 255);
        }
        SDL_RenderFillRect(renderer_, &fg);

        // Overflow fill � bright pulsing magenta, distinct from base fill
        if (overflow > 0.0f)
        {
            SDL_FRect ofg{barX + barW, barY, overflowW * overflow, barH};
            SDL_SetRenderDrawColor(renderer_,
                                   255,
                                   100 + static_cast<Uint8>(155 * pulse),
                                   255, 255);
            SDL_RenderFillRect(renderer_, &ofg);
        }
    }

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
    const auto seedIt = values.find("seed");
    if (seedIt != values.end() && !seedIt->second.empty())
    {
        try { levelSeed_ = static_cast<uint32_t>(std::stoul(seedIt->second)); hasSeed_ = true; } catch (...) {}
    }
}

bool Game::LoadLevel(const std::string& path)
{
    std::string resolvedPath = path;
    if (!basePath_.empty() && !path.empty() && path[0] != '/' && !(path.size() > 1 && path[1] == ':'))
    {
        resolvedPath = basePath_ + path;
    }

    // TileMap::LoadFromFile opens and parses the file; a second pre-check
    // opened it twice. The error message covers both "missing" and "malformed"
    // since LoadFromFile does not distinguish them.
    if (!tileMap_.LoadFromFile(resolvedPath))
    {
        SDL_Log("LoadLevel: cannot load or parse %s", resolvedPath.c_str());
        return false;
    }
    if (!pixelTerrain_.InitFromTileMap(tileMap_, renderer_))
    {
        SDL_Log("LoadLevel: failed to build terrain for %s", resolvedPath.c_str());
        return false;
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

bool Game::LoadProceduralLevel()
{
    levelGen_.Generate(tileMap_, levelSeed_, 1);
    currentLevelPath_ = "procedural://" + std::to_string(levelSeed_);
    if (!pixelTerrain_.InitFromTileMap(tileMap_, renderer_))
    {
        SDL_Log("LoadProceduralLevel: failed to build terrain (seed %u)", levelSeed_);
        return false;
    }
    return true;
}

void Game::RestartRun()
{
    // New seed each run (simple LCG mix of the previous seed and time).
    levelSeed_ = static_cast<uint32_t>(SDL_GetTicks()) * 1664525u + levelSeed_ + 1013904223u;
    hasSeed_ = false;
    if (LoadProceduralLevel())
    {
        ResetLevel();
        state_ = State::Playing;
    }
    else
    {
        state_ = State::GameOver;
    }
}

void Game::ResetLevel()
{
    projectilePool_.Clear();
    particles_.Clear();
    SpawnEntitiesFromTileMap();

    cameraX_ = 0;
    cameraY_ = 0;
    score_ = 0;
    gameTime_ = 0;
    // Clear per-level progression state. Without this, defeating a boss on
    // level 1 leaves the "BOSS DEFEATED — REACH EXTRACTION" HUD active on
    // level 2 and after restart.
    bossDefeated_ = false;
    state_ = State::Playing;
}
