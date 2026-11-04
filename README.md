# Iron Meridian (COMP3016 Coursework Prototype)

A 2D side-scrolling twin-stick mecha shooter prototype built with SDL3 and modern C++17 (OOP). Pilots a prototype assault suit through a collapsing industrial fortress, fighting enemies and bosses with destructible pixel terrain, procedural audio, and retro 640x360 presentation.

Developed for **COMP3016: Immersive Game Technologies** coursework. Built and tested in **Visual Studio 2022** on Windows.

## Gameplay
- Traverse a **procedurally generated branching level** (a new layout each run) using momentum, dash, hover and shield.
- Smash through destructible barriers, clear rooms of enemies, and fight in narrow corridors.
- Twin-stick aiming (mouse or controller) with swappable weapons (Vulcan, Laser, Punch) and missiles.
- Carve terrain with explosions to open routes and reveal pickups.
- Fight turrets, soldiers, tanks, drones, a miniboss and a final boss, then reach extraction.

## Controls
| Input | Action |
|-------|--------|
| WASD / Arrow keys | Move |
| Mouse or right stick | Aim |
| Left click / primary fire | Fire weapon (Vulcan / Laser / Punch) |
| Right click | Fire missile |
| 1 / 2 / 3 | Select weapon |
| Space | Dash |
| Shift | Shield |
| W (airborne) | Hover (jetpack) |
| P | Pause |
| R | Restart (after game over / victory) |
| ESC | Quit |
| Middle-click | Hoover mode (vacuum debris to refuel) |

## Build & Run (Visual Studio 2022 — coursework platform)

1. Open `IronMeridian.sln` in Visual Studio 2022.
2. Select configuration **Release | x64** (or Debug | x64).
3. Press **Ctrl+Shift+B** to build, or **F5** to run.
4. On first run, the PostBuild step copies the SDL3 DLLs and `assets/` folder next to the executable, so the game runs standalone from `IronMeridian/bin/`.

### What the solution already configures
- SDL3, SDL3_image and SDL3_ttf are bundled under `SDL3/` in the repo root.
- Include and library paths point to `$(SolutionDir)SDL3\...`.
- `SDL3.lib`, `SDL3_image.lib`, `SDL3_ttf.lib` are linked.
- SDL DLLs are copied to the output directory after each build via PostBuildEvent.
- The `assets/` folder is copied to the output directory after each build.
- C++ standard: **C++17**, Warning Level 3, Conformance Mode on.

### Build outputs
```
IronMeridian/bin/          (or x64/Release depending on config)
  IronMeridian.exe
  SDL3.dll
  SDL3_image.dll
  SDL3_ttf.dll
  assets/                  (config, levels, sprites, sounds)
```

## Build & Run (Linux — optional, Makefile)

```bash
make            # build IronMeridian
make run        # build and run
make test       # build and run the TileMap/Editor unit tests (22 tests)
make clean      # remove build artifacts
```

Requires SDL3 development headers. Optional SDL3_ttf / SDL3_image are auto-detected via `pkg-config`.

## Testing
```bash
make test    # unit tests (TileMap, Editor, procedural level gen)
make smoke   # headless end-to-end: runs 120 frames and fails on an empty level,
             # missing/disconnected player/boss, or a blank rendered frame
```
`make smoke` uses `SDL_VIDEODRIVER=dummy`/`SDL_AUDIODRIVER=dummy` and the game's
`--validate --frames N` mode (reads back the rendered frame and checks it is not blank).

## Project Structure
```
IronMeridian.sln             Visual Studio 2022 solution
IronMeridian.vcxproj         VS project (SDL3 paths, DLL/asset copy)
IronMeridian.vcxproj.filters Source/header file groupings
Makefile                     Linux build + test target
test_tilemap.cpp             Unit tests for TileMap and Editor
src/                         C++17 source and headers
  main.cpp                   Entry point
  game.cpp/.h                Game loop, window, renderer, level loading, camera, event queue
  player.cpp/.h              Player movement, combat, state machine, weapons, hoover
  enemy.cpp/.h               Enemy types and AI
  entity.cpp/.h              Base entity class
  projectile.cpp/.h          Projectiles
  projectile_pool.cpp/.h     Object pool for projectiles
  particle.cpp/.h            Particle system
  pickup.cpp/.h              Pickups
  pixelterrain.cpp/.h        Pixel-based destructible terrain and collision
  tilemap.cpp/.h             Level layout and spawn parsing
  file_manager.cpp/.h        Key=value config and level loading
  audiomanager.cpp/.h        SDL3 audio playback
  editor.cpp/.h              In-game level editor
  player_input.h             Normalised input (keyboard/mouse/controller)
assets/                      config.txt, level1.txt, level2.txt, levels/, sounds/, sprites, source .blend files
tools/                       Blender sprite pipeline, validators, smoke tests
SDL3/                        Bundled SDL3, SDL3_image, SDL3_ttf SDK (headers, libs, DLLs)
docs/                        AI development log, architecture, asset pipeline, playtesting
proposal.md                  Week 2 coursework proposal
report.md                    Coursework report
```

## Dependencies
- **SDL3** (required) — bundled under `SDL3/`
- **SDL3_image** (optional sprites) — bundled under `SDL3/`
- **SDL3_ttf** (optional text) — bundled under `SDL3/`
- **libxmp** (module music) — vendored source under `third_party/libxmp/` (LGPL-2.1)
- irrKlang not used; all audio via SDL3

## Submission notes
- Source code compiles in VS2022 with no warnings at Warning Level 3 / C++17.
- All dependencies (SDL3 headers, import libraries and DLLs) are included in the repo so the marker can build and run on the lab machine (SMB102).
- AI use is declared in `docs/AI_DEVELOPMENT_LOG.md`; all generated code was reviewed, compiled and tested before integration.

## Repository
Public GitHub: https://github.com/horsepie/IronMeridian
