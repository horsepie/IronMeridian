# AGENTS

## Purpose
Iron Meridian is a 2D side-scrolling twin-stick mecha shooter prototype (C++17, SDL3) for COMP3016. This file gives repo-specific guidance for OpenCode sessions.

## Build and Run
- `make` builds `IronMeridian`.
- `make run` builds and runs.
- `make clean` removes `build/` and the binary.
- Optional SDL3_ttf / SDL3_image are auto-detected via pkg-config; core builds with SDL3 only.
- Compiler flags: `-std=c++17 -Wall -Wextra -Wpedantic`; keep warnings at zero.

## Entry Points and Ownership
- `src/main.cpp`: entry point.
- `src/game.cpp/.h`: game loop, state, camera, rendering, level loading, audio.
- `src/player.cpp/.h`: movement, weapons, health, collider, arm rendering.
- `src/enemy.cpp/.h`: enemy types and AI.
- `src/pixelterrain.cpp/.h`: pixel-based destructible terrain and collision.
- `src/tilemap.cpp/.h`: level layout and spawn parsing.
- `src/audiomanager.cpp/.h`: SDL3 audio playback.
- `src/file_manager.cpp/.h`: key=value config/level loading.
- `assets/`: config, level, sprites, sounds, source `.blend` files.
- `tools/`: Blender sprite pipeline (see Asset Pipeline below).
- `assets/source/`: current `.blend` sources; `assets/*/legacy/` and `tools/legacy/`: do not use.

## Architecture Notes
- `TileMap` is only for layout and spawns; `PixelTerrain` is the collision/destruction source of truth.
- Player render size (32x32) differs from collider size (14x20, centered). This is legacy until the 64px sprite integration lands.
- Camera leads toward the mouse by 35% of the player-to-cursor vector.
- Logical presentation is 320x240 with integer scaling (moving to 640x360 during sprite integration).
- Nearest-neighbor scaling is set as the default texture scale mode.
- Fullscreen mouse aiming requires `SDL_ConvertEventToRenderCoordinates`.
- All rendering is done into a 1x 320x240 render target, then blitted.

## Data Formats
- `assets/config.txt`: `title`, `width`, `height`.
- `assets/level1.txt` and `assets/level2.txt`: `width`, `height`, `tilesize`, `tiles:` grid (`.`, `#`, `D`), `spawns:` lines (`player`, `enemy_<type>`, `pickup_<type>`).

## Asset Pipeline
The authoritative spec is `docs/ASSET_PIPELINE_HANDOFF.md` (read section 0 first).
Full workflow and troubleshooting: `tools/README.md`.

Toolchain:
- `tools/mechlib.py`: deterministic Blender build library (exact primitives, toon materials, parametric mech, auto-framed 8-direction camera, render loop).
- `tools/render_mech.py`: render entry point (CLI or MCP import).
- `tools/postprocess_sprites.py`: box downsample, alpha threshold, 1px outline, fixed-palette quantize + dither, stats JSON, contact sheets.
- `tools/palettes.py`: fixed per-faction palettes. Never median-cut.
- `tools/validate_sprites.py`: acceptance gate (size, margins, colours, palette conformance, components, IoU, accents).
- `tools/build_sheet.py`: game-ready sheets (rows = 8 directions x columns = animation frame).

Commands (from repo root):
- Render + post-process + validate: `make sprites && make sprites-post && make sprites-validate` (`SPRITE_OUT` defaults to `/tmp/mech_iter`, `BLENDER ?= blender`).
- Direct: `blender -b --python tools/render_mech.py -- --look final --out /tmp/mech_vNN --size 64 --ss 4`
- Post: `python3 tools/postprocess_sprites.py --raw /tmp/mech_vNN/raw --out /tmp/mech_vNN --variant player --size 64 --palette player --dirs 8`
- Validate: `python3 tools/validate_sprites.py --dir /tmp/mech_vNN --size 64 --palette player --dirs 8`

Interactive iteration (MCP, Blender GUI required, port 9876):
```python
import sys, importlib
sys.path.insert(0, "tools")
import mechlib, render_mech
importlib.reload(mechlib); importlib.reload(render_mech)
render_mech.run(look="blockout", out_dir="/tmp/mech_iter", size=64, ss=4, dirs=8)
```

Hard rules (learned, do not relearn):
- Exact-dimension primitives only; never `primitive_cube_add` defaults (size=2 doubles scales).
- Auto-frame the ortho camera from the model bbox; keep >=1px margins; use a union bbox across animation frames.
- Supersample 4x (256px) and box-downsample; detail narrower than ~0.05u does not survive at 64px.
- Fixed palette after render, never median-cut per frame. Dither <= 3 at 64px or armour speckles.
- Emissive materials: keep strength where all channels stay <= 1.0 (palette colour x strength in gamut), or blown-out pixels snap to the wrong palette entry.
- 1px #12100F outline in Python post-process only; no solidify, no fog.
- Sprite sizes: player/boss 64px, enemies 48px, 8 directions. Animation: idle 4 / walk 8 / attack 4 (player, boss); 2/4/2 fodder.
- Review every iteration at 4x and 1x; save contact sheets under `/tmp/` and give the user the path.

## Conventions
- C++17, 4-space indentation, no comments unless needed.
- Prefer modern C++ (smart pointers, `std::string`).
- Commit incrementally with meaningful messages; commit the deterministic script, `.blend` and approved renders together.
- Keep build artifacts out of git (`IronMeridian`, `__pycache__/`, `*.blend1` are ignored).
