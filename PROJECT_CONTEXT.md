# Iron Meridian - Project Context (for LLM sessions)

## Summary
Iron Meridian is a 2D side-scrolling twin-stick mecha shooter prototype built in C++17 with SDL3. It is a COMP3016 (Immersive Game Technologies) coursework project. The game runs at a 320x240 logical resolution with integer scaling, features pixel-based destructible terrain, procedural audio, and SDL3_ttf/SDL3_image optional support.

## Quick Start
- Build: `make`
- Run: `make run`
- Clean: `make clean`
- Requires: SDL3 dev headers. Optional: SDL3_ttf, SDL3_image (auto-detected via pkg-config).

## Controls
- WASD / Arrows: move
- Mouse: aim
- Left click: fire primary (Vulcan/Laser/Punch)
- Right click: fire missile
- 1/2/3: select weapon
- Space: dash
- Shift: shield
- W (airborne): hover (uses fuel)
- P: pause
- R: restart (after game over/victory)
- ESC: quit

## File Map
- `src/main.cpp`: entry point.
- `src/game.h/.cpp`: game loop, state, camera, rendering, level loading, audio.
- `src/player.h/.cpp`: player movement, weapons, health, collider, arm rendering.
- `src/enemy.h/.cpp`: enemy types and AI.
- `src/entity.h`: base entity interface.
- `src/projectile.h/.cpp`: bullets, missiles, lasers.
- `src/pickup.h/.cpp`: health/ammo/power pickups.
- `src/particle.h/.cpp`: particle system.
- `src/pixelterrain.h/.cpp`: pixel-based destructible terrain.
- `src/tilemap.h/.cpp`: tile loading and queries.
- `src/audiomanager.h/.cpp`: SDL3 audio playback.
- `src/file_manager.h/.cpp`: key=value file loader.
- `assets/`: config, level, sprites (incl. `arm.png`), sounds, source `.blend` files.
- `tools/`: Blender render script, validation, contact sheet.
- `proposal.md`: coursework proposal.

## Architecture
- `Game` owns window/renderer, state, entities, camera, audio.
- `TileMap` loads level layout and spawn markers.
- `PixelTerrain` rasterizes tiles into a pixel mask for destruction and collision.
- `Player` handles input, physics, weapons, health.
- `Enemy` types: turret, drone, soldier, tank, boss.
- `Projectile` handles movement and collision (pixel terrain + entities).
- `ParticleSystem` handles debris/explosions.
- `AudioManager` plays WAVs via SDL3 audio streams.

## Data Formats
### config.txt
```
title=Iron Meridian
width=320
height=240
```
### level.txt
- `width`, `height`, `tilesize`
- `tiles:` followed by grid rows (`.` empty, `#` solid, `D` destructible)
- `spawns:` followed by lines: `player x y`, `enemy_<type> x y`, `pickup_<type> x y`

## Asset Pipeline
- `tools/mechlib.py`: deterministic Blender build library (exact primitives, toon materials, parametric mech, auto-framed 8-direction camera).
- `tools/render_mech.py`: render entry point (CLI + MCP import).
- `tools/postprocess_sprites.py`: downsample, 1px outline, fixed-palette quantize + dither, stats, contact sheets.
- `tools/palettes.py`: fixed per-faction palettes (never median-cut).
- `tools/validate_sprites.py`: acceptance gate (size, margins, palette conformance, components, IoU, accents).
- `tools/build_sheet.py`: game-ready sheets (rows = 8 directions, columns = animation frames) + layout JSON.
- Make targets: `make sprites`, `make sprites-post`, `make sprites-validate` (`SPRITE_OUT`/`BLENDER` overridable).
- Source `.blend` files in `assets/source/`; superseded versions under `*/legacy/` (do not use).
- Workflow and troubleshooting: `tools/README.md`; full spec: `docs/ASSET_PIPELINE_HANDOFF.md` §0.

## Known Issues / Next Steps
- All rendering is baked into a 1x 320x240 target before integer upscale.
- No save system or high scores.
- Enemy AI is basic.
- Contact sheet is generated, not tracked.
- Mecha sprite overhaul in progress: v14 (Mk I) passes the pixel gates but reads too tall; Mk II "stocky" pass (w/h ~0.8) is next, then enemy variants, animation and 640x360 integration.

## Git
- Main branch: `main`.
- Commits are incremental; build artifacts ignored.
