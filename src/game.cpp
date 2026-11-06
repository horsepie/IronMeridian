#include "game.h"
#include "decorations.h"
#include "file_manager.h"
#include "font.h"
#include "pixel.h"
#include "player_input.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace
{
    // Lighting + destructible-lamp state. Kept at file scope (not Game members)
    // so Game's size/layout stays stable.
    SDL_Texture* g_lightTarget = nullptr;
    SDL_Texture* g_lightTex = nullptr;
    float g_muzzleLight = 0.0f;
    float g_muzzleX = 0.0f;
    float g_muzzleY = 0.0f;

    struct Lamp
    {
        float x = 0.0f;
        float y = 0.0f;
        float vy = 0.0f;
        float phase = 0.0f;
        bool alive = true;
        bool falling = false;
    };
    std::vector<Lamp> g_lamps;

    // Dash bookkeeping (file scope so Game's layout stays fixed).
    bool g_wasDashing = false;
    std::vector<const Enemy*> g_dashHit;

    // Level-clear countdown (file scope to keep Game's layout fixed).
    float g_levelClearTimer = 0.0f;

    // Screen fade (0 = clear, 1 = black) for transitions, drawn dithered.
    float g_fade = 0.0f;
    float g_fadeTarget = 0.0f;
    bool g_pendingStart = false;   // fade to black, then start the run

    // Current music track: 0 = ambient, 1 = boss (file scope, layout-stable).
    int g_musicTrack = 0;

    // Title-screen psychedelic backdrop (file scope, layout-stable).
    SDL_Texture* g_titleTex = nullptr;
    std::vector<Uint32> g_titleBuf;
    float g_titleTime = 0.0f;

    // Tileable Wang pipe pattern sampled by the title (rotating/zooming view).
    std::vector<Uint32> g_pipePat;
    int g_pipeP = 0;

    // Game-feel state (file scope, layout-stable).
    float g_damageFlash = 0.0f;  // white vignette timer when the player is hit
    int g_combo = 0;             // kill-chain multiplier
    float g_comboTimer = 0.0f;   // decays the combo
    int g_highscore = 0;         // persisted best score
    int g_prevHealth = 100;      // to detect the player taking damage

    // Dash afterimage: delayed snapshots of the player during a dash.
    struct Ghost
    {
        float x = 0.0f;
        float y = 0.0f;
        int frame = 0;
        bool facingLeft = false;
        float age = 0.0f;
    };
    std::vector<Ghost> g_ghosts;

#ifdef HAVE_SDL_IMAGE
    // Shared 10-frame droid animation sheet (32px cells, 1 row), built once.
    SDL_Texture* g_droidSheet = nullptr;
    int g_droidFW = 0;
    int g_droidFH = 0;
    void BuildDroidSheet(SDL_Renderer* r, const std::string& basePath)
    {
        if (g_droidSheet != nullptr) return;
        const int N = 10;
        const int F = 20;
        g_droidSheet = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_TARGET, N * F, F);
        if (g_droidSheet == nullptr) return;
        SDL_SetTextureScaleMode(g_droidSheet, SDL_SCALEMODE_NEAREST);
        SDL_Texture* prev = SDL_GetRenderTarget(r);
        SDL_SetRenderTarget(r, g_droidSheet);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        for (int i = 0; i < N; ++i)
        {
            const std::string p = basePath.empty()
                ? "assets/enemy/droid" + std::to_string(i + 1) + ".png"
                : basePath + "assets/enemy/droid" + std::to_string(i + 1) + ".png";
            SDL_Texture* t = IMG_LoadTexture(r, p.c_str());
            if (t != nullptr)
            {
                SDL_FRect d{static_cast<float>(i * F), 0.0f,
                            static_cast<float>(F), static_cast<float>(F)};
                SDL_RenderTexture(r, t, nullptr, &d);
                SDL_DestroyTexture(t);
            }
        }
        SDL_SetRenderTarget(r, prev);
        g_droidFW = F;
        g_droidFH = F;
    }
#endif

    // Shared boss animation sheet (33 frames) and death sheet (11 frames).
    SDL_Texture* g_bossSheet = nullptr;
    int g_bossFW = 0, g_bossFH = 0;
    SDL_Texture* g_bossDeathSheet = nullptr;
    SDL_Texture* g_bossDeathTex = nullptr;   // hue-shifted per stage
    int g_bossDeathFW = 0, g_bossDeathFH = 0;

    SDL_Texture* BuildSheet(SDL_Renderer* r, const std::string& basePath,
                            const std::string& dir, const std::string& prefix,
                            int start, int count, int cellW, int cellH)
    {
        SDL_Texture* sheet = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                               SDL_TEXTUREACCESS_TARGET, count * cellW, cellH);
        if (sheet == nullptr) return nullptr;
        SDL_SetTextureScaleMode(sheet, SDL_SCALEMODE_NEAREST);
        SDL_Texture* prev = SDL_GetRenderTarget(r);
        SDL_SetRenderTarget(r, sheet);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        for (int i = 0; i < count; ++i)
        {
            const std::string p = basePath.empty()
                ? dir + prefix + std::to_string(start + i) + ".png"
                : basePath + dir + prefix + std::to_string(start + i) + ".png";
            SDL_Texture* t = IMG_LoadTexture(r, p.c_str());
            if (t != nullptr)
            {
                SDL_FRect d{static_cast<float>(i * cellW), 0.0f,
                            static_cast<float>(cellW), static_cast<float>(cellH)};
                SDL_RenderTexture(r, t, nullptr, &d);
                SDL_DestroyTexture(t);
            }
        }
        SDL_SetRenderTarget(r, prev);
        return sheet;
    }

    void BuildBossSheets(SDL_Renderer* r, const std::string& basePath)
    {
        if (g_bossSheet == nullptr)
        {
            g_bossSheet = BuildSheet(r, basePath, "assets/boss/", "harboss", 1, 33, 100, 58);
            g_bossFW = 100;
            g_bossFH = 58;
        }
        if (g_bossDeathSheet == nullptr)
        {
            g_bossDeathSheet = BuildSheet(r, basePath, "assets/boss_die/", "harboss", 2, 11, 150, 86);
            g_bossDeathFW = 150;
            g_bossDeathFH = 86;
        }
    }

    struct BossDeath
    {
        bool active = false;
        int frame = 0;
        float timer = 0.0f;
        float x = 0.0f;   // top-right anchor (world)
        float y = 0.0f;
    };
    BossDeath g_bossDeath;

    void DrawFadeOverlay(SDL_Renderer* r, int w, int h, float fade)
    {
        if (fade <= 0.0f) return;
        static const int kBayer[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        constexpr int px = 2;
        for (int y = 0; y < h; y += px)
        {
            for (int x = 0; x < w; x += px)
            {
                const float th = (static_cast<float>(kBayer[((y / px) & 3) * 4 + ((x / px) & 3)]) + 0.5f) / 16.0f;
                if (th >= fade) continue;
                SDL_FRect c{static_cast<float>(x), static_cast<float>(y),
                            static_cast<float>(px), static_cast<float>(px)};
                SDL_RenderFillRect(r, &c);
            }
        }
    }

    static void UpdateHighScore(const std::string& basePath, int score)
    {
        if (score <= g_highscore) return;
        g_highscore = score;
        const std::string hp = basePath.empty() ? "assets/highscore.txt"
                                                : basePath + "assets/highscore.txt";
        std::ofstream f(hp);
        if (f) f << score;
    }

    void HSVtoRGB(float h, float s, float v, Uint8& r, Uint8& g, Uint8& b)
    {
        h -= std::floor(h);
        const float i = std::floor(h * 6.0f);
        const float f = h * 6.0f - i;
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - f * s);
        const float t = v * (1.0f - (1.0f - f) * s);
        float rr = v, gg = p, bb = p;
        switch (static_cast<int>(i) % 6)
        {
            case 0: rr = v; gg = t; bb = p; break;
            case 1: rr = q; gg = v; bb = p; break;
            case 2: rr = p; gg = v; bb = t; break;
            case 3: rr = p; gg = q; bb = v; break;
            case 4: rr = t; gg = p; bb = v; break;
            default: rr = v; gg = p; bb = q; break;
        }
        r = static_cast<Uint8>(rr * 255.0f);
        g = static_cast<Uint8>(gg * 255.0f);
        b = static_cast<Uint8>(bb * 255.0f);
    }

    static float RGBtoHue(Uint8 r, Uint8 g, Uint8 b)
    {
        const float rf = r / 255.0f, gf = g / 255.0f, bf = b / 255.0f;
        const float mx = std::max(rf, std::max(gf, bf));
        const float mn = std::min(rf, std::min(gf, bf));
        const float d = mx - mn;
        if (d < 1e-6f) return 0.0f;
        float h;
        if (mx == rf) h = (gf - bf) / d;
        else if (mx == gf) h = 2.0f + (bf - rf) / d;
        else h = 4.0f + (rf - gf) / d;
        h /= 6.0f;
        if (h < 0.0f) h += 1.0f;
        return h;
    }

    // Build a tileable P×P Wang pipe pattern (dark-blue conduits) once.
    static void BuildPipePattern(int P, int tile, const SDL_PixelFormatDetails* fmt,
                                 std::vector<Uint32>& out)
    {
        out.assign(static_cast<std::size_t>(P) * P, 0);
        const Uint8 base[3] = {18, 22, 30};
        const Uint8 body[3] = {34, 46, 66};
        const Uint8 high[3] = {58, 76, 104};
        const Uint8 line[3] = {9, 12, 18};
        for (int i = 0; i < P * P; ++i)
        {
            out[i] = SDL_MapRGBA(fmt, nullptr, base[0], base[1], base[2], 255);
        }
        const int r = 1;
        for (int ty = 0; ty < P / tile; ++ty)
        {
            for (int tx = 0; tx < P / tile; ++tx)
            {
                const int mask = EdgeColorH(tx, ty)
                               | (EdgeColorV(tx + 1, ty) << 1)
                               | (EdgeColorH(tx, ty + 1) << 2)
                               | (EdgeColorV(tx, ty) << 3);
                const int cx = tile / 2, cy = tile / 2;
                auto isPipe = [&](int lx, int ly) -> bool {
                    if (lx < 0 || ly < 0 || lx >= tile || ly >= tile) return false;
                    const int dx = std::abs(lx - cx), dy = std::abs(ly - cy);
                    const bool hub = (dx <= r) && (dy <= r);
                    const bool lft = (mask & 8) && (lx <= cx) && (dy <= r);
                    const bool rgt = (mask & 2) && (lx >= cx) && (dy <= r);
                    const bool top = (mask & 1) && (ly <= cy) && (dx <= r);
                    const bool bot = (mask & 4) && (ly >= cy) && (dx <= r);
                    return hub || lft || rgt || top || bot;
                };
                for (int py = 0; py < tile; ++py)
                {
                    for (int px = 0; px < tile; ++px)
                    {
                        const int gx = tx * tile + px;
                        const int gy = ty * tile + py;
                        Uint8 cr = base[0], cg = base[1], cb = base[2];
                        if (isPipe(px, py))
                        {
                            if (py == cy - r || px == cx - r) { cr = high[0]; cg = high[1]; cb = high[2]; }
                            else { cr = body[0]; cg = body[1]; cb = body[2]; }
                        }
                        else if (isPipe(px - 1, py) || isPipe(px + 1, py) ||
                                 isPipe(px, py - 1) || isPipe(px, py + 1))
                        {
                            cr = line[0]; cg = line[1]; cb = line[2];
                        }
                        out[static_cast<std::size_t>(gy) * P + gx] =
                            SDL_MapRGBA(fmt, nullptr, cr, cg, cb, 255);
                    }
                }
            }
        }
    }
}
#include <memory>

Game::Game() : editor_(tileMap_, pixelTerrain_)
{
}

Game::~Game()
{
    Shutdown();
}

bool Game::Initialize(const std::string& configPath, bool headless)
{
    headless_ = headless;

    // Headless (smoke/validate) skips audio: the dummy audio driver has no
    // device and its mixing path is unnecessary for the render/level checks.
    Uint32 initFlags = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
    if (!headless_) initFlags |= SDL_INIT_AUDIO;
    if (!SDL_Init(initFlags))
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

    {
        const std::string hp = basePath_.empty() ? "assets/highscore.txt"
                                                : basePath_ + "assets/highscore.txt";
        std::ifstream f(hp);
        if (f) f >> g_highscore;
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

    // Dynamic lighting: a full-res light buffer (composited with MULTIPLY) and
    // a reusable soft radial "cookie" texture blitted additively per light.
    if (!headless_)
    {
    g_lightTarget = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888,
                                     SDL_TEXTUREACCESS_TARGET, width_, height_);
    // The light buffer is composited with MULTIPLY; this must be the texture's
    // own blend mode (SDL_RenderTexture ignores the renderer draw blend).
    if (g_lightTarget != nullptr)
    {
        SDL_SetTextureBlendMode(g_lightTarget, SDL_BLENDMODE_MUL);
        SDL_SetTextureScaleMode(g_lightTarget, SDL_SCALEMODE_NEAREST);
    }
    g_lightTex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888,
                                  SDL_TEXTUREACCESS_STREAMING, 64, 64);
    if (g_lightTex != nullptr)
    {
        SDL_SetTextureBlendMode(g_lightTex, SDL_BLENDMODE_ADD);
        SDL_SetTextureScaleMode(g_lightTex, SDL_SCALEMODE_LINEAR);
        constexpr int N = 64;
        std::vector<Uint32> px(static_cast<std::size_t>(N) * N);
        const SDL_PixelFormatDetails* lf = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888);
        for (int y = 0; y < N; ++y)
        {
            for (int x = 0; x < N; ++x)
            {
                const float nx = (x + 0.5f) / N * 2.0f - 1.0f;
                const float ny = (y + 0.5f) / N * 2.0f - 1.0f;
                const float d = std::sqrt(nx * nx + ny * ny);
                float a = 1.0f - d;
                if (a < 0.0f) a = 0.0f;
                a *= a;  // soft quadratic falloff
                px[static_cast<std::size_t>(y) * N + x] =
                    SDL_MapRGBA(lf, nullptr, 255, 255, 255, static_cast<Uint8>(a * 255.0f));
            }
        }
        SDL_UpdateTexture(g_lightTex, nullptr, px.data(), N * sizeof(Uint32));
    }
    }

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
    if (!headless_)
    {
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
    }

    // Runtime volume config. Missing file is fine — everything defaults to
    // 1.0. Editing the file mid-session takes effect within one frame; see
    // AudioManager::UpdateVolumes, called from Game::Run.
    if (!headless_)
    {
        const std::string audioCfg = basePath_.empty() ? "assets/audio.txt"
                                                      : basePath_ + "assets/audio.txt";
        audio_.LoadVolumes(audioCfg);
    }

    // Background music (vendored libxmp handles the .xm module).
    if (!headless_)
    {
        const std::string musicPath = basePath_.empty() ? "assets/music/ambient_starfield.xm"
                                                        : basePath_ + "assets/music/ambient_starfield.xm";
        if (audio_.LoadMusic(musicPath, 30))
        {
            audio_.PlayMusic();
        }
    }

    ResetLevel();

    // Initialize the in-game map editor.
    editor_.SetRenderContext(renderer_);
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
    // Show the title screen on a real run; headless (smoke) starts playing.
    state_ = headless_ ? State::Playing : State::Title;
    // Fade in from black when the game starts.
    if (!headless_)
    {
        g_fade = 1.0f;
        g_fadeTarget = 0.0f;
    }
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

    // The boss spawn tile must be within the level and sit in open space (the
    // generator places it in the last spine room's floor row).
    if (btx < 0 || bty < 0 || btx >= W || bty >= H)
    {
        SDL_Log("VALIDATE: boss spawn tile is out of bounds (%d,%d)", btx, bty);
        return false;
    }
    if (tileMap_.IsSolid(btx, bty) || tileMap_.IsSolid(btx, bty - 1))
    {
        SDL_Log("VALIDATE: boss spawn tile is embedded in terrain");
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
    const double ratio = static_cast<double>(nonBg) / static_cast<double>(total);
    SDL_Log("VALIDATE: non-background pixel ratio = %.3f", ratio);

    SDL_DestroySurface(surf);
    return ratio > 0.02;
}

void Game::Shutdown()
{
    // Release renderer-owned textures BEFORE the renderer is destroyed
    player_.reset();
    enemies_.clear();
    pixelTerrain_.Shutdown();
    background_.Shutdown();
    ClearDecorations();

    if (frameTarget_ != nullptr)
    {
        SDL_DestroyTexture(frameTarget_);
        frameTarget_ = nullptr;
    }
    if (g_lightTarget != nullptr)
    {
        SDL_DestroyTexture(g_lightTarget);
        g_lightTarget = nullptr;
    }
    if (g_lightTex != nullptr)
    {
        SDL_DestroyTexture(g_lightTex);
        g_lightTex = nullptr;
    }
    if (g_titleTex != nullptr)
    {
        SDL_DestroyTexture(g_titleTex);
        g_titleTex = nullptr;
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
                if (et == EnemyType::Boss)
                {
                    BuildBossSheets(renderer_, basePath_);
                    enemy->SetAnimation(renderer_, g_bossSheet, 33, g_bossFW, g_bossFH, 200.0f, 116.0f);
                    enemy->SetJet(true);
                    // Spawn suspended in the middle of its room.
                    const int ts = tileMap_.GetTileSize();
                    for (const auto& r : GetGeneratedRooms())
                    {
                        if (e.tx < r.x || e.tx >= r.x + r.w || e.ty < r.y || e.ty >= r.y + r.h) continue;
                        const float ccx = static_cast<float>(r.x + r.w / 2) * ts;
                        const float ccy = static_cast<float>(r.y + r.h / 2) * ts;
                        enemy->SetPosition(ccx - 100.0f, ccy - 58.0f);
                        break;
                    }
                    // Hue-shifted death clip (same colourisation as the boss).
                    static const float kHue[5] = {0.25f, 0.55f, 0.78f, 0.02f, 0.45f};
                    if (g_bossDeathTex != nullptr) { SDL_DestroyTexture(g_bossDeathTex); g_bossDeathTex = nullptr; }
                    g_bossDeathTex = MakeHueShifted(renderer_, g_bossDeathSheet, kHue[currentLevelIndex_ % 5], 1.0f);
                }
                else if (et == EnemyType::Soldier || et == EnemyType::Drone)
                {
                    BuildDroidSheet(renderer_, basePath_);
                    enemy->SetAnimation(renderer_, g_droidSheet, 10, g_droidFW, g_droidFH, 40.0f, 40.0f);
                    enemy->SetJet(true);
                }
                else
                {
                    enemy->SetJet(false);
                    std::string sprite = "assets/tank.png";
                    bool texLoaded = false;
                    const std::string prefixed = basePath_.empty() ? sprite : basePath_ + sprite;
                    if (!prefixed.empty())
                        texLoaded = enemy->LoadTexture(renderer_, prefixed);
                    if (!texLoaded)
                        texLoaded = enemy->LoadTexture(renderer_, sprite);
                    (void)texLoaded;
                }
                enemies_.push_back(std::move(enemy));
                Enemy& spawned = *enemies_.back();
                if (spawned.GetType() == EnemyType::Boss)
                {
                    spawned.SetMaxHealth(250 + 75 * currentLevelIndex_);
                }
                // Per-level palette: true hue shift of the sprite (default
                // orange → green in stage 1, then a new hue each stage).
                {
                    static const float kHue[5] = {0.25f, 0.55f, 0.78f, 0.02f, 0.45f};
                    // Drones are a touch darker than the other droids.
                    const float vscale = (et == EnemyType::Drone) ? 0.8f : 1.0f;
                    spawned.SetHueShift(renderer_, kHue[currentLevelIndex_ % 5], vscale);
                    spawned.ScaleFireRate(1.0f + 0.12f * static_cast<float>(currentLevelIndex_));
                }

                const float ts = static_cast<float>(tileMap_.GetTileSize());
                const Vec2 es = spawned.GetSize();
                const float maxX = static_cast<float>(pixelTerrain_.GetPixelWidth()) - es.x;
                const float maxY = static_cast<float>(pixelTerrain_.GetPixelHeight()) - es.y;
                if (spawned.GetType() == EnemyType::Boss)
                {
                    // Boss already spawned mid-room; just clamp within the level.
                    float bx = spawned.GetPosition().x;
                    float by = spawned.GetPosition().y;
                    if (bx < 0.0f) bx = 0.0f;
                    if (by < 0.0f) by = 0.0f;
                    if (bx > maxX) bx = maxX;
                    if (by > maxY) by = maxY;
                    spawned.SetPosition(bx, by);
                }
                else
                {
                    // Bottom-align to the spawn tile so a tall enemy rests on the
                    // floor instead of spawning embedded, then clamp.
                    float sx = ex;
                    float sy = ey + ts - es.y;
                    if (sx < 0.0f) sx = 0.0f;
                    if (sy < 0.0f) sy = 0.0f;
                    if (sx > maxX) sx = maxX;
                    if (sy > maxY) sy = maxY;
                    spawned.SetPosition(sx, sy);

                    // Spawn safety: step downward until the bounds are clear.
                    int guard = 0;
                    while (spawned.OverlapsSolid(pixelTerrain_) && guard++ < tileMap_.GetHeight())
                    {
                        spawned.SetPosition(spawned.GetPosition().x,
                                            spawned.GetPosition().y + ts);
                    }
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
        // Title screen: ESC quits, any other key / gamepad button starts.
        if (state_ == State::Title)
        {
            if (event.type == SDL_EVENT_QUIT)
            {
                isRunning_ = false;
                continue;
            }
            if (event.type == SDL_EVENT_KEY_DOWN)
            {
                if (event.key.key == SDLK_ESCAPE) isRunning_ = false;
                else { g_pendingStart = true; g_fadeTarget = 1.0f; }
                continue;
            }
            if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
            {
                g_pendingStart = true;
                g_fadeTarget = 1.0f;
                continue;
            }
            continue;
        }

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
                case SDL_GAMEPAD_BUTTON_WEST: gpFirePrimary_ = true; break;
                case SDL_GAMEPAD_BUTTON_NORTH: gpFireSecondary_ = true; break;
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
    // Screen fade animation (runs in every state).
    if (g_fade < g_fadeTarget)
    {
        g_fade += 2.5f * deltaTime;
        if (g_fade > g_fadeTarget) g_fade = g_fadeTarget;
    }
    else if (g_fade > g_fadeTarget)
    {
        g_fade -= 2.5f * deltaTime;
        if (g_fade < g_fadeTarget) g_fade = g_fadeTarget;
    }

    // Advance the boss death animation (plays once).
    if (g_bossDeath.active)
    {
        g_bossDeath.timer += deltaTime;
        const int f = static_cast<int>(g_bossDeath.timer / 0.09f);
        if (f >= 11) g_bossDeath.active = false;
        else g_bossDeath.frame = f;
    }

    // Start the run only once the screen has fully faded to black, so the
    // camera snap onto the player is hidden.
    if (g_pendingStart && g_fade >= 1.0f)
    {
        g_pendingStart = false;
        state_ = State::Playing;
        if (player_ != nullptr)
        {
            const float cx = player_->GetPosition().x + player_->GetSize().x * 0.5f - width_ * 0.5f;
            const float cy = player_->GetPosition().y + player_->GetSize().y * 0.5f - height_ * 0.5f;
            cameraX_ = std::max(0.0f, std::min(cx, static_cast<float>(pixelTerrain_.GetPixelWidth() - width_)));
            cameraY_ = std::max(0.0f, std::min(cy, static_cast<float>(pixelTerrain_.GetPixelHeight() - height_)));
        }
        g_fade = 1.0f;
        g_fadeTarget = 0.0f;   // fade in from black
    }

    if (state_ == State::Title)
    {
        g_titleTime += deltaTime;
        return;
    }

    if (state_ == State::Editing)
    {
        editor_.Update(deltaTime);
        return;
    }

    if (state_ == State::LevelCleared)
    {
        // Keep the world running so the boss death animation is visible.
        g_levelClearTimer -= deltaTime;
        if (g_levelClearTimer <= 0.0f)
        {
            AdvanceStage();
            return;
        }
    }

    if (state_ != State::Playing && state_ != State::LevelCleared)
    {
        return;
    }

    gameTime_ += deltaTime;
    if (screenFlash_ > 0.0f) screenFlash_ -= deltaTime;
    if (g_muzzleLight > 0.0f) g_muzzleLight -= deltaTime;
    if (g_damageFlash > 0.0f) g_damageFlash -= deltaTime;
    if (g_comboTimer > 0.0f) { g_comboTimer -= deltaTime; if (g_comboTimer <= 0.0f) g_combo = 0; }
    UpdateLamps(deltaTime);
    eventQueue_.clear();

    const bool* keys = SDL_GetKeyboardState(nullptr);

    if (player_ == nullptr || !player_->IsAlive())
    {
        UpdateHighScore(basePath_, score_);
        state_ = State::GameOver;
        g_fadeTarget = 1.0f;   // fade to black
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
    input.hoover = mouseMiddle_;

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
            g_muzzleLight = 0.06f;
            g_muzzleX = head.x;
            g_muzzleY = head.y;
        }
    }
    if (input.fireSecondary)
    {
        if (player_->FireMissile(projectilePool_, aimX, aimY))
        {
            audio_.PlayPitch("missile", 0.8f, 1.0f + (static_cast<float>(rand()) / RAND_MAX - 0.5f) * 0.05f);
            const Vec2 head = player_->GetHeadPos();
            g_muzzleLight = 0.08f;
            g_muzzleX = head.x;
            g_muzzleY = head.y;
        }
    }

    std::vector<TerrainCarve> pendingCarves;
    player_->Update(deltaTime, pixelTerrain_, projectilePool_.GetAll(), pendingCarves);

    // Player hurt feedback: white flash, camera punch, combo break.
    if (player_->GetHealth() < g_prevHealth)
    {
        g_damageFlash = 0.4f;
        trauma_ = std::min(1.0f, trauma_ + 0.4f);
        g_combo = 0;
        g_comboTimer = 0.0f;
    }
    g_prevHealth = player_->GetHealth();

    // Dash afterimage: age snapshots and capture the current pose mid-dash.
    for (auto& g : g_ghosts) g.age += deltaTime;
    g_ghosts.erase(std::remove_if(g_ghosts.begin(), g_ghosts.end(),
                                  [](const Ghost& g) { return g.age > 0.20f; }),
                   g_ghosts.end());
    if (player_->IsDashing())
    {
        const Vec2 pp = player_->GetPosition();
        g_ghosts.push_back({pp.x, pp.y, player_->GetFrame(),
                            player_->GetFacing() < 0.0f, 0.0f});
    }

    // Dash: on collision (wall or enemy) detonate an explosion that carves
    // terrain and damages enemies but never hurts or shoves the player.
    {
        const bool dashing = player_->IsDashing();
        if (dashing)
        {
            if (!g_wasDashing)
            {
                g_dashHit.clear();
                audio_.PlayPitch("jump", 0.6f, 0.65f);
            }

            const Vec2 pp = player_->GetPosition();
            const Vec2 ps = player_->GetSize();
            const float pcx = pp.x + ps.x * 0.5f;
            const float pcy = pp.y + ps.y * 0.5f;

            auto dashBlast = [&](float bx, float by) {
                TerrainCarve tc{};
                tc.cx = static_cast<int>(bx);
                tc.cy = static_cast<int>(by);
                tc.radius = 40;
                tc.power = 4;
                pendingCarves.push_back(tc);

                GameEvent boom{};
                boom.type = GameEvent::Type::Explosion;
                boom.x = bx;
                boom.y = by;
                boom.count = 24;
                boom.sound = true;
                boom.blastDamage = true;   // hurts enemies only
                boom.knockPlayer = false;  // ...and never the player
                eventQueue_.push_back(boom);
            };

            // Wall collision during the dash.
            if (player_->ConsumeDashCollision())
            {
                dashBlast(pcx, pcy);
            }

            // Enemy collision: damage once each per dash, with a blast.
            const SDL_FRect pbox{pp.x, pp.y, ps.x, ps.y};
            for (auto& e : enemies_)
            {
                if (!e->IsAlive()) continue;
                bool already = false;
                for (const Enemy* h : g_dashHit)
                {
                    if (h == e.get()) { already = true; break; }
                }
                if (already) continue;
                SDL_FRect eb = e->GetBounds();
                SDL_FRect inter{};
                if (SDL_GetRectIntersectionFloat(&pbox, &eb, &inter))
                {
                    e->TakeDamage(30);
                    if (!e->IsAlive())
                    {
                        EnemyDeathFX(eb.x + eb.w * 0.5f, eb.y + eb.h * 0.5f);
                    }
                    e->ApplyKnockback((eb.x + eb.w * 0.5f < pcx ? -1.0f : 1.0f) * 220.0f, -80.0f);
                    trauma_ = std::min(1.0f, trauma_ + 0.25f);
                    g_dashHit.push_back(e.get());
                    dashBlast(eb.x + eb.w * 0.5f, eb.y + eb.h * 0.5f);
                }
            }
        }
        g_wasDashing = dashing;
    }

    // Flying (jetpack/hover) FX: warm thruster flame streaming from the feet.
    if (player_->IsFlying())
    {
        const Vec2 pp = player_->GetPosition();
        const Vec2 ps = player_->GetSize();
        const float fx = pp.x + ps.x * 0.5f;
        const float fy = pp.y + ps.y - 2.0f;
        for (int i = 0; i < 2; ++i)
        {
            const float vx = static_cast<float>(rand() % 60 - 30);
            const float vy = 80.0f + static_cast<float>(rand() % 80);
            const float life = 0.16f + static_cast<float>(rand() % 10) / 100.0f;
            particles_.Spawn(fx + static_cast<float>(rand() % 10 - 5), fy,
                             vx, vy, life,
                             255, static_cast<Uint8>(150 + rand() % 70), 60, 3.0f,
                             false, false, true);
        }
    }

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
        if (enemy->ConsumeFired())
        {
            audio_.PlayVariantPitch("shoot", 2, 0.12f);
        }
        // Suspended droids emit a jet/thruster flame from their feet (visual only).
        if (enemy->HasJet())
        {
            const Vec2 ep = enemy->GetPosition();
            const Vec2 es = enemy->GetSize();
            particles_.Spawn(ep.x + es.x * 0.5f - 1.0f + static_cast<float>(rand() % 8 - 4),
                             ep.y + es.y - 10.0f,
                             static_cast<float>(rand() % 40 - 20),
                             80.0f + static_cast<float>(rand() % 60),
                             0.16f, 255, static_cast<Uint8>(150 + rand() % 70), 60, 3.0f,
                             false, false, true);
        }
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
        const float pcx = player_->GetPosition().x + player_->GetSize().x * 0.5f;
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
                carve.radius = 160;
                carve.radiusY = 160;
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
                explosion.count = 24;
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

        // Lamp collision: shooting a ceiling lamp breaks it (it then falls).
        for (auto& lamp : g_lamps)
        {
            if (!lamp.alive) continue;
            SDL_FRect lb{lamp.x - 5.0f, lamp.y - 6.0f, 10.0f, 12.0f};
            SDL_FRect inter{};
            if (SDL_GetRectIntersectionFloat(&pb, &lb, &inter))
            {
                lamp.alive = false;
                lamp.falling = true;
                lamp.vy = 0.0f;
                for (int s = 0; s < 6; ++s)
                {
                    particles_.Spawn(lamp.x, lamp.y,
                                     static_cast<float>(rand() % 200 - 100),
                                     static_cast<float>(rand() % 200 - 100),
                                     0.3f, 255, 220, 140, 2.0f);
                }
                if (p.GetPower() >= 4)
                {
                    GameEvent explosion{};
                    explosion.type = GameEvent::Type::Explosion;
                    explosion.x = lamp.x;
                    explosion.y = lamp.y;
                    explosion.count = 24;
                    eventQueue_.push_back(explosion);
                }
                p.SetActive(false);
                break;
            }
        }

        // Destructible solid props: shots damage and break them.
        if (HitPropsRect(pb.x, pb.y, pb.w, pb.h, p.GetDamage()))
        {
            if (p.GetPower() >= 4)
            {
                GameEvent explosion{};
                explosion.type = GameEvent::Type::Explosion;
                explosion.x = pb.x;
                explosion.y = pb.y;
                explosion.count = 24;
                eventQueue_.push_back(explosion);
            }
            p.SetActive(false);
        }
        if (!p.IsActive()) continue;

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
                        if (!isMissile)
                        {
                            enemy->ApplyKnockback((eb.x + eb.w * 0.5f < pcx ? -1.0f : 1.0f) * 90.0f, -30.0f);
                        }
                        p.SetActive(false);

                        GameEvent explosion{};
                        explosion.type = GameEvent::Type::Explosion;
                        explosion.x = pb.x;
                        explosion.y = pb.y;
                        explosion.count = isMissile ? 24 : 6;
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
                        EnemyDeathFX(enemy->GetPosition().x + enemy->GetSize().x * 0.5f,
                                     enemy->GetPosition().y + enemy->GetSize().y * 0.5f);
                        if (enemy->GetType() == EnemyType::Boss)
                        {
                            bossDefeated_ = true;
                            state_ = State::LevelCleared;
                            g_levelClearTimer = 2.5f;
                            g_bossDeath.x = enemy->GetPosition().x + enemy->GetSize().x * 0.5f;
                            g_bossDeath.y = enemy->GetPosition().y + enemy->GetSize().y * 0.5f;
                            g_bossDeath.active = true;
                            g_bossDeath.frame = 0;
                            g_bossDeath.timer = 0.0f;
                            BossDestroyedFX(g_bossDeath.x, g_bossDeath.y);
                        }
                        else
                        {
                            // Kill-chain combo: grows with quick successive kills.
                            g_combo = std::min(g_combo + 1, 8);
                            g_comboTimer = 3.0f;
                        }

                        score_ += 50 * (g_combo > 1 ? g_combo : 1);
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

    // Boss cleared -> level complete. Checked before dead enemies are erased so
    // it fires regardless of how the boss died (projectile, dash or explosion).
    if (state_ == State::Playing && !bossDefeated_)
    {
        bool bossPresent = false, bossAlive = false;
        for (const auto& e : enemies_)
        {
            if (e->GetType() != EnemyType::Boss) continue;
            bossPresent = true;
            if (e->IsAlive()) bossAlive = true;
        }
        if (bossPresent && !bossAlive)
        {
            bossDefeated_ = true;
            state_ = State::LevelCleared;
            g_levelClearTimer = 2.5f;
            // Start the boss death animation, anchored at its top-right.
            for (const auto& e : enemies_)
            {
                if (e->GetType() != EnemyType::Boss) continue;
                g_bossDeath.x = e->GetPosition().x + e->GetSize().x * 0.5f;
                g_bossDeath.y = e->GetPosition().y + e->GetSize().y * 0.5f;
                g_bossDeath.active = true;
                g_bossDeath.frame = 0;
                g_bossDeath.timer = 0.0f;
                BossDestroyedFX(g_bossDeath.x, g_bossDeath.y);
                break;
            }
        }
    }

    // Cleanup inactive
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                 [](const std::unique_ptr<Enemy>& e) { return !e->IsActive(); }), enemies_.end());

    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(),
                                 [](const Pickup& p) { return !p.IsActive(); }), pickups_.end());

    FlushEvents();
    UpdateCamera(deltaTime);

    // Destroyed props: debris burst + score + a chance to drop a pickup.
    {
        std::vector<PropDestroyed> destroyed;
        ConsumeDestroyedProps(destroyed);
        for (const auto& d : destroyed)
        {
            for (int i = 0; i < 10; ++i)
            {
                particles_.Spawn(d.x, d.y,
                                 static_cast<float>(rand() % 240 - 120),
                                 static_cast<float>(rand() % 240 - 120),
                                 0.3f, 255, 200, 120, 2.0f);
            }
            score_ += 10;
            if (rand() % 3 == 0)
            {
                GameEvent pickup{};
                pickup.type = GameEvent::Type::SpawnPickup;
                pickup.x = d.x;
                pickup.y = d.y;
                const int pr = rand() % 3;
                pickup.pickupType = (pr == 0) ? PickupType::Health
                                   : (pr == 1) ? PickupType::Ammo
                                               : PickupType::Power;
                eventQueue_.push_back(pickup);
            }
        }
    }

    // Switch music to the boss theme while the boss is on screen, and back to
    // the ambient track when it leaves. Headless has no audio.
    if (!headless_)
    {
        const bool boss = BossOnScreen();
        if (boss && g_musicTrack != 1)
        {
            const std::string p = basePath_.empty() ? "assets/music/terrorist.mod"
                                                    : basePath_ + "assets/music/terrorist.mod";
            if (audio_.LoadMusic(p, 65)) audio_.PlayMusic();
            g_musicTrack = 1;
        }
        else if (!boss && g_musicTrack != 0)
        {
            const std::string p = basePath_.empty() ? "assets/music/ambient_starfield.xm"
                                                    : basePath_ + "assets/music/ambient_starfield.xm";
            if (audio_.LoadMusic(p, 30)) audio_.PlayMusic();
            g_musicTrack = 0;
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
                const float maxRadius = big ? 60.0f : std::max(8.0f, ev.count * 2.0f);
                particles_.SpawnExplosionVisual(ev.x, ev.y, maxRadius, big);
                HitPropsRadius(ev.x, ev.y, maxRadius * 1.5f, std::max(1, ev.count));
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

                if (ev.knockPlayer && player_ && player_->IsAlive())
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
                    const float maxDamage = 150.0f;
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
                            EnemyDeathFX(enemy->GetPosition().x + enemy->GetSize().x * 0.5f,
                                         enemy->GetPosition().y + enemy->GetSize().y * 0.5f);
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

    // During a boss fight, frame the duel: bias the camera toward the boss so
    // both combatants stay in view.
    const Enemy* boss = nullptr;
    for (const auto& e : enemies_)
    {
        if (e->GetType() == EnemyType::Boss && e->IsAlive()) { boss = e.get(); break; }
    }

    float targetX, targetY;
    float lerp = 0.12f;
    if (boss != nullptr && BossOnScreen())
    {
        const Vec2 bp = boss->GetPosition();
        const Vec2 bs = boss->GetSize();
        const float bcx = bp.x + bs.x * 0.5f;
        const float bcy = bp.y + bs.y * 0.5f;
        const float fx = pcx + (bcx - pcx) * 0.65f;
        const float fy = pcy + (bcy - pcy) * 0.65f;
        targetX = fx - width_ / 2.0f;
        targetY = fy - height_ / 2.0f;
        lerp = 0.15f;
    }
    else
    {
        float aimX = mouseX_ + cameraX_;
        float aimY = mouseY_ + cameraY_;
        targetX = pcx + (aimX - pcx) * 0.35f - width_ / 2.0f;
        targetY = pcy + (aimY - pcy) * 0.35f - height_ / 2.0f;
    }

    cameraX_ += (targetX - cameraX_) * lerp;
    cameraY_ += (targetY - cameraY_) * lerp;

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
    if (state_ == State::Title)
    {
        RenderTitle();
        return;
    }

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

    // Parallax pipe backdrop (half camera speed) behind the terrain.
    background_.Render(renderer_, cameraX_ * 0.5f, cameraY_ * 0.5f);

    pixelTerrain_.Render(renderer_, cameraX_, cameraY_);
    RenderDecorations(renderer_, cameraX_, cameraY_);

    for (auto& pk : pickups_) pk.Render(renderer_, cameraX_, cameraY_);
    for (auto& e : enemies_) e->Render(renderer_, cameraX_, cameraY_);
    for (auto& p : projectilePool_.GetAll()) p.Render(renderer_, cameraX_, cameraY_);
    if (player_) player_->Render(renderer_, cameraX_, cameraY_);
    particles_.Render(renderer_, cameraX_, cameraY_);

    // Ceiling lamps (drawn before lighting so they are lit by their own glow).
    for (const auto& lamp : g_lamps)
    {
        if (!lamp.alive && !lamp.falling) continue;
        const float sx = Snap2(lamp.x - cameraX_);
        const float sy = Snap2(lamp.y - cameraY_);
        SDL_SetRenderDrawColor(renderer_, 40, 44, 56, 255);
        SDL_FRect mount{sx - 4.0f, sy - 6.0f, 8.0f, 6.0f};
        SDL_RenderFillRect(renderer_, &mount);
        SDL_SetRenderDrawColor(renderer_, 255, 230, 150, 255);
        SDL_FRect bulb{sx - 3.0f, sy, 6.0f, 4.0f};
        SDL_RenderFillRect(renderer_, &bulb);
    }

    // Boss death animation (pre-lighting, so it is lit like the boss).
    if (g_bossDeath.active && g_bossDeathSheet != nullptr)
    {
        SDL_Texture* tex = (g_bossDeathTex != nullptr) ? g_bossDeathTex : g_bossDeathSheet;
        const int fw = g_bossDeathFW;
        const int fh = g_bossDeathFH;
        const float sx = Snap2(g_bossDeath.x - cameraX_ - static_cast<float>(fw));
        const float sy = Snap2(g_bossDeath.y - cameraY_ - static_cast<float>(fh));
        SDL_FRect src{static_cast<float>(g_bossDeath.frame * fw), 0.0f,
                      static_cast<float>(fw), static_cast<float>(fh)};
        SDL_FRect dst{sx, sy, static_cast<float>(fw) * 2.0f, static_cast<float>(fh) * 2.0f};
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_RenderTexture(renderer_, tex, &src, &dst);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    // Lighting is a pure visual pass; skip it headless (the dummy renderer
    // trips a latent SDL canary bug on the extra render target + MUL blend).
    if (!headless_) RenderLighting();

    // Dithered fade to/from black — drawn over the scene but UNDER the UI.
    DrawFadeOverlay(renderer_, width_, height_, g_fade);

    // Enemy health bars render after lighting so the multiply pass never
    // darkens them.
    for (auto& e : enemies_) e->RenderHealthBar(renderer_, cameraX_, cameraY_);

    // Dash afterimage (post-lighting, additive → bright/flashy): delayed
    // snapshots of the player captured during the dash.
    if (player_ != nullptr && !g_ghosts.empty())
    {
        for (const auto& g : g_ghosts)
        {
            const float a = (1.0f - g.age / 0.20f) * 0.50f;
            player_->RenderGhost(renderer_, cameraX_, cameraY_,
                                 g.x, g.y, g.frame, g.facingLeft, a);
        }
    }

    // Pure-white damage flashes (post-lighting → stay #FFFFFF, ignore lighting).
    for (auto& e : enemies_) if (e->IsWhiteFlashing()) e->RenderFlash(renderer_, cameraX_, cameraY_);
    if (player_ && player_->IsWhiteFlashing()) player_->RenderFlash(renderer_, cameraX_, cameraY_);

    // Off-screen boss indicator: a magenta arrow at the screen edge pointing
    // toward the boss so it can always be found.
    if (state_ == State::Playing)
    {
        const Enemy* boss = nullptr;
        for (const auto& e : enemies_)
        {
            if (e->GetType() == EnemyType::Boss && e->IsAlive()) { boss = e.get(); break; }
        }
        if (boss != nullptr)
        {
            const Vec2 bp = boss->GetPosition();
            const Vec2 bs = boss->GetSize();
            const float bx = bp.x + bs.x * 0.5f - cameraX_;
            const float by = bp.y + bs.y * 0.5f - cameraY_;
            const float m = 10.0f;
            const bool onScreen = (bx >= -m && bx <= width_ + m && by >= -m && by <= height_ + m);
            if (!onScreen)
            {
                const float ccx = width_ * 0.5f, ccy = height_ * 0.5f;
                float dx = bx - ccx, dy = by - ccy;
                const float len = std::sqrt(dx * dx + dy * dy);
                if (len > 0.001f) { dx /= len; dy /= len; }
                float t = 1.0e9f;
                if (dx > 0.0f) t = std::min(t, (width_ - m - ccx) / dx);
                else if (dx < 0.0f) t = std::min(t, (m - ccx) / dx);
                if (dy > 0.0f) t = std::min(t, (height_ - m - ccy) / dy);
                else if (dy < 0.0f) t = std::min(t, (m - ccy) / dy);
                if (t < 0.0f) t = 0.0f;
                const float ax = ccx + dx * t;
                const float ay = ccy + dy * t;
                const float perpX = -dy, perpY = dx;
                // Chunky 2x2-pixel arrowhead (rasterised on the same 2px grid
                // as the rest of the game) pointing toward the boss.
                const float b1x = ax - dx * 14.0f + perpX * 8.0f;
                const float b1y = ay - dy * 14.0f + perpY * 8.0f;
                const float b2x = ax - dx * 14.0f - perpX * 8.0f;
                const float b2y = ay - dy * 14.0f - perpY * 8.0f;
                auto inTri = [](float px, float py, float ax, float ay,
                                float bx, float by, float cx, float cy) {
                    const float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
                    const float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
                    const float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
                    const bool neg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
                    const bool pos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
                    return !(neg && pos);
                };
                float minX = std::min(ax, std::min(b1x, b2x));
                float maxX = std::max(ax, std::max(b1x, b2x));
                float minY = std::min(ay, std::min(b1y, b2y));
                float maxY = std::max(ay, std::max(b1y, b2y));
                if (minX < 0.0f) minX = 0.0f;
                if (minY < 0.0f) minY = 0.0f;
                if (maxX > width_) maxX = static_cast<float>(width_);
                if (maxY > height_) maxY = static_cast<float>(height_);
                SDL_SetRenderDrawColor(renderer_, 255, 90, 230, 255);
                for (float py = std::floor(minY / 2.0f) * 2.0f; py <= maxY; py += 2.0f)
                {
                    for (float pxx = std::floor(minX / 2.0f) * 2.0f; pxx <= maxX; pxx += 2.0f)
                    {
                        if (!inTri(pxx + 1.0f, py + 1.0f, ax, ay, b1x, b1y, b2x, b2y)) continue;
                        SDL_FRect cell{Snap2(pxx), Snap2(py), 2.0f, 2.0f};
                        SDL_RenderFillRect(renderer_, &cell);
                    }
                }
            }
        }
    }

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

    // Damage / low-health red vignette (dithered, not a solid bar).
    {
        float vig = 0.0f;
        if (g_damageFlash > 0.0f) vig = (g_damageFlash / 0.4f) * 140.0f;
        if (player_ != nullptr && player_->GetHealth() < player_->GetMaxHealth() * 0.3f)
        {
            vig = std::max(vig, 70.0f + 40.0f * std::sin(static_cast<float>(SDL_GetTicks()) * 0.02f));
        }
        if (vig > 0.0f)
        {
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            const Uint8 a = static_cast<Uint8>(vig);
            const float t = 28.0f;
            auto band = [&](float x0, float y0, float w, float h) {
                for (float yy = y0; yy < y0 + h; yy += 2.0f)
                {
                    for (float xx = x0; xx < x0 + w; xx += 2.0f)
                    {
                        if (((static_cast<int>(xx / 2) + static_cast<int>(yy / 2)) & 1) != 0) continue;
                        SDL_SetRenderDrawColor(renderer_, 200, 30, 30, a);
                        SDL_FRect c{xx, yy, 2.0f, 2.0f};
                        SDL_RenderFillRect(renderer_, &c);
                    }
                }
            };
            band(0.0f, 0.0f, static_cast<float>(width_), t);
            band(0.0f, static_cast<float>(height_) - t, static_cast<float>(width_), t);
            band(0.0f, 0.0f, t, static_cast<float>(height_));
            band(static_cast<float>(width_) - t, 0.0f, t, static_cast<float>(height_));
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
        }
    }

    RenderHUD();

    if (state_ == State::LevelCleared)
    {
        // Slight dim only — the world (and boss death animation) keeps playing.
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 50);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
        constexpr int s = 3;
        const char* msg = "LEVEL CLEARED";
        const float x = static_cast<float>(width_ - Font::Width(msg, s)) / 2.0f;
        Font::Draw(renderer_, x, static_cast<float>(height_ / 4), msg, {120, 240, 120, 255}, s);
        char stage[32];
        std::snprintf(stage, sizeof(stage), "STAGE %d CLEARED", currentLevelIndex_ + 1);
        constexpr int s2 = 2;
        const float x2 = static_cast<float>(width_ - Font::Width(stage, s2)) / 2.0f;
        Font::Draw(renderer_, x2, static_cast<float>(height_ / 3) - 24.0f, stage, {200, 200, 200, 255}, s2);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    if (state_ == State::Paused)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 150);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
        constexpr int s = 3;
        const char* msg = "PAUSED";
        const float x = static_cast<float>(width_ - Font::Width(msg, s)) / 2.0f;
        const float y = static_cast<float>(height_ / 3);
        Font::Draw(renderer_, x, y, msg, {255, 255, 255, 255}, s);

        constexpr int s2 = 2;
        const char* lines[4] = {
            "WASD / Arrows  Move",
            "Mouse  Aim   LMB  Fire   RMB  Missile",
            "Space  Dash (uses boost)   W/S  (unused)",
            "Esc  Quit   F11  Fullscreen   F2  Editor",
        };
        for (int i = 0; i < 4; ++i)
        {
            const float lx = static_cast<float>(width_ - Font::Width(lines[i], s2)) / 2.0f;
            Font::Draw(renderer_, lx, y + 30.0f + i * 16.0f, lines[i], {200, 200, 200, 255}, s2);
        }
        char info[64];
        std::snprintf(info, sizeof(info), "STAGE %d   Score: %d", currentLevelIndex_ + 1, score_);
        const float ix = static_cast<float>(width_ - Font::Width(info, s2)) / 2.0f;
        Font::Draw(renderer_, ix, y + 30.0f + 4 * 16.0f + 8.0f, info, {255, 230, 150, 255}, s2);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    if (state_ == State::GameOver)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 180);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);
        constexpr int s = 2;
        const char* msg = "GAME OVER - Press R to restart";
        const float x = static_cast<float>(width_ - Font::Width(msg, s)) / 2.0f;
        const float y = static_cast<float>(height_ - Font::Height(s)) / 2.0f;
        Font::Draw(renderer_, x, y, msg, {255, 80, 80, 255}, s);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    }

    if (state_ == State::Victory)
    {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 180);
        SDL_FRect overlay{0, 0, static_cast<float>(width_), static_cast<float>(height_)};
        SDL_RenderFillRect(renderer_, &overlay);

        constexpr int s = 3;
        const char* msg = "MISSION COMPLETE";
        const float x = static_cast<float>(width_ - Font::Width(msg, s)) / 2.0f;
        Font::Draw(renderer_, x, static_cast<float>(height_ / 3), msg, {120, 240, 120, 255}, s);

        char buf[64];
        std::snprintf(buf, sizeof(buf), "FINAL SCORE: %d", score_);
        constexpr int s2 = 2;
        const float x2 = static_cast<float>(width_ - Font::Width(buf, s2)) / 2.0f;
        Font::Draw(renderer_, x2, static_cast<float>(height_ / 3) + 28.0f, buf, {255, 230, 150, 255}, s2);

        const char* again = "Press R to play again";
        constexpr int s3 = 2;
        const float x3 = static_cast<float>(width_ - Font::Width(again, s3)) / 2.0f;
        Font::Draw(renderer_, x3, static_cast<float>(height_ / 3) + 52.0f, again, {200, 200, 200, 255}, s3);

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

// Chunky retro gauge: dark frame, dark trough, segmented fill, top highlight
// and bottom shadow. Drawn on the 2px grid to match the terrain/explosions.
static void DrawSegmentBar(SDL_Renderer* r, float x, float y, float w, float h,
                           float ratio, SDL_Color fill, int segments)
{
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    SDL_FRect frame{x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f};
    SDL_SetRenderDrawColor(r, 10, 12, 18, 255);
    SDL_RenderFillRect(r, &frame);

    SDL_FRect trough{x, y, w, h};
    SDL_SetRenderDrawColor(r, 28, 32, 42, 255);
    SDL_RenderFillRect(r, &trough);

    SDL_FRect fillRect{x, y, w * ratio, h};
    SDL_SetRenderDrawColor(r, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(r, &fillRect);

    // Top highlight + bottom shadow on the filled portion.
    SDL_FRect hi{x, y, w * ratio, 2.0f};
    SDL_SetRenderDrawColor(r, 255, 255, 255, 70);
    SDL_RenderFillRect(r, &hi);
    SDL_FRect lo{x, y + h - 2.0f, w * ratio, 2.0f};
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);
    SDL_RenderFillRect(r, &lo);

    // Segment ticks.
    SDL_SetRenderDrawColor(r, 10, 12, 18, 255);
    for (int i = 1; i < segments; ++i)
    {
        const float tx = x + w * static_cast<float>(i) / static_cast<float>(segments);
        SDL_FRect tick{tx - 1.0f, y, 2.0f, h};
        SDL_RenderFillRect(r, &tick);
    }

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

void Game::PlaceLamps()
{
    g_lamps.clear();
    if (headless_) return;
    const int ts = tileMap_.GetTileSize();

    auto addLamp = [&](int tx, int ty) {
        Lamp lamp;
        lamp.x = static_cast<float>(tx * ts + ts / 2);
        lamp.y = static_cast<float>(ty * ts + ts);  // hang from the tile's base
        lamp.phase = static_cast<float>((tx * 13 + ty * 7) % 628) / 100.0f;
        lamp.alive = true;
        lamp.falling = false;
        g_lamps.push_back(lamp);
    };

    // Procedural levels: guarantee at least one lamp per room, hung from a
    // solid ceiling tile above the room's interior.
    const auto& rooms = GetGeneratedRooms();
    if (!rooms.empty())
    {
        for (const auto& r : rooms)
        {
            bool placed = false;
            const int midx = r.x + r.w / 2;
            for (int attempt = 0; attempt < r.w && !placed; ++attempt)
            {
                const int tx = midx + attempt;
                if (tx < r.x || tx >= r.x + r.w) continue;
                if (tileMap_.IsSolid(tx, r.y - 1) && !tileMap_.IsSolid(tx, r.y))
                {
                    addLamp(tx, r.y - 1);
                    placed = true;
                }
            }
            if (!placed) addLamp(midx, r.y - 1);  // fallback: room centre top
        }
        return;
    }

    // File-loaded levels (no room data): sparse hash-gated ceiling placement.
    const int W = tileMap_.GetWidth();
    const int H = tileMap_.GetHeight();
    int count = 0;
    for (int ty = 1; ty < H - 1 && count < 60; ++ty)
    {
        for (int tx = 1; tx < W - 1 && count < 60; ++tx)
        {
            if (!tileMap_.IsSolid(tx, ty)) continue;
            if (tileMap_.IsSolid(tx, ty + 1)) continue;  // need empty below (ceiling)
            const unsigned int h = HashCoords(tx, ty);
            if ((h % 40) != 0) continue;
            addLamp(tx, ty);
            ++count;
        }
    }
}

void Game::UpdateLamps(float deltaTime)
{
    if (headless_) return;
    // Blasts break lamps within their radius.
    for (const auto& e : particles_.GetExplosions())
    {
        const float r = e.maxRadius;
        const float r2 = r * r;
        for (auto& lamp : g_lamps)
        {
            if (!lamp.alive) continue;
            const float dx = lamp.x - e.x;
            const float dy = lamp.y - e.y;
            if (dx * dx + dy * dy <= r2)
            {
                lamp.alive = false;
                lamp.falling = true;
                lamp.vy = 0.0f;
            }
        }
    }

    // Falling lamps tumble and shatter on the ground.
    for (auto& lamp : g_lamps)
    {
        if (!lamp.falling) continue;
        lamp.vy += 900.0f * deltaTime;
        lamp.y += lamp.vy * deltaTime;

        if (pixelTerrain_.RectSolid(lamp.x - 2.0f, lamp.y, 4.0f, 4.0f) ||
            lamp.y > static_cast<float>(pixelTerrain_.GetPixelHeight()) + 32.0f)
        {
            for (int s = 0; s < 8; ++s)
            {
                particles_.Spawn(lamp.x, lamp.y,
                                 static_cast<float>(rand() % 240 - 120),
                                 static_cast<float>(rand() % 240 - 120),
                                 0.35f, 255, 200, 120, 2.0f);
            }
            lamp.falling = false;
            lamp.alive = false;
        }
    }
}

void Game::RenderLighting()
{
    if (g_lightTarget == nullptr || g_lightTex == nullptr || frameTarget_ == nullptr) return;

    // 1. Build the light map: dark ambient, then additive radial lights.
    SDL_SetRenderTarget(renderer_, g_lightTarget);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer_, 58, 62, 80, 255);
    SDL_RenderClear(renderer_);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_ADD);

    auto addLight = [&](float wx, float wy, float radius, int r, int g, int b, float intensity) {
        if (intensity <= 0.0f) return;
        float sx = wx - cameraX_;
        float sy = wy - cameraY_;
        const float d = radius * 2.0f;
        auto ch = [intensity](int v) -> Uint8 {
            const float s = static_cast<float>(v) * intensity;
            return static_cast<Uint8>(s > 255.0f ? 255 : (s < 0.0f ? 0 : s));
        };
        SDL_SetTextureColorMod(g_lightTex, ch(r), ch(g), ch(b));
        SDL_FRect dst{sx - radius, sy - radius, d, d};
        SDL_RenderTexture(renderer_, g_lightTex, nullptr, &dst);
    };

    if (player_ != nullptr && player_->IsAlive())
    {
        const Vec2 h = player_->GetHeadPos();
        addLight(h.x, h.y + 20.0f, 60.0f, 255, 220, 170, 0.7f);
        if (player_->IsFlying())
        {
            const Vec2 pp = player_->GetPosition();
            const Vec2 ps = player_->GetSize();
            addLight(pp.x + ps.x * 0.5f, pp.y + ps.y, 34.0f, 255, 150, 60, 0.9f);
        }
    }
    // Enemies get the same warm glow as the player (red; boss magenta, larger).
    for (const auto& e : enemies_)
    {
        if (!e->IsAlive()) continue;
        const Vec2 ep = e->GetPosition();
        const Vec2 es = e->GetSize();
        const float ecx = ep.x + es.x * 0.5f;
        const float ecy = ep.y + es.y * 0.5f;
        if (e->GetType() == EnemyType::Boss)
            addLight(ecx, ecy, 60.0f, 255, 120, 40, 0.7f);
        else if (e->GetType() == EnemyType::Tank)
            addLight(ecx, ecy, 36.0f, 255, 90, 90, 0.55f);
        else
            addLight(ecx, ecy, 26.0f, 255, 80, 80, 0.55f);
    }
    if (g_muzzleLight > 0.0f)
    {
        const float k = g_muzzleLight / 0.08f;
        addLight(g_muzzleX, g_muzzleY, 90.0f, 255, 230, 150, 1.2f * k);
    }
    for (const auto& p : projectilePool_.GetAll())
    {
        if (!p.IsActive()) continue;
        const Vec2 pp = p.GetPosition();
        if (p.GetType() == ProjectileType::Missile)
            addLight(pp.x, pp.y, 42.0f, 255, 160, 60, 1.3f);
        else
            addLight(pp.x, pp.y, 26.0f, 255, 200, 120, 1.0f);
    }
    for (const auto& e : particles_.GetExplosions())
    {
        const float k = 1.0f - e.age / e.duration;
        addLight(e.x, e.y, e.maxRadius * 2.0f, 255, 180, 90, 1.3f * k);
    }
    for (const auto& pk : pickups_)
    {
        if (!pk.IsActive()) continue;
        const Vec2 pp = pk.GetPosition();
        addLight(pp.x + 8.0f, pp.y + 8.0f, 26.0f, 140, 200, 255, 0.6f);
    }
    for (const auto& lamp : g_lamps)
    {
        if (!lamp.alive) continue;
        const float flick = 0.85f + 0.15f * std::sin(gameTime_ * 9.0f + lamp.phase);
        addLight(lamp.x, lamp.y, 110.0f, 255, 220, 150, 1.4f * flick);
    }

    // 2. Multiply the light map over the scene. g_lightTarget's own blend mode
    // is MUL, so this multiplies (dst = src * dst); the draw blend is a no-op
    // for texture blits but reset to NONE for the primitive HUD draws that follow.
    SDL_SetRenderTarget(renderer_, frameTarget_);
    SDL_FRect full{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
    SDL_RenderTexture(renderer_, g_lightTarget, nullptr, &full);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
}

bool Game::BossOnScreen() const
{
    for (const auto& e : enemies_)
    {
        if (e->GetType() != EnemyType::Boss || !e->IsAlive()) continue;
        const Vec2 bp = e->GetPosition();
        const Vec2 bs = e->GetSize();
        const float bx = bp.x + bs.x * 0.5f - cameraX_;
        const float by = bp.y + bs.y * 0.5f - cameraY_;
        return (bx >= 0.0f && bx <= width_ && by >= 0.0f && by <= height_);
    }
    return false;
}

void Game::EnemyDeathFX(float x, float y)
{
    audio_.Play("explosion", 0.6f);
    // Medium impact: a small fireball between the 4-spark bullet hit and the
    // big missile explosion, plus a warm spark burst.
    particles_.SpawnExplosionVisual(x, y, 20.0f, false);
    for (int i = 0; i < 12; ++i)
    {
        const float a = static_cast<float>(rand() % 628) / 100.0f;
        const float sp = 40.0f + static_cast<float>(rand() % 80);
        particles_.Spawn(x, y, std::cos(a) * sp, std::sin(a) * sp,
                         0.25f, 255, 180, 80, 3.0f);
    }
}

void Game::RenderTitle()
{
    if (renderer_ == nullptr) return;
    const int tw = width_ / 2;
    const int th = height_ / 2;
    if (tw <= 0 || th <= 0) return;

    if (g_titleTex == nullptr)
    {
        g_titleTex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, tw, th);
        if (g_titleTex != nullptr)
        {
            SDL_SetTextureScaleMode(g_titleTex, SDL_SCALEMODE_NEAREST);
        }
    }
    if (g_titleTex == nullptr) return;
    if (g_titleBuf.size() != static_cast<std::size_t>(tw) * th)
    {
        g_titleBuf.assign(static_cast<std::size_t>(tw) * th, 0);
    }

    const SDL_PixelFormatDetails* fmt = SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_ARGB8888);

    // Build the tileable pipe pattern once.
    if (g_pipeP == 0)
    {
        g_pipeP = 128;
        BuildPipePattern(g_pipeP, 16, fmt, g_pipePat);
    }
    const int P = g_pipeP;

    const float cx = tw * 0.5f, cy = th * 0.5f;
    const float t = g_titleTime;
    const float zoom = 1.0f + 0.35f * std::sin(t * 0.6f);  // zoom in/out
    const float ang = t * 0.4f;                            // rotation
    const float ca = std::cos(ang), sa = std::sin(ang);
    const float dim = 1.0f;                                // per-texel dim (overlay does the rest)
    const float hueShift = t * 0.10f;                      // colour cycling
    const float scroll = t * 8.0f;

    for (int y = 0; y < th; ++y)
    {
        for (int x = 0; x < tw; ++x)
        {
            // Inverse rotate + zoom into pattern space.
            const float dx = (x - cx) / zoom;
            const float dy = (y - cy) / zoom;
            const float rx = dx * ca + dy * sa + scroll;
            const float ry = -dx * sa + dy * ca;
            int u = static_cast<int>(std::floor(rx)) % P;
            int v = static_cast<int>(std::floor(ry)) % P;
            if (u < 0) u += P;
            if (v < 0) v += P;

            const Uint32 c = g_pipePat[static_cast<std::size_t>(v) * P + u];
            Uint8 pr = 0, pg = 0, pb = 0, pa = 0;
            SDL_GetRGBA(c, fmt, nullptr, &pr, &pg, &pb, &pa);
            const float val = (static_cast<float>(std::max(pr, std::max(pg, pb))) / 255.0f) * dim;
            const float hue = RGBtoHue(pr, pg, pb) + hueShift;
            Uint8 rr = 0, gg = 0, bb = 0;
            HSVtoRGB(hue, 0.85f, val, rr, gg, bb);
            g_titleBuf[static_cast<std::size_t>(y) * tw + x] =
                SDL_MapRGBA(fmt, nullptr, rr, gg, bb, 255);
        }
    }
    SDL_UpdateTexture(g_titleTex, nullptr, g_titleBuf.data(),
                      static_cast<int>(tw) * static_cast<int>(sizeof(Uint32)));

    if (frameTarget_ != nullptr)
    {
        SDL_SetRenderTarget(renderer_, frameTarget_);
        SDL_SetRenderLogicalPresentation(renderer_, width_, height_,
                                         SDL_LOGICAL_PRESENTATION_DISABLED);
    }

    const SDL_FRect dst{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
    SDL_RenderTexture(renderer_, g_titleTex, nullptr, &dst);

    // Startup fade (under the title text).
    DrawFadeOverlay(renderer_, width_, height_, g_fade);

    // Dim overlay so the title text contrasts with the busy backdrop.
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 110);
    SDL_RenderFillRect(renderer_, &dst);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);

    auto centered = [&](const char* msg, int s, float y, SDL_Color col) {
        const float x = static_cast<float>(width_ - Font::Width(msg, s)) / 2.0f;
        Font::Draw(renderer_, x + 2.0f, y + 2.0f, msg, {0, 0, 0, 180}, s);
        Font::Draw(renderer_, x, y, msg, col, s);
    };
    centered("IRON MERIDIAN", 4, height_ * 0.30f, {255, 240, 180, 255});
    if (std::sin(t * 4.0f) > -0.2f)
    {
        centered("PRESS ANY KEY TO START", 2, height_ * 0.55f, {255, 255, 255, 255});
    }

    if (frameTarget_ != nullptr)
    {
        SDL_SetRenderTarget(renderer_, nullptr);
        SDL_SetRenderLogicalPresentation(renderer_, width_, height_,
                                         SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
        SDL_SetRenderDrawColor(renderer_, 18, 22, 30, 255);
        SDL_RenderClear(renderer_);
        SDL_RenderTexture(renderer_, frameTarget_, nullptr, &dst);
    }
    SDL_RenderPresent(renderer_);
}

void Game::BossDestroyedFX(float x, float y)
{
    // A chain of explosions so the boss clearly blows apart.
    for (int i = 0; i < 6; ++i)
    {
        GameEvent boom{};
        boom.type = GameEvent::Type::Explosion;
        boom.x = x + static_cast<float>(rand() % 160 - 80);
        boom.y = y + static_cast<float>(rand() % 120 - 60);
        boom.count = 24;
        boom.sound = (i == 0);
        boom.blastDamage = true;
        eventQueue_.push_back(boom);
    }
    GameEvent shake{};
    shake.type = GameEvent::Type::CameraShake;
    shake.magnitude = 1.0f;
    eventQueue_.push_back(shake);
    screenFlash_ = screenFlashMax_;
}

void Game::RenderHUD()
{
    if (player_ == nullptr) return;

    // Health bar — colour shifts green -> yellow -> red as it drops.
    {
        const float ratio = static_cast<float>(player_->GetHealth()) /
                            static_cast<float>(player_->GetMaxHealth());
        SDL_Color fill{80, 220, 120, 255};
        if (ratio <= 0.3f) fill = {230, 70, 70, 255};
        else if (ratio <= 0.6f) fill = {230, 200, 70, 255};
        DrawSegmentBar(renderer_, 10.0f, 10.0f, 200.0f, 16.0f, ratio, fill, 10);
    }

    // Fuel / boost bar — doubles as the hover energy resource. Overflow past
    // maxFuel_ (overcharge) shows as a separate magenta segment on the right.
    {
        const float barX = 10.0f;
        const float barY = 30.0f;
        const float barH = 10.0f;
        const float barW = 200.0f;
        const float overflowW = 100.0f;

        const float fuelMax = player_->GetMaxFuel();
        const float fuel = player_->GetFuel();
        const float fill = (fuelMax > 0.0f)
            ? std::min(std::max(fuel / fuelMax, 0.0f), 1.0f) : 0.0f;
        const float overflow = (fuelMax > 0.0f)
            ? std::min(std::max((fuel - fuelMax) / fuelMax, 0.0f), 1.0f) : 0.0f;

        const Uint64 ticks = SDL_GetTicks();
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ticks) * 0.008f);

        SDL_Color fuelFill{120, 180, 255, 255};
        if (player_->IsFuelFlashing())
        {
            // Shared meter just refilled: flash bright green/white.
            fuelFill = {static_cast<Uint8>(150 + 100 * pulse), 255,
                        static_cast<Uint8>(150 + 100 * pulse), 255};
        }
        else if (player_->IsOvercharged())
        {
            fuelFill = {static_cast<Uint8>(200 + 40 * pulse),
                        static_cast<Uint8>(100 + 100 * pulse), 255, 255};
        }
        else if (player_->IsHoovering())
        {
            fuelFill = {100, 200, 255, 255};
        }
        DrawSegmentBar(renderer_, barX, barY, barW, barH, fill, fuelFill, 10);

        if (overflow > 0.0f)
        {
            SDL_FRect obg{barX + barW + 2.0f, barY - 2.0f, overflowW + 4.0f, barH + 4.0f};
            SDL_SetRenderDrawColor(renderer_, 10, 12, 18, 255);
            SDL_RenderFillRect(renderer_, &obg);
            SDL_FRect ot{barX + barW + 2.0f, barY, overflowW, barH};
            SDL_SetRenderDrawColor(renderer_, 30, 20, 45, 255);
            SDL_RenderFillRect(renderer_, &ot);
            SDL_FRect ofg{barX + barW + 2.0f, barY, overflowW * overflow, barH};
            SDL_SetRenderDrawColor(renderer_, 255,
                                   static_cast<Uint8>(100 + 155 * pulse), 255, 255);
            SDL_RenderFillRect(renderer_, &ofg);
        }
    }

    // Boss health bar (top centre, red) — only while the boss is on screen.
    if (BossOnScreen())
    {
        for (const auto& e : enemies_)
        {
            if (e->GetType() != EnemyType::Boss || !e->IsAlive()) continue;
            DrawSegmentBar(renderer_, width_ * 0.5f - 100.0f, 8.0f, 200.0f, 10.0f,
                           e->GetHealthRatio(), {230, 60, 60, 255}, 20);
            break;
        }
    }

    {
        constexpr int s = 2;
        char buf[128];
        if (g_combo > 1)
        {
            std::snprintf(buf, sizeof(buf), "Score: %d   x%d COMBO   Ammo: %d",
                          score_, g_combo, player_->GetAmmo());
        }
        else
        {
            std::snprintf(buf, sizeof(buf), "Score: %d   Ammo: %d", score_, player_->GetAmmo());
        }
        Font::Draw(renderer_, 10.0f, 46.0f, buf, {230, 230, 230, 255}, s);

        char hi[64];
        std::snprintf(hi, sizeof(hi), "HI: %d", g_highscore);
        Font::Draw(renderer_, static_cast<float>(width_ - 10 - Font::Width(hi, s)), 12.0f,
                   hi, {255, 230, 150, 255}, s);
    }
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
    if (!pixelTerrain_.InitFromTileMap(tileMap_, renderer_, 2, true, currentLevelIndex_))
    {
        SDL_Log("LoadLevel: failed to build terrain for %s", resolvedPath.c_str());
        return false;
    }
    background_.InitFromTileMap(tileMap_, renderer_, 2, currentLevelIndex_);
    PlaceLamps();
    PlaceDecorations(tileMap_, currentLevelIndex_);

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
    levelGen_.Generate(tileMap_, levelSeed_, currentLevelIndex_ + 1);
    currentLevelPath_ = "procedural://" + std::to_string(levelSeed_);
    if (!pixelTerrain_.InitFromTileMap(tileMap_, renderer_, 2, true, currentLevelIndex_))
    {
        SDL_Log("LoadProceduralLevel: failed to build terrain (seed %u)", levelSeed_);
        return false;
    }
    background_.InitFromTileMap(tileMap_, renderer_, 2, currentLevelIndex_);
    PlaceLamps();
    PlaceDecorations(tileMap_, currentLevelIndex_);
    return true;
}

void Game::RestartRun()
{
    // Fresh run from stage 1.
    currentLevelIndex_ = 0;
    score_ = 0;
    g_fade = 1.0f;   // fade in from black
    g_fadeTarget = 0.0f;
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

void Game::AdvanceStage()
{
    // Carry the player's health/ammo/fuel/weapon level and score into the next
    // stage; only the level layout, enemies and palette change.
    int h = 100, mh = 100, ammo = 12, wl = 1;
    float fuel = 100.0f, mf = 100.0f;
    if (player_ != nullptr)
    {
        h = player_->GetHealth();
        mh = player_->GetMaxHealth();
        ammo = player_->GetAmmo();
        fuel = player_->GetFuel();
        mf = player_->GetMaxFuel();
        wl = player_->GetWeaponLevel();
    }
    const int carriedScore = score_;

    ++currentLevelIndex_;

    // Five stages make a full run; clearing the fifth wins the game.
    if (currentLevelIndex_ >= 5)
    {
        score_ = carriedScore;
        UpdateHighScore(basePath_, score_);
        state_ = State::Victory;
        g_fadeTarget = 1.0f;   // fade to black
        return;
    }
    g_fade = 1.0f;   // fade in from black into the next stage
    g_fadeTarget = 0.0f;

    levelSeed_ = static_cast<uint32_t>(SDL_GetTicks()) * 1664525u + levelSeed_ + 1013904223u;
    hasSeed_ = false;

    if (!LoadProceduralLevel())
    {
        state_ = State::GameOver;
        return;
    }

    projectilePool_.Clear();
    particles_.Clear();
    g_ghosts.clear();
    SpawnEntitiesFromTileMap();

    if (player_ != nullptr)
    {
        player_->SetStats(h, mh, ammo, fuel, mf, wl);
    }
    score_ = carriedScore;

    cameraX_ = 0.0f;
    cameraY_ = 0.0f;
    bossDefeated_ = false;
    g_levelClearTimer = 0.0f;
    state_ = State::Playing;
}

void Game::ResetLevel()
{
    projectilePool_.Clear();
    particles_.Clear();
    g_ghosts.clear();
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
