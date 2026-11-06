#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <vector>

#include "enemy.h"
#include "entity.h"
#include "particle.h"
#include "audiomanager.h"
#include "background.h"
#include "pickup.h"
#include "player.h"
#include "pixelterrain.h"
#include "projectile.h"
#include "projectile_pool.h"
#include "tilemap.h"
#include "levelgen.h"
#include "editor.h"

#ifdef HAVE_SDL_IMAGE
#include <SDL3_image/SDL_image.h>
#endif

class Game
{
public:
    Game();
    ~Game();

    bool Initialize(const std::string& configPath, bool headless = false);
    void Run();
    void Shutdown();

    bool IsRunning() const { return isRunning_; }

    // Headless validation used by `make smoke` (--validate): run N frames and
    // assert the level is populated/connected and the rendered frame is not
    // blank. Returns false (and logs) on any failure.
    bool RunValidation(int frames);

private:
    void HandleEvents();
    void Update(float deltaTime);
    void Render();
    void LoadConfig(const std::string& configPath);
    bool LoadLevel(const std::string& path);
    bool LoadLevel(int index);
    bool LoadProceduralLevel();
    void ResetLevel();
    void RestartRun();
    void AdvanceStage();
    void FlushEvents();
    void UpdateCamera(float deltaTime);
    void RenderHUD();
    void RenderTitle();
    bool BossOnScreen() const;
    void RenderLighting();
    void PlaceLamps();
    void UpdateLamps(float deltaTime);
    void EnemyDeathFX(float x, float y);
    void BossDestroyedFX(float x, float y);

    bool ValidateLevel() const;
    bool ValidateFrame();

    // Editor integration
    void EnterEditor();
    void ExitEditor();
    void SyncEditorToGame();

    // Shared entity spawning from tile map (used by ResetLevel and SyncEditorToGame)
    void SpawnEntitiesFromTileMap();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* frameTarget_ = nullptr;

    bool isRunning_ = false;
    bool fullscreen_ = true;
    bool headless_ = false;

    std::string title_ = "Iron Meridian";
    int width_ = 640;
    int height_ = 360;

    std::string basePath_;

    std::unique_ptr<Player> player_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    ProjectilePool projectilePool_{512};
    std::vector<Pickup> pickups_;
    ParticleSystem particles_;
    AudioManager audio_;

    TileMap tileMap_;
    PixelTerrain pixelTerrain_;
    BackgroundTerrain background_;
    Editor editor_;

    float cameraX_ = 0.0f;
    float cameraY_ = 0.0f;

    std::string currentLevelPath_ = "assets/levels/level1.lvl";

    // Trauma-based camera shake. Trauma accumulates from Shake events (max 1.0)
    // and decays at kTraumaDecay per second. Offset amplitude = trauma^2 *
    // kMaxShakeOffset, applied as two sine waves at different X/Y frequencies.
    // Peak (trauma = 1) is ~24 px; full decay takes ~0.7 s.
    float trauma_ = 0.0f;
    float shakePhaseX_ = 0.0f;
    float shakePhaseY_ = 0.0f;

    // Brief additive full-screen flash on big explosions (missiles/boss).
    float screenFlash_ = 0.0f;
    float screenFlashMax_ = 0.12f;

    enum class State
    {
        Title,
        Playing,
        Paused,
        GameOver,
        Victory,
        LevelCleared,
        Editing
    };
    State state_ = State::Playing;

    struct GameEvent
    {
        enum class Type { TerrainCarved, Explosion, SpawnPickup, CameraShake } type = Type::Explosion;
        int cx = 0, cy = 0, radius = 0;
        int radiusY = 0;
        int power = 1;
        PixelTerrain::CarveShape shape = PixelTerrain::CarveShape::Circle;
        float x = 0.0f, y = 0.0f;
        int count = 0;
        float duration = 0.0f, magnitude = 0.0f;
        PickupType pickupType = PickupType::Health;
        // Explosions default to playing the explosion SFX. Small projectile
        // hits that only want the visual burst set this to false so the
        // caller-supplied "hit" sound is the only audio on that frame.
        bool sound = true;
        // Missile detonations deal distance-scaled damage to nearby enemies
        // in addition to knockback. Bullet-hit "sparks" set this to false —
        // their Explosion event is purely visual.
        bool blastDamage = true;
        // Dash explosions don't shove the player (they're the player's own move).
        bool knockPlayer = true;
    };
    std::vector<GameEvent> eventQueue_;

    int score_ = 0;
    float gameTime_ = 0.0f;

    int currentLevelIndex_ = 0;
    std::vector<std::string> levelPaths_;

    // Procedural level: a fresh seed each run (unless config pins one).
    uint32_t levelSeed_ = 0;
    bool hasSeed_ = false;
    LevelGenerator levelGen_;

    bool bossDefeated_ = false;

    // Input
    float mouseX_ = 0.0f;
    float mouseY_ = 0.0f;
    bool mouseLeft_ = false;
    bool mouseRight_ = false;
    bool mouseMiddle_ = false;

    // Controller
    SDL_Gamepad* gamepad_ = nullptr;
    float gpLeftX_ = 0.0f;
    float gpLeftY_ = 0.0f;
    float gpRightX_ = 0.0f;
    float gpRightY_ = 0.0f;
    bool gpFirePrimary_ = false;
    bool gpFireSecondary_ = false;
    bool gpJump_ = false;
    bool gpDash_ = false;
    bool gpShield_ = false;
    bool gpPause_ = false;
    bool gpRestart_ = false;
};
