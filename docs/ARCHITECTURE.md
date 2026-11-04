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
- Levels are **procedurally generated** by `LevelGenerator` (`src/levelgen.{h,cpp}`): a seeded xorshift32 PRNG builds a branching layout of rooms and 2-tile corridors with destructible barriers, enemy/pickup population and a boss room.
- `Game::LoadProceduralLevel()` fills `TileMap` then `PixelTerrain`; a fresh seed is used each run (or pinned via `seed=` in `assets/config.txt`).
- Victory = boss defeated + reach the far-right extraction; `RestartRun()` generates a new level.
- The text loader (`LoadLevel(path)`) is retained only as a debug fallback.

## Terrain Visuals
- `PixelTerrain` colours tile types procedurally: type 4 (X) is grassy-green metal (main indestructible), type 1 dark green alloy, type 3 lighter green alloy, type 2 futuristic carbon with glowing energy cracks (destructible).
- **True 2-edge Wang tiles**: each edge gets a colour (0/1) from a deterministic hash of the edge coordinates; tile index = `top + 2*right + 4*bottom + 8*left` (16 variants). Neighbours share the edge colour, so the metal-plate strips join seamlessly. Exposed (terrain-boundary) edges get a dark outline + bevel; interiors get a staggered plate seam and rivets.
- Wang is baked at load (static); runtime carving does not re-tile.
