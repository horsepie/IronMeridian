# Architecture

## Game Loop
- `Game::Run()` runs on a fixed timestep (~60 FPS) with delta-time capping.
- Every frame is just: HandleEvents -> Update -> Render.

## Update Order
- Input and shooting.
- Player physics and collision.
- Enemies.
- Projectiles and their collisions.
- Pickup collection.
- Particles.
- Camera.

## Core Classes
- `Game`: owns the window, renderer, state, entities, camera and audio.
- `Player`: movement, physics, weapons, health, rendering.
- `Enemy`: types and AI.
- `Projectile`: movement and collision.
- `Pickup`: collectibles.
- `ParticleSystem`: debris and explosions.
- `PixelTerrain`: the pixel mask used for destruction and collision.
- `TileMap`: level layout and spawns.
- `AudioManager`: SDL3 audio playback.

## Collision
- Player and enemies use a centred collider against `PixelTerrain::RectSolid`.
- Projectiles check `PixelTerrain::RectSolid` and carve a small circle on impact.
- Movement resolves per axis and reverts on a hit.

## Rendering
- All scene, HUD and overlay drawing goes into a 1x render target (`frameTarget_`,
  640x360) with logical presentation disabled.
- The finished frame is blitted to the window with nearest-neighbour filtering, then scaled
  by the window's 640x360 integer presentation.
- Terrain is drawn from a streaming texture updated each frame.
- Nearest-neighbour everywhere.

## Audio
- WAVs loaded via `SDL_LoadWAV`.
- Playback through `SDL_OpenAudioDeviceStream` with clear/put/flush/resume.

## Patterns (Nystrom)
- State: `Player` owns `PlayerState` and its transitions.
- Object Pool: `ProjectilePool` and a bounded `ParticleSystem`.
- Event Queue: `Game` owns `eventQueue_` (terrain carve, explosion, pickup, shake).
- Normalised Input: `PlayerInput` unifies keyboard, mouse and controller.

## Level Progression
- Levels are **procedurally generated** by `LevelGenerator` (`src/levelgen.{h,cpp}`): a
  seeded xorshift32 PRNG builds a branching layout of rooms and 2-tile corridors with
  destructible barriers, enemy/pickup population and a boss room.
- `Game::LoadProceduralLevel()` fills `TileMap` then `PixelTerrain`. A fresh seed is used
  each run (or pinned via `seed=` in `assets/config.txt`).
- Victory = boss defeated + reach the far-right extraction. `RestartRun()` generates a new
  level.
- The old text loader (`LoadLevel(path)`) is only kept as a debug fallback.

## Terrain Visuals
- `PixelTerrain` colours tile types procedurally: type 4 (X) is grassy-green metal (the main
  indestructible stuff), type 1 dark green alloy, type 3 lighter green alloy, type 2
  futuristic carbon with glowing energy cracks (destructible).
- **True 2-edge Wang tiles**: each edge gets a colour (0/1) from a deterministic hash of the
  edge coordinates. Tile index = `top + 2*right + 4*bottom + 8*left` (16 variants).
  Neighbours share the edge colour, so the metal-plate strips join up seamlessly. Exposed
  (terrain-boundary) edges get a dark outline + bevel. Interiors get a staggered plate seam
  and rivets.
- The Wang tiling is baked at load (static). Runtime carving doesn't re-tile.