#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <vector>

#include "enemy.h"
#include "entity.h"
#include "particle.h"
#include "audiomanager.h"
#include "pickup.h"
#include "player.h"
#include "pixelterrain.h"
#include "projectile.h"
#include "projectile_pool.h"
#include "tilemap.h"

#ifdef HAVE_SDL_TTF
#include <SDL3_ttf/SDL_ttf.h>
#endif

#ifdef HAVE_SDL_IMAGE
#include <SDL3_image/SDL_image.h>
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
    void LoadConfig(const std::string& configPath);
    bool LoadLevel(const std::string& path);
    bool LoadLevel(int index);
    void ResetLevel();
    void FlushEvents();
    void UpdateCamera();
    void RenderHUD();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    bool isRunning_ = false;

    std::string title_ = "Iron Meridian";
    int width_ = 320;
    int height_ = 240;

    std::string basePath_;

    std::unique_ptr<Player> player_;
    std::vector<Enemy> enemies_;
    ProjectilePool projectilePool_{512};
    std::vector<Pickup> pickups_;
    ParticleSystem particles_;
    AudioManager audio_;

    TileMap tileMap_;
    PixelTerrain pixelTerrain_;

    float cameraX_ = 0.0f;
    float cameraY_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeMagnitude_ = 0.0f;

    enum class State
    {
        Playing,
        Paused,
        GameOver,
        Victory
    };
    State state_ = State::Playing;

    struct GameEvent
    {
        enum class Type { TerrainCarved, Explosion, SpawnPickup, CameraShake } type = Type::Explosion;
        int cx = 0, cy = 0, radius = 0;
        int power = 1;
        float x = 0.0f, y = 0.0f;
        int count = 0;
        float duration = 0.0f, magnitude = 0.0f;
        PickupType pickupType = PickupType::Health;
    };
    std::vector<GameEvent> eventQueue_;

    int score_ = 0;
    float gameTime_ = 0.0f;

    int currentLevelIndex_ = 0;
    std::vector<std::string> levelPaths_;

    // Input
    float mouseX_ = 0.0f;
    float mouseY_ = 0.0f;
    bool mouseLeft_ = false;
    bool mouseRight_ = false;
    bool prevMouseLeft_ = false;
    bool prevMouseRight_ = false;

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
    int gpWeaponSelect_ = 0;
    bool gpPause_ = false;
    bool gpRestart_ = false;

    struct Spawn { std::string type; float x; float y; };
    std::vector<Spawn> spawns_;

#ifdef HAVE_SDL_TTF
    TTF_Font* font_ = nullptr;
#endif
};
