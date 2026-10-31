# Architecture

## Game Loop
- `Game::Run()` uses a fixed timestep (~60 FPS) with delta time capping.
- Each frame: HandleEvents -> Update -> Render.

## Update Order
- Input and shooting.
- Player physics and collision.
- Enemy updates.
- Projectile updates and collisions.
- Pickup collection.
- Particle updates.
- Camera update.

## Core Classes
- `Game`: owns window, renderer, state, entities, camera, audio.
- `Player`: movement, physics, weapons, health, rendering.
- `Enemy`: types and AI.
- `Projectile`: movement and collision.
- `Pickup`: collectibles.
- `ParticleSystem`: debris and explosions.
- `PixelTerrain`: pixel mask for destruction and collision.
- `TileMap`: level layout and spawns.
- `AudioManager`: SDL3 audio playback.

## Collision
- Player and enemies use a centered collider against `PixelTerrain::RectSolid`.
- Projectiles check `PixelTerrain::RectSolid` and carve small circles on impact.
- Movement uses per-axis resolution with revert.

## Rendering
- All scene, HUD and overlay drawing goes into a 1x render target
  (`frameTarget_`, 320x240) with logical presentation disabled.
- The completed frame is blitted to the window with nearest-neighbour
  filtering, then scaled by the window's 320x240 integer presentation.
- Terrain rendered from a streaming texture updated each frame.
- Nearest-neighbour texture scaling throughout.

## Audio
- WAVs loaded via `SDL_LoadWAV`.
- Playback via `SDL_OpenAudioDeviceStream` with clear/put/flush/resume.

## Patterns (Nystrom)
- State: `Player` owns `PlayerState` and transitions.
- Object Pool: `ProjectilePool` and bounded `ParticleSystem`.
- Event Queue: `Game` owns `eventQueue_` (terrain carve, explosion, pickup, shake).
- Normalized Input: `PlayerInput` unifies keyboard, mouse, and controller.

## Level Progression
- `levelPaths_` holds indexed level files (`assets/level1.txt`, `assets/level2.txt`).
- `LoadLevel(int index)` validates and loads; victory advances or ends game.
