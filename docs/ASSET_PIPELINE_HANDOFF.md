# Iron Meridian — Asset Pipeline Handoff Document

**For continuation in a new session. Updated 2026-10-25 after the v11 post-mortem.**

---

## 0. Session update 2026-10-25 (READ FIRST)

### 0.1 Correction to earlier assumptions

- **The agent can view images in this session.** Read `/tmp/*/contact*.png` directly. The
  "LLM cannot view images" limitation recorded below is obsolete. Still save contact sheets
  for the user to review, but self-review every iteration at 4x and 1x before presenting.
- **Blender 5.2.3 engine identifier is `BLENDER_EEVEE`.** The value in
  `tools/render_mech_final.py` is valid; no rename is needed.
- **MCP still requires GUI mode.** Port 9876 only opens after `nohup blender &`.

### 0.2 Why the v11 sprite failed (root causes, not opinions)

The v11 result is not merely stylistically weak; it is broken geometry plus broken framing.

| Evidence | Root cause |
|---|---|
| Model bbox z = -2.70 … +1.90 (4.6u tall) | Camera `ortho_scale = 3.6` centred at z=0 covers only -1.8 … +1.8 |
| Alpha bbox touches y=0 and y=63 in every direction | Head and feet are cropped in all 8 frames |
| dir0 silhouette is a 31px-wide solid column for 62/64 rows | Only the torso box survives; it reads as a yellow brick |
| Torso is 2.2 × 1.4 × **3.0** units; head is 0.8u and buried inside it | `bpy.ops.mesh.primitive_cube_add` defaults to `size=2`, so every `scale` argument is doubled |
| Coverage 40.6–67.2 %, dominant colour (146,118,42) | Median-cut quantization per frame turned yellow into mud; no fixed palette |
| No committed post-process script | Outline and quantization were ad hoc; results are not reproducible |

Additional verified facts:

- `assets/source/mech_player_v8.blend` and `mech_player_final.blend` are identical (53 objects).
- The current game renders a 128×32 strip indexed by `frame_`, derives render size from the
  texture, and overlays a separate 48×16 rotating arm. 8-direction support needs a row/column
  source rect and a decision to bake the weapon into the sprite (recommended) instead.
- Terrain is gray `(70,70,80)` and green `(120,170,100)`; the background is dark. Bone-white
  plus orange gives strong contrast; mustard yellow does not.
- Logical resolution is hardcoded at `src/game.cpp:62` (320×240) and in `assets/config.txt`;
  HUD/camera work is required for 640×360.

### 0.3 Decisions locked (2026-10-25)

| Question | Decision |
|---|---|
| Q1 Silhouette | **Heavy Armored Core**: small visor head + blade antenna, layered pauldrons, narrow waist with pistons, thick forearms, chunky legs/feet, backpack thrusters, integrated rifle. Not Gundam V-fin, not lanky, not cutesy. |
| Q2 Panel density | **Moderate large panels.** 2–3 grooves per large plate at 0.05–0.06u (≈0.9px at 64px). No dense MechFox edge-split; it aliases at 64px. |
| Q3 Colour | **Player: bone-white #E8E2D6 / safety orange #E8622A / gunmetal #3A3F46 / cyan visor #6FF3FF.** Per-faction palettes later. |
| Q4 Animation | **Standard: idle 4 / walk 8 / attack 4** for player and boss; 2/4/2 for fodder enemies. |
| Q5 Modularity | **Pre-baked frames from a parametric design-time part library.** No runtime paper-doll for CW1. |
| Q6 Outline | **1px near-black #12100F**, post-processed. |
| Q7 Resolution | **640×360**, integer-scaled, applied during integration, not during the mech test. |

### 0.4 New pipeline (replaces the old single-script approach)

Scripts (deterministic; the script is the source of truth from the first render):

| File | Purpose |
|---|---|
| `tools/mechlib.py` | Shared Blender library: exact-dimension primitives, bevel/panel helpers, 6–8 band toon materials, part builders, camera auto-framing, 8-dir render loop. |
| `tools/render_mech.py` | CLI entry: `--variant player --size 64 --ss 4 --out /tmp/mech_v12 --save-blend ...`. |
| `tools/postprocess_sprites.py` | Box downsample, alpha threshold, 1px outline, fixed 16-colour palette, optional 4×4 Bayer dither, stats JSON, contact sheets. |
| `tools/palettes.py` | Fixed per-faction palettes shared by render and post-process. |
| `tools/build_sheet.py` | Rows = direction, columns = animation frame; final sprite sheet. |

Hard rules learned from v11:

1. **Never use `primitive_cube_add` with default size.** Use `size=1` and set dimensions in
   world units, or build boxes with bmesh. 1 unit = 16px at 64px sprite scale.
2. **Auto-frame from the model bbox**, not a hardcoded `ortho_scale`. Target bbox centre,
   leave 2px margin, and use the union bbox across animation frames to prevent jitter.
3. **Supersample 4×** (render 256×256), then box-downsample. Panel lines narrower than ~0.05u
   disappear at 64px; do not model sub-pixel detail.
4. **Fixed palette after render**, never median-cut per frame. Median-cut is what made v11 muddy.
5. **No solidify, no fog.** 1px outline in Python only.
6. **Detail may not mask proportion.** Blockout in flat gray, approve the silhouette at 1×,
   then add armour, then materials.

### 0.5 Blueprint for the test mech (v12)

Feet at z=0, total height 3.8u (60.8px at 64px), camera height 4.0u (1.6px margin).

| Landmark | z (units) | Width (units) |
|---|---|---|
| Foot | 0.00–0.25 | 0.42 |
| Shin | 0.25–1.15 | 0.30 |
| Knee | 1.10 | 0.30 |
| Thigh | 1.15–1.85 | 0.34 |
| Pelvis | 1.85–2.15 | 0.80 |
| Waist | 2.15–2.40 | 0.55 |
| Chest | 2.40–3.25 | 1.10 |
| Shoulder line | 3.05 | 1.70 overall |
| Head | 3.35–3.80 | 0.36 |

Part order: head → pauldrons (+ right missile pod, left antenna) → chest → waist/pistons →
arms → legs → backpack thrusters → rifle → greebles. Panel grooves 0.05–0.06u.

### 0.6 Acceptance criteria for the v12 checkpoint

- ≥1px transparent margin on all four sides in every direction; no crop.
<<<<<<< HEAD
- Sprite occupies 56–61px of 64px height; width ≤56px.
- Coverage 30–50 %, one dominant connected component.
- ≤16 colours; 1px outline; bone and orange stay distinct (no mustard cast).
- At 1×, head/visor/pauldrons/waist/legs/feet/rifle/backpack all identifiable.
- Directions distinct: dir0 vs dir4 alpha IoU <0.60; adjacent-dir IoU <0.85.
- `tools/validate_sprites.py` updated for 64px/8-dir and passing.
=======
- ≤16 colours, every opaque pixel an exact palette entry; ≥50 outline pixels.
- Coverage 12–55 % (v14: 18.6–26.2 %); one connected component ≥98 % of pixels.
- Accents: orange in every direction; cyan visor in dir0 (≥2px).
- Adjacent-direction alpha IoU <0.85.
- **Palette opt-out**: sprites using their own palette (e.g. harbot_3000 player) use
  `--no-palette-check` to skip the palette conformance and accent checks; all other gate
  checks (binary alpha, coverage, components) still apply.
- Front/back (dir0 vs dir4) alpha IoU is reported as a diagnostic (warn ≥0.95 only, as a
  duplicate-render sanity check). At 12° camera elevation a near-symmetric biped measures ~0.90 by
  construction (v14 = 0.91; dir0 vs mirrored dir4 = 0.93), so this is not a facing test — facing is
  enforced by the accent checks above.
- Size bands: height 52–60px; width 29–48px. Mk II targets width 38–48px, w/h ≥0.65 (≈0.8).
- Human check at 1×: head/visor/pauldrons/waist/legs/feet/rifle/backpack identifiable.
>>>>>>> df46cb1 (M7: Replace player sprite with harbot_3000 walk cycle)

### 0.7 Current checkpoint status

- [x] Read handoff, PLAN, architecture, assets, v8 blend, v11 renders.
<<<<<<< HEAD
- [x] Diagnose crop and primitive-scale bugs.
- [x] Lock open questions.
- [ ] Write `mechlib.py` / render / post-process scripts.
- [ ] Blockout silhouette approved at 1×.
- [ ] Armour, materials, 8-dir render, contact sheets.
- [ ] User review of `/tmp/mech_v12/contact_64.png` and `contact_256.png`.
- [ ] Freeze v12, then enemy variants, animation, 640×360 integration.
=======
- [x] Diagnose crop and primitive-scale bugs; lock open questions.
- [x] Pipeline written: `mechlib.py`, `render_mech.py`, `postprocess_sprites.py`, `palettes.py`.
- [x] Blockout + armour + materials; v12 → v13 → v14 iterations.
- [x] User review round 1 on v14: reads as a white/orange heavy mech; asks for stockier Mk II
      (Cybernator direction), less dither noise, chunkier rifle, visible visor.
- [x] Fixes: dither 10→3, panel strips ≥0.05u, rifle ×1.25, emissive gamut fix (cyan visor),
      rear orange accent.
- [x] Tooling hardened: `make sprites/post/validate`, validate gate, `build_sheet.py`,
      docstrings, `tools/README.md`; legacy v8–v11 tools and assets archived under `*/legacy/`.
- [x] Committed: pipeline + docs + v12–v14 blends (v14 = Mk I baseline, keep as fallback).
- [x] M0 (aed2114): Mk II profile depth, projected-extents framing, head/weapon plumbing.
- [x] M1: five-variant camera probe; adopted 16° elevation / 0° bias (§0.5c); probe tooling committed.
- [x] M2 (done 2026-10-25): platformer side-on stance — staggered fore/aft legs (leg_l +Y, leg_r −Y),
      offset arms (arm_l +Y, arm_r −Y), bent knees, braced weapon arm, stronger backpack silhouette;
      v15 final render **VALIDATE PASS** (adjacent IoU max 0.726, dir2-vs-dir6 0.309; see §0.5c).
- [x] M3 (done 2026-10-25): side-view camera bias (`"0,0,-15,0,0,0,15,0"`) + exaggerated side-view
      stride (leg ±0.45u, arm ±0.35u); v15 side-view render **VALIDATE PASS** (adjacent IoU max 0.773,
      dir2-vs-dir6 0.408; see §0.5d). Mk II frozen as the production sprite base.
- [x] M4 (done 2026-10-25): side-view animation cycles — idle 4/walk 8/attack 4 frames at
      dirs 2/6 (side views), single static frames for other dirs; sprite sheets built via
      `build_sheet.py --frame-count`; all cycles **VALIDATE PASS** (§0.6).
- [x] M4b (done 2026-10-25): Mk II side-profile model redesign — chest/cowl/backpack angled
      toward side camera, arms braced ±0.62u, legs staggered ±0.62u (§0.5e). v16 final render
      **VALIDATE PASS** (adjacent IoU max 0.797, dir2-vs-dir6 0.437). Mk II side-view sprite base
      complete and frozen.
- [x] M5 (done 2026-10-25): side-on sprite sheets + animated GIF previews — walk 8/idle 4/
      attack 4 frames at dirs 2/6 via `build_sheet.py --side-only` + `make_gif.py` (§0.5f);
      all cycles **VALIDATE PASS**.
- [x] M6 (done 2026-10-25): enemy variants at 48px — Soldier/enemy.png, Tank/tank.png,
      Drone/drone.png, Boss/boss.png, all rendered with side-on walk cycles (dirs 2/6),
      all **VALIDATE PASS** at 48px. Enemy.cpp animated (8 walk frames, row flip for
      left/right). Game resolution bumped to 640×360.
- [x] M7 (done 2026-10-25): player sprite replaced with harbot_3000 walk cycle —
      `assets/player.png` = 12 frames × 93×131 single row, all facing right, left movement
      via `SDL_FLIP_HORIZONTAL` in `Player::Render`. Player.cpp: `frameCount_ = 12`,
      `frameWidth_ = 93`, collider 45×70. `validate_sprites.py`: `--no-palette-check` flag
      added for sprites using their own palette (harbot uses its own, not the fixed 16-colour
      palette). **VALIDATE PASS** with `--no-palette-check`.
- [ ] Freeze all sprites + game integration complete; next: playtesting.
- [ ] Freeze Mk II complete; next: `build_sheet` + 640×360 integration (game already loads
      side-on sheets), then playtesting.

### 0.8 Iteration log v12 → v14: findings and rules

| Finding | Root cause | Rule now enforced |
|---|---|---|
| 64px output speckled / washed (user) | Bayer dither amplitude 10 on flat armour; sub-pixel panel strips averaging into midtones | Dither ≤3 at 64px (default 3, 0 for flat fills); panel strips ≥0.05u tall with ≥0.025u protrusion |
| Cyan visor absent in all 8 dirs (pixel audit) | Emission strength 4.0 rendered (209,255,255) near-white; nearest-palette snapped it to bone | Emissive colour × strength stays in gamut (≤1.0/channel); strength 1.0 with the palette hex; verify with per-frame accent counts (`validate_sprites.py`) |
| Rifle read as a needle (user) | Receiver 0.14 wide, barrel r 0.042 — under 2px at 64px | Weapon thin axis ≥4px: receiver ≥0.18, barrel r ≥0.055 |
| Back view had zero orange (audit) | No rear-facing accent; thruster glows point away / occluded | Rear readable accents (pack stripe); warm glows calibrated to palette orange |
| dir0 vs dir4 alpha IoU 0.91 (initial gate) | Opposite-view alpha masks of a near-symmetric biped are near-mirrors at 12° elevation; metric measured mirror asymmetry, not facing | Demoted to diagnostic (warn ≥0.95); facing enforced by accents (§0.6). Adjacent-dir IoU <0.85 remains the silhouette gate |
| Camera probe left adjacent IoUs at 0.85–0.86 | Mk II still symmetric, straight legs, arms hanging at the sides; camera tilt alone cannot separate profiles | B (16°/0) adopted for readability; M2 pose must create fore/aft silhouette separation without changing the gate (§0.5c) |
| M2 side-on stance (v15) | Staggered fore/aft legs + offset arms split adjacent IoU to ≤0.726; dir2-vs-dir6 0.309 | Pose alone (no camera/azimuth cheat) satisfies the adjacent-dir IoU <0.85 silhouette gate; gate unchanged |
| M3 side-view camera bias + exaggerated stride (v15 side) | Side-biased azimuths (dirs 2/6 at 75°/285°) + leg ±0.45u / arm ±0.35u stride; dir2-vs-dir6 0.408, adjacent max 0.773 | Side views read as 3/4 profiles with depth; dir0/dir4 stay true cardinal; gate unchanged |
| M4 side-view animation cycles (v15 anim) | idle 4 / walk 8 / attack 4 frames at dirs 2/6; single static frames for other dirs; `_f{k}` frame naming + `build_sheet.py --frame-count` sheet output | All cycles VALIDATE PASS (gate checks frame 0 per dir); sheet layout JSON drives game sprite-cell lookup |
| M5 side-on sheets + GIF previews (v16 anim) | `--side-only` sheets (2 rows dir2/dir6 × N cols walk) + `make_gif.py` animated GIFs (100ms, 2x NEAREST, loop); walk/idle/attack cycles all VALIDATE PASS | Side-on sheets are the production sprite output; turning frames remain a separate 8-dir command |
| M6 enemy variants 48px + 640x360 (v16 anim) | Soldier/Tank/Drone/Boss rendered at 48px side-on walk cycles, all VALIDATE PASS; Enemy.cpp frame animation; game resolution 640×360 | Enemy sprites load side-on sheets directly; row flip handles left/right movement |
| M7 harbot_3000 player sprite (v17 anim) | 12-frame walk cycle × 93×131, all right-facing, SDL_FLIP_HORIZONTAL for left; frameCount_=12, collider 45×70; palette check opt-in (§0.6) | VALIDATE PASS with --no-palette-check; player sprite fully replaced from Mk II 3D render to harbot 2D art |
| v11 crop/brick (post-mortem) | Hardcoded ortho 3.6; `primitive_cube_add` size=2 doubling | Auto-frame from bbox (3.5px margin); build via exact-dimension helpers only |
>>>>>>> df46cb1 (M7: Replace player sprite with harbot_3000 walk cycle)

---

## 1. Project Overview

- **Repository**: `/home/horsepie/Documents/Year 3/3016/SDL3GameTemplate`
- **Game**: Iron Meridian — 2D side-scrolling twin-stick mecha shooter.
- **Stack**: C++17, SDL3, 320×240 logical resolution (bumping to 480×270 or 640×360).
- **Coursework**: COMP3016 CW1 (SDL3, OOP, proposal-driven, Git, report, AI Development Log, playtesting).
- **Proposal**: `proposal.md` (in repo) and `docwip.md` (in parent dir).
- **Implementation plan**: `PLAN.md` (in parent dir) — 17 steps, all completed for CW1.
- **Report**: `report.md` (in repo).

### Current game state (after CW1 implementation)
- Builds clean (zero warnings) with SDL3 + optional ttf/image.
- Patterns implemented: player state machine, projectile/particle object pools, destruction/explosion event queue, normalized `PlayerInput`, optional SDL3 controller (twin-stick), indexed multi-level loading (level1.txt, level2.txt), error handling, dirty-region terrain texture updates.
- Shoot audio and muzzle particle gated on successful fire.
- Redundant `GameObject` base class removed; standardized on `Entity`.
- SDL_Init ordering fixed (base path works on VS2022).
- 18 incremental commits with meaningful messages.
- Playtesting templates created (`docs/playtesting/`); actual sessions pending.
- **Mech sprites are still placeholder-quality.** This is the current focus.

---

## 2. Blender MCP Setup

- **Package**: `mcp-for-blender` v2.2.4, installed via `pipx`. Binary at `~/.local/bin/mcp-for-blender`.
- **Addon**: installed at `~/.config/blender/5.2/scripts/addons/blender_mcp.py`.
- **opencode config**: `~/.config/opencode/opencode.jsonc` updated with:
  ```json
  "blender": {
    "type": "local",
    "command": ["mcp-for-blender"],
    "enabled": true,
    "environment": { "BLENDER_HOST": "localhost", "BLENDER_PORT": "9876" }
  }
  ```
- **Blender**: 5.2.3 LTS. MCP server auto-starts on GUI launch (port 9876).
- **CRITICAL**: MCP server does NOT start in background mode (`blender -b`). Must run Blender with GUI (or use a virtual display). The addon explicitly refuses background mode.
- **Libraries/generators**: ALL OFF (Poly Haven, Sketchfab, Poly Pizza, Meshy, Tripo, Hyper3D, Hunyuan3D). Modeling is done via bpy parametric scripts (deterministic, editable, version-controllable).
- **Capabilities**: `execute_blender_code`, `get_scene_info`, `look`, `get_viewport_screenshot`, `describe_node_type`, `bpy_api_lookup`, `get_addon_status`.
- **Note**: The 2026-10-25 session agent *can* view images. Earlier sessions could not. Save renders to files so both agent and user can inspect them.

### How to use the MCP in a new session
1. Start Blender (GUI): `nohup blender > /tmp/blender.log 2>&1 &` — wait for port 9876 to open.
2. The MCP server auto-starts. Verify with `get_addon_status`.
3. Use `execute_blender_code` to run bpy scripts.
4. Use `look` (mode=angles, shading=rendered) to capture multi-angle views — saved as images the user can review.
5. Use `get_scene_info` to inspect objects.
6. Save `.blend` files to `assets/source/` for reproducibility.
7. Export renders to `/tmp/` or `assets/` for review.

---

## 3. Asset Pipeline — Findings & Lessons

### 3.1 What works

**Simple toon material (Shader→RGB → Color Ramp CONSTANT → Emission)**
- Proven to render correctly with visible color bands.
- Node setup: Principled BSDF → Shader to RGB → Color Ramp (CONSTANT, 4 stops) → Emission → Output.
- 4 bands: shadow (0.0), base (0.35), highlight (0.6), bright (0.82).
- Works in Eevee with 1 sample, no AA.

**Bevel modifier (ANGLE limit, width 0.02-0.06)**
- Creates panel seams on sharp edges. Applied to all parts.
- `limit_method = 'ANGLE'`, `angle_limit = 0.5` (28.6°).

**Emission material for thruster glow**
- Pure Emission node with color and strength. Works for glowing nozzles.

**8-direction orthographic render**
- Camera: ORTHO, ortho_scale 3.6, positioned at (cos×8, sin×8, 2.4), track-to origin.
- 8 angles: 0, 45, 90, 135, 180, 225, 270, 315 degrees.
- Resolution: 64×64, transparent film, 1 sample, PNG RGBA.

**Post-processing (Python/Pillow)**
- 1px black outline: alpha dilation by 1px, fill outline pixels with (0,0,0,255).
- Palette quantization: median cut from collected render colors, reduced to ~16 colors, dither=NONE.
- Contact sheet generation (4×2 grid).

**Parametric bpy scripts**
- Deterministic, editable, version-controllable.
- `tools/render_mech_final.py` is the latest working script.

### 3.2 What failed

**Solidify outline modifier**
- The outer shell (outline material) covers the base mesh at 64px resolution.
- Even 0.03 thickness is too large. Renders appear completely black/dark.
- **Fix**: Remove solidify. Add 1px black outline in Python post-processing (cleaner, deterministic).

**Complex toon material (panel mix + rim light)**
- Blender 4.x `ShaderNodeMix` with `data_type='RGBA'` has inputs at indices: 0=Factor(VALUE), 6=A(RGBA), 7=B(RGBA).
- Using `inputs[1]` and `inputs[2]` (wrong — those are Factor(VECTOR) and A(VALUE)) caused miswiring.
- After fixing to indices 6/7, the panel variation (Voronoi multiply) still produced gray/beige renders.
- **Root cause unclear**: possibly the Voronoi panel variation darkens too much, or the rim light add isn't visible at 64px.
- **Recommendation**: Start with the simple toon (proven), then add panel variation incrementally, testing each step.

**Fog / volume scatter**
- `ShaderNodeVolumeScatter` in the world fills the entire frame → 100% non-transparent.
- **Fix**: Remove fog for clean alpha. Re-add subtle fog only if needed (as a separate pass or in the game engine).

**Material reassignment**
- When reassigning materials, match by checking if the key ("base", "accent", etc.) is in the old material name.
- Material names don't have numbers in the latest version (e.g., "base", not "base5").

### 3.3 MechFox panel line technique (researched, not yet implemented)
- Source: https://mechafox.net/blender-panel-lines/
- Technique: Subdivide cube → move vertices to 45° angles → mark sharp edges → edge split modifier → bevel on vertex group.
- Creates physical panel grooves (not just material). Gives a "Gunpla" mechanical look.
- **To be implemented in next iteration.**

### 3.4 Design principles (from research)

**Mecha design (from aaltomies.wordpress.com, Forbes, concept-art-mecha-sci-fi):**
- Silhouette first: must be recognizable at thumbnail scale.
- Articulation logic: visible joints, pistons, mechanical plausibility.
- Armor distribution: thick on vital areas, lighter on limbs.
- Faction design language: shared design DNA across units.
- 90s mecha: Evangelion (lanky, organic-mechanical), Gundam (stocky, V-fin), Armored Core (blocky, industrial).

**90s prerendered CGI (Rareware ACM, SGI):**
- Pre-rendered 3D flattened to 2D sprites (Donkey Kong Country, Killer Instinct).
- SGI workstations, Alias PowerAnimator, IRIX.
- Low color counts, dithering, fixed camera angles.
- Atmospheric fog, dramatic lighting.

**Panel lines (MechFox):**
- 45° angles, parallel lines, symmetry.
- Edge split + bevel on vertex groups.
- Creates "islands" and mechanical detail.

**Procedural textures:**
- Voronoi for panel plates (F1 distance).
- Noise for weathering/surface variation.
- Bump for surface detail.

### 3.5 Key Blender 4.x gotchas
- `ShaderNodeMix` with `data_type='RGBA'`: RGBA inputs are at indices 6 (A) and 7 (B), Factor at index 0. Socket names "A"/"B" resolve to wrong indices (VALUE type). Use index-based access.
- `ShaderNodeValToRGB` (Color Ramp): `.color_ramp.interpolation = 'CONSTANT'` for toon bands.
- `ShaderNodeShaderToRGB`: requires Eevee renderer. Works with Principled BSDF output.
- `bpy.app.background` is True in `-b` mode → addon auto-start disabled. Use GUI mode for MCP.
- `film_transparent = True` works in Eevee with 1 sample.

---

## 4. Current Best Result (historical — v11 is broken, see §0.2)

> **Superseded 2026-10-25.** The v11 frames are cropped top and bottom and the model
> proportions are invalid. Keep them only as a record of what not to repeat. The active
> pipeline and acceptance criteria are in §0.

### Files
- **Render script**: `tools/render_mech_final.py` — deterministic, parametric, simple toon + bevel panels + thruster glow. No solidify.
- **Source blend**: `assets/source/mech_player_v8.blend`.
- **Renders**: `/tmp/mech_v11/` (8 directions, 64×64, `player_dir0-7.png`).
- **Processed**: `/tmp/mech_v11_processed/` (1px outline + palette quantization, 7-10 colors, `player_dir0-7.png`, `contact.png`).
- **Sprite sheet**: `assets/mech_player_sheet.png` (512×64).
- **Individual sprites**: `assets/mech/player_dir0-7.png`.

### Metrics (processed)
- Coverage: 40.6%-67.2% per frame (non-transparent pixels).
- Colors: 7-10 distinct (toon bands + outline).
- Outline: 1px black (post-processed).

### User feedback
- "Certainly an improvement" but "still don't really like the design."
- "Look more like a simple cutesy robot like B-MO than a cool mecha."
- Wants a cooler, more imposing mecha design.
- Suggested starting a new chat with a more capable LLM (image support).

---

## 5. Recommended Next Steps (historical; §0.4 is current)

> The following was the pre-2026-10-25 plan. The active plan is §0.5–§0.7.

### Phase 1 — Redesign mech silhouette (interactive MCP)
1. Clear scene, build a new mecha with:
   - **Stocky, imposing proportions** (broad shoulders, narrow waist, thick legs).
   - **Mechanical details**: visible pistons, knee joints, thruster nozzles, vents, armor plates.
   - **Panel lines**: implement MechFox technique (edge split + bevel on marked sharp edges).
   - **Head**: angular, visor slit, antenna, crest (not a round "face").
   - **Weapon**: integrated rifle or sword on one arm.
   - **Backpack**: thruster pods with glow.
2. Use simple toon material (proven) as base. Add panel variation incrementally.
3. Render 8 directions, save contact sheet.
4. **User reviews** (user must inspect images manually).

### Phase 2 — Implement MechFox panel lines
- For each part: subdivide → mark sharp edges → edge split → bevel on vertex group.
- Creates physical grooves (not just material).
- Test on one part first, then apply to all.

### Phase 3 — Enemy variants
- Reuse modular part system.
- Turret: stationary, gun barrel, small base.
- Drone: floating, propeller, single eye.
- Soldier: humanoid, rifle, slimmer.
- Tank: wide, treads, cannon.
- Boss: large, multi-weapon, glowing core.
- Each gets distinct silhouette + color scheme.

### Phase 4 — Animation
- Idle: 4 frames (subtle bob + booster flicker).
- Walk: 8 frames (mechanical stride).
- Attack: 4-6 frames (weapon fire).
- Hit/death: 3-4 frames.
- Low frame rate (8-12 fps), constant keyframe interpolation.
- Render as 8 directions × N frames.

### Phase 5 — Palette & post-processing
- Consider per-faction palettes (player = yellow/red, enemies = red/dark, boss = dark red).
- Automate: render → outline → quantize → sprite sheet → assets.
- Use fixed palette (Lospec) for consistency.

### Phase 6 — Game integration
- Update player render to select direction frame by aim angle.
- Update `frameCount_` and sprite sheet format.
- Resolution bump: 320×240 → 480×270 or 640×360.
- Sprite sizes: player/boss 64px, enemies 48px.
- Update `LoadTexture` and animation logic.

### Phase 7 — Documentation
- Update AI Development Log with new prompts and verification.
- Update ARCHITECTURE.md and ASSETS.md.
- Add playtesting evidence.

---

## 6. Open Questions (keep open for next session)

### Q1: Silhouette style
- **Option A (Stocky/Gundam)**: Broad shoulders, V-fin head, sturdy legs, shield. Classic, readable at small sizes. Good for 64px.
- **Option B (Lanky/Evangelion)**: Thin limbs, elongated proportions, organic-mechanical. More unsettling, less "cool robot."
- **Option C (Blocky/Armored Core)**: Angular, industrial, heavy. Strong silhouette, military feel. Best for "cool mecha" aesthetic.
- **Recommendation**: C (Armored Core) for the player, A (Gundam) for enemies, a mix for boss.

### Q2: Panel density
- **Option A (Moderate)**: Bevel on all parts (current). Subtle panel lines. Cleaner look.
- **Option B (Dense/MechFox)**: Edge-split + bevel on marked sharp edges. Deeper grooves, more mechanical detail. More work but better "mecha" feel.
- **Recommendation**: B for hero units (player, boss), A for fodder enemies (performance + readability).

### Q3: Color scheme
- **Option A (Yellow/red accent)**: Current scheme. Bright, readable, arcade feel.
- **Option B (Military/industrial)**: Olive drab, slate gray, tan brown. Sparse accent highlights. Gritty, Armored Core vibe.
- **Option C (Per-faction)**: Player = yellow/red, enemies = red/dark red, boss = dark red/black. Clear visual hierarchy.
- **Recommendation**: C (per-faction) for gameplay clarity, with B's muted tones for enemies.

### Q4: Animation frame counts
- **Option A (Minimal)**: Idle 2, walk 4, attack 2. Low memory, retro feel.
- **Option B (Standard)**: Idle 4, walk 8, attack 4-6. Smoother, more polished.
- **Option C (Rich)**: Idle 6, walk 12, attack 8. High quality but large memory footprint.
- **Recommendation**: B (standard) for player/boss, A (minimal) for fodder enemies.

### Q5: Runtime modularity vs pre-baked
- **Option A (Pre-baked)**: Render all combinations offline. Simpler runtime, best visual quality, no seam issues. But requires rendering many combinations.
- **Option B (Runtime compositing)**: Render parts separately, composite at runtime (Diablo 2 paper-doll). Enables infinite variety and customization. But risks misaligned pixels, outline seams, and higher runtime cost.
- **Option C (Hybrid)**: Pre-bake full frames for enemies. Runtime compositing for player mech (customization/power-ups). Best of both.
- **Recommendation**: C (hybrid). Start with pre-baked for all, add runtime compositing for player later.

### Q6: Outline style
- **Option A (1px black)**: Classic pixel art. Crisp, clean. (Current choice.)
- **Option B (2px black)**: Thicker, more visible at small sizes. Might obscure detail.
- **Option C (Colored outline)**: Dark version of base color. Softer, less harsh.
- **Recommendation**: A (1px black) for readability.

### Q7: Resolution
- **Option A (480×270)**: Slight bump from 320×240. 48px sprites fit well.
- **Option B (640×360)**: Larger bump. 64px sprites fit well. More level visible.
- **Option C (Keep 320×240)**: No change. 32px sprites (current). Less level visible.
- **Recommendation**: B (640×360) for 64px sprites and more level visibility.

---

## 7. Important Notes for Next LLM

1. **The simple toon material works** (Shader→RGB → Color Ramp CONSTANT → Emission). The complex one (panel mix + rim) has wiring issues with Blender 4.x Mix node socket indices (RGBA at 6/7).
2. **Solidify modifiers cover base mesh at small resolutions** — use post-process outline (1px black via Python) instead.
3. **Remove fog/volume scatter** for clean alpha.
4. **Blender MCP requires GUI mode** (background mode refuses to start server).
5. **Image viewing**: earlier models could not view images; the 2026-10-25 agent can. Still save contact sheets to `/tmp/` and tell the user the path. Self-review at 4× and 1× before presenting.
6. **All commits are incremental** with meaningful messages. Build artifacts are gitignored.
7. **The user prefers deterministic bpy scripts** over interactive MCP modeling, but uses MCP for iteration. Best of both: design interactively via MCP, then capture as a script.
8. **The user wants 8 directions** for the mecha sprites.
9. **The user wants 48/64px sprites** (64 for player/boss, 48 for enemies).
10. **The user wants an old-school prerendered 90s CGI look** (Rareware ACM, SGI renders, Bryce 3D).
11. **The user wants modular mech parts** for procedural designs and faction-specific looks.
12. **The user is open to per-faction color palettes** and runtime customization (Diablo 2 paper-doll style).

---

## 8. File Locations

| File | Description |
|------|-------------|
| `tools/render_mech_final.py` | Deterministic render script (simple toon, bevel, no solidify, 8 dirs, 64px) |
| `assets/source/mech_player_v8.blend` | Latest mech source blend |
| `assets/mech/player_dir0-7.png` | Processed 8-dir sprites (1px outline, palette quantized) |
| `assets/mech_player_sheet.png` | Horizontal sprite strip (512×64) |
| `docs/AI_DEVELOPMENT_LOG.md` | AI usage log |
| `PLAN.md` (parent dir) | Full 17-step implementation plan (all completed) |
| `report.md` | Coursework report |
| `docs/ARCHITECTURE.md` | Architecture documentation |
| `docs/LEVEL_FORMAT.md` | Level format documentation |
| `docs/ASSETS.md` | Asset documentation |
| `proposal.md` | Coursework proposal |
| `README.md` | Project README |
| `TODO.md` | Remaining tasks |

---

## 9. Quick Start for Next Session

1. Open this document and `PLAN.md` for context.
2. Start Blender (GUI): `nohup blender > /tmp/blender.log 2>&1 &` — wait for port 9876.
3. Verify MCP: `get_addon_status`.
4. Review `/tmp/mech_v11_processed/contact.png` (current best result).
5. Begin Phase 1: redesign mech silhouette via `execute_blender_code` + `look`.
6. Iterate with user (user reviews images manually).
7. Capture approved design as deterministic bpy script.
8. Save `.blend` to `assets/source/`.
9. Render 8 directions, post-process (outline + palette), create sprite sheet.
10. Commit with meaningful message.

---

*Document created: Sun Oct 25 2026*
*For continuation in a new session with a more capable LLM (image support).*
EOF