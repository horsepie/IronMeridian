# Assets

## Sprites
- **Player**: `assets/player.png` — harbot_3000 walk cycle, 12 frames × 93×131 single row, all facing right. Left movement uses `SDL_FLIP_HORIZONTAL` in `Player::Render`. Source: `assets/harbot_3000/harbot_soul1–12.png`. Uses its own palette (palette check opt-in via `--no-palette-check`).
- **Enemies**: `assets/enemy.png` (Soldier), `assets/tank.png` (Tank), `assets/drone.png` (Drone), `assets/boss.png` (Boss) — 48px side-on walk cycles, 8 frames × 2 rows (dir2 right, dir6 left), produced by the Blender pipeline (`tools/mechlib.py`, `tools/render_mech.py`, `tools/postprocess_sprites.py`, `tools/build_sheet.py --side-only`). All VALIDATE PASS at 48px.
- Legacy 32px strips remain under `assets/legacy/`.
- Game-ready sheets are built by `tools/build_sheet.py` (rows = 8 directions, columns = animation frames) with a layout JSON sidecar.

## Font
- `assets/font.ttf` (vendored Liberation Sans) for SDL3_ttf.

## Audio
- `assets/sounds/*.wav` (generated simple tones).

## Pipeline
- `tools/mechlib.py` (build library) -> `tools/render_mech.py` (8-dir renders) -> `tools/postprocess_sprites.py` (downsample/outline/palette/sheets) -> `tools/validate_sprites.py` (acceptance gate) -> `tools/build_sheet.py` (game sheets).
- Make targets: `make sprites`, `make sprites-post`, `make sprites-validate` (`SPRITE_OUT`/`BLENDER` overridable).
- Rules: fixed palettes (`tools/palettes.py`), never median-cut; dither <= 3 at 64px; panel strips >= 0.05u; emissives must stay in gamut; 1px `#12100F` outline in post-process.
- `tools/legacy/` holds the superseded v8-v11 scripts. Workflow: `tools/README.md`; spec: `docs/ASSET_PIPELINE_HANDOFF.md` section 0.
