# Tools — Iron Meridian sprite pipeline

Deterministic Blender -> pixel-art pipeline for the mecha sprites.
The authoritative project spec is `docs/ASSET_PIPELINE_HANDOFF.md` (section 0).
This file is the practical how-to.

## Files

| File | Role |
|---|---|
| `mechlib.py` | Blender build library: exact primitives, bevel + panel helpers, 6-8 band toon materials, parametric mech, auto-framed ortho camera, light rig, 8-direction render loop. |
| `render_mech.py` | Render entry point. CLI (`blender -b ... --`) or import from MCP. |
| `postprocess_sprites.py` | 4x box downsample, alpha threshold, 1px outline, fixed-palette quantize (+ optional Bayer dither), stats JSON, contact / silhouette / game-context sheets. |
| `palettes.py` | Fixed 16-colour per-faction palettes. Source of truth for colour. |
| `validate_sprites.py` | Acceptance gate: size, margins, colour count, palette conformance, connected components, IoU between directions, accent-colour presence. |
| `build_sheet.py` | Assembles game-ready sheets: rows = 8 directions, columns = animation frames. |
| `legacy/` | v8-v11 scripts, superseded. Do not use. |

## Prerequisites

- Blender 5.x in `PATH` (override with `make BLENDER=/path/to/blender ...`).
- Python 3 with Pillow (for `postprocess_sprites.py`, `validate_sprites.py`, `build_sheet.py`).
- For interactive work: Blender GUI + the MCP addon (port 9876). Background mode cannot serve MCP.

## Two workflows

### A. Interactive iteration (recommended while shaping geometry)

Requires Blender GUI running (`nohup blender > /tmp/blender.log 2>&1 &`, wait for port 9876).
From the MCP `execute_blender_code` tool:

```python
import sys, importlib
sys.path.insert(0, "tools")
import mechlib, render_mech
importlib.reload(mechlib); importlib.reload(render_mech)  # pick up edits on disk
render_mech.run(look="blockout", out_dir="/tmp/mech_iter", size=64, ss=4, dirs=8)
```

Then inspect `/tmp/mech_iter/contact_raw.png` (256px) and `contact.png` (64px,
requires a postprocess run). Screenshot views via the `look` MCP tool.

### B. Headless CLI (deterministic final renders)

From the repo root:

```sh
make sprites SPRITE_OUT=/tmp/mech_vNN          # render 8 dirs, 4x supersample, final look
make sprites-post SPRITE_OUT=/tmp/mech_vNN     # downsample + outline + palette + sheets
make sprites-validate SPRITE_OUT=/tmp/mech_vNN # acceptance gate
```

Equivalent direct calls:

```sh
blender -b --python tools/render_mech.py -- --look final \
    --out /tmp/mech_vNN --size 64 --ss 4 --dirs 8 \
    --save-blend assets/source/mech_player_vNN.blend

python3 tools/postprocess_sprites.py --raw /tmp/mech_vNN/raw --out /tmp/mech_vNN \
    --variant player --size 64 --palette player --dirs 8

python3 tools/validate_sprites.py --dir /tmp/mech_vNN --size 64 --palette player --dirs 8
```

Use `--look blockout` (flat gray clay) for silhouette review and `--no-detail`
to drop greebles/panels for faster iterations.

## Step-by-step: shipping a new mech or variant

1. Edit the build in `mechlib.py` (`build_mech` or a new builder; reuse the
   primitive/material/camera helpers).
2. Blockout pass: `--look blockout`, review silhouette at 1x (`contact_raw.png`).
   Approve proportion before adding detail.
3. Detail pass: panels/greebles, then `--look final`; save the `.blend` under
   `assets/source/`.
4. Post-process, then run the `validate_sprites.py` gate until clean.
5. Present `contact.png`, `contact_raw.png`, `game_context.png` paths to the user.
6. On approval: freeze (commit script + blend + sheets) and continue to the next
   variant / animation / integration step.

## Parameter reference

`render_mech.py`: `--look final|blockout`, `--out DIR`, `--size PX` (64 player/boss,
48 enemies), `--ss N` (supersample, keep 4), `--dirs N` (8), `--save-blend PATH`,
`--no-detail`, `--build mk1|mk2`, `--head box|band|slits`, `--elevation DEG`
(default 16), `--azimuth-bias DEG[,DEG...]` (default `"0,0,-15,0,0,0,15,0"`;
side-biased: dirs 2/6 at +/-15 deg for 3/4 side profiles; pass `"0"` for pure
cardinal), `--anim-cycle idle|walk|attack` (side-view animation cycle; mk2 only),
`--frame-count N` (frames per animated dir: idle 4, walk 8, attack 4),
`--anim-dirs DIRS` (default `"2,6"` = side views).

`postprocess_sprites.py`: `--raw RAWDIR`, `--out DIR`, `--variant NAME`, `--size PX`,
`--palette player|enemy|boss|blockout`, `--dither FLOAT` (<=3 at 64px; 0 disables),
`--dirs N`, `--frame-count N` (1 = static), `--anim-dirs DIRS` (default `"2,6"`).
Animated dirs produce `{variant}_dir{i}_f{k}.png`; non-animated dirs produce
`{variant}_dir{i}.png`. Contact sheets flatten all frames across columns.

`validate_sprites.py`: `--dir DIR` (or positional frame paths), `--size PX`,
`--palette NAME`, `--dirs N`, `--min-margin PX`, `--coverage LO HI`.

`build_sheet.py`: `--frames DIR`, `--out PATH`, `--size PX`, `--dirs N`,
`--frame-count N`. Output layout: each row is one direction (front at top),
each column one animation frame. `--side-only` emits only the side-on dirs
(2/6) rows for side-scroller-focused sheets.

`make_gif.py`: `--frames DIR`, `--out GIF`, `--variant NAME`, `--cycle idle|walk|attack`,
`--dir 2|6|both` (default both), `--duration MS` (default 100), `--loop N`
(default 0 = infinite), `--scale N` (nearest-neighbour upscale, default 2),
`--frame-count N` (auto-detected if omitted). Writes an animated GIF preview
of the side-on frames; with `--dir both` writes `{stem}_dir2.gif` and
`{stem}_dir6.gif`.

`camera_probe.py`: `--out DIR`, `--size PX`, `--ss N`, `--dirs N` (must be 8).
Renders the five A-E elevation/bias variants with final materials, the band cowl
and no rifle. `build_camera_probe_sheet.py --probe DIR` post-processes every
variant into `<variant>/player_dirN.png`, writes 4x/2x review sheets and
`probe_stats.json`. Current production camera is variant B (16° elevation, no
bias); see handoff §0.5c.

## Conventions (the non-negotiables)

- Exact-dimension primitives only. `primitive_cube_add` defaults to size=2 and
  stays a live trap: always build via `mechlib.box/cyl/sphere`.
- 1 unit ~= 15 px at the 64 px sprite scale. Mech faces -Y, feet at z=0,
  azimuth 0 = front view.
- Auto-frame the camera from the world bbox (`setup_camera`); never hardcode
  `ortho_scale`. Keep >=1px transparent margin. Framing and rendering must use
  the same azimuth list so per-direction bias cannot crop a view.
- Supersample 4x (256) then BOX-downsample. Geometry/panels thinner than ~0.05u
  do not survive at 64px; do not model sub-pixel detail.
- Fixed palette after render; never median-cut (that is what made v11 muddy).
- Dither <= 3 at 64px, else white armour gets gray speckles.
- Emissives: keep `colour * strength` in gamut (channels <= 1.0). Blown-out
  pixels snap to the wrong palette entry (the cyan-visor-to-white bug).
- 1px `#12100F` outline in Python only. No solidify modifiers, no world fog.
- Review at 4x and 1x before every user review. Save sheets under `/tmp/` and
  report the paths.

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| Armour speckled / noisy at 64px | Dither too strong; sub-pixel panel lines | `--dither 3` (or 0); panel strips >= 0.05u tall |
| Washed-out midtones, "blurry" | Panels thinner than one output pixel averaged into armour | Thicken panels to >= 0.05u, keep `--ss 4` |
| Emissive accent missing (e.g. cyan visor) | Emission blows out (>1.0) and nearest-maps to bone/white | Emission strength 1.0 with the palette colour; verify with a pixel audit |
| Sprite cropped top/bottom | Hardcoded ortho scale | Use `setup_camera` bbox framing; check `MECH bbox` print |
| Parts 2x too big | `primitive_cube_add` default size | Build via `mechlib.box/...` with exact dims |
| Weird dark render | Toon ramp positions too high | Keep ramp stops in the 0.00-0.46 range |
| Direction frames differ in size | Per-frame framing | Auto-framing and union bbox across animation frames |
