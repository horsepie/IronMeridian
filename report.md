# Iron Meridian - Coursework Report

## Repository and Video
- Public GitHub repository: https://github.com/horsepie/IronMeridian
- Demonstration video (max 10 minutes, 1080p, unlisted YouTube): [ADD YOUTUBE LINK HERE]

## Week 2 Proposal and Deviations
See `proposal.md`. Deviations from the Week 2 proposal:
- **Architecture:** The proposal sketched an ECS architecture; the coursework requires OOP, so an `Entity` hierarchy is used instead. ECS ideas are retained as components/systems within the design notes (Weapon, Health, PhysicsBody components; Input, Physics, Combat, Destruction, Rendering systems).
- **External libraries:** Flecs, pocketmod and QOI were not added; only SDL3 (plus optional SDL3_ttf/SDL3_image) to keep dependencies minimal for VS2022.
- **Scope:** A second level (`assets/level2.txt`) was added beyond the proposed single level to validate multi-level loading support.
- **Feature added post-playtesting:** A debris-cleanup/hoover ability was added after friends reported that leftover rubble cluttered levels and made traversal frustrating (see Playtesting Evidence and Reflection).

## Gameplay Description
Iron Meridian is a 2D side-scrolling twin-stick mecha shooter. The player pilots a prototype assault suit through a procedurally generated branching industrial level (a new layout each run), fighting turrets, soldiers, tanks, drones, a miniboss and a final boss. Movement uses momentum, dash, hover (jetpack) and shield. Combat uses twin-stick aiming (mouse or controller) with swappable weapons (Vulcan, Laser, Punch) and missiles. Terrain is pixel-based and destructible: explosions carve routes, reveal secrets and power-ups, and collapsing rubble can damage entities. The player collects health and weapon pickups, smashes destructible barriers, and extracts at the end of the level.

## Dependencies
- **SDL3** (required) — bundled under `SDL3/`
- **SDL3_image** (optional sprites) — bundled under `SDL3/`
- **SDL3_ttf** (optional text) — bundled under `SDL3/`
- **libxmp** (module music: XM/MOD/IT/S3M, vendored source under `third_party/libxmp/`, LGPL-2.1) — plays the background track `assets/music/ambient_starfield.xm`.
- irrKlang not used; all sound effects via SDL3.

## Use of AI
AI (opencode) was used for code generation, refactoring, documentation and planning. All use is declared in `docs/AI_DEVELOPMENT_LOG.md` and mapped to the acceptable categories (creating game assets, code assistant, programming testing, readme/report crafting).

## Game Programming Patterns (following Robert Nystrom)
- **State:** `Player` state machine (Idle, Run, Jump, Fall, Hover, Dash, Shield, Melee, Dead).
- **Object Pool:** `ProjectilePool` (512 projectiles) and pooled `ParticleSystem`.
- **Event Queue:** `Game::eventQueue_` for destruction/explosion/camera-shake events, processed each frame.
- **Component-style entity hierarchy:** `Entity` base with `Player`, `Enemy`, `Projectile`, `Pickup`, `DestructibleTile` subclasses; components for Weapon, Health, PhysicsBody.

## Mechanics and Coding Approach
- **Movement:** acceleration/friction, jump, dash, hover (fuel-limited jetpack), shield.
- **Combat:** twin-stick aiming, Vulcan/Laser/Punch weapons with power-up tiers, missiles.
- **Destruction:** pixel terrain carving on impact/explosion; unsupported terrain collapses into debris; debris piles up (redeposit) and can be vacuumed.
- **Collision:** per-axis AABB resolution against `PixelTerrain`.
- **Procedural level:** `LevelGenerator` builds a branching room/corridor layout from a seeded xorshift32 PRNG (fresh seed each run, or pinned via `seed=` in config), with destructible barriers, enemy/pickup population and a boss room.
- **File loading:** `assets/config.txt` parsed at runtime; the text level loader is retained only as a debug fallback.
- **Audio:** procedural square-wave SFX with pitch variation, distance attenuation and overlapping playback via `AudioManager`.
- **Input:** normalised `PlayerInput` for keyboard/mouse and optional SDL3 gamepad twin-stick.

## UML Design Diagram (Textual)
```
Game
- Level: TileMap, PixelTerrain, Camera, Spawners
- std::vector<std::unique_ptr<Entity>>
- ProjectilePool
- ParticleSystem
- AudioManager
- Editor (in-game level editor)

Entity (abstract)
- Player
- Enemy
- Projectile (pooled)
- Pickup
- DestructibleTile

Components: Weapon, Health, PhysicsBody
Systems: Input, Physics, Combat, Destruction, Rendering

Patterns (Nystrom): State, Object Pool, Event Queue, Component, Factory
```

## Sample Screens
Screenshots are captured during playtesting and stored under `docs/playtesting/screenshots/`. Add in-game captures here (title screen, level 1 vertical shaft, boss fight, terrain destruction in action).

## Exception Handling and Test Cases
- `make test` runs unit tests (TileMap, Editor, and procedural level generation: determinism, connectivity, boss reachable).
- `make smoke` runs the real game headless for 120 frames (`--validate`) and fails on an empty/disconnected level or a blank rendered frame (reads back the framebuffer).
- `Game::LoadLevel` / `TileMap::LoadFromFile` return `bool` and log failures; missing/invalid level files do not crash the game.
- `TileMap::LoadFromFile` validates grid dimensions and row counts before use.
- Missing audio files are non-fatal; `AudioManager` continues without sound.
- Out-of-bounds entity spawns are skipped with a log message.
- SDL init errors are reported and `Initialize` returns `false` so `main` exits cleanly (return code 1).
- All heap-owning members use `std::unique_ptr`/`std::vector` (RAII); no raw `new`/`delete`.

## Playtesting Evidence and Reflection

**Participants:** Friends and peers (informal external testers), plus developer self-testing.

**What was tested:**
- Level 1 completion (vertical facility infiltration).
- Level 2 completion (reactor core descent).
- All weapons (Vulcan, Laser, Punch) and missiles.
- Movement abilities: dash, hover, shield, jump.
- Terrain destruction and debris physics.
- Enemy types: soldier, turret, drone, tank, boss.
- Audio: distance attenuation, pitch variation, overlapping playback.
- Controller input: gamepad twin-stick aim and buttons.

**Feedback received:** Friends enjoyed the momentum movement and destructible terrain, but consistently reported that leftover rubble and debris cluttered the levels after explosions, making traversal frustrating and obscuring routes.

**Changes implemented:** Added a debris-cleanup ability ("hoover mode") — the player can vacuum nearby debris to refill fuel, disabling weapons while active. This was added directly in response to playtesting feedback and became a feature I really like; it gives debris a purpose (fuel refill) and keeps levels navigable. See `docs/playtesting/results_summary.md` and `docs/playtesting/bug_log.md` for details.

**Tester feedback form:** Blank template under `docs/playtesting/tester_feedback_form.md` for structured in-person sessions.

**Remaining limitations:** No automated smoke tests; enemy AI is basic (patrol/aggro); no save system or high scores; contact sheet not tracked in version control.

## Further Details
- Fixed 320x240 logical resolution with integer scaling to 640x360.
- Trauma-based camera shake (explosions/damage shake the screen).
- Hoover/vacuum mode: middle-click toggles; vacuums debris within radius to refuel fuel, disables weapons while active.
- Optional controller support via SDL3 gamepad API.
- Two handcrafted levels with reinforced (`R`) and indestructible (`X`) terrain tiers.
- Post-build: SDL DLLs and `assets/` copied to output directory so the game runs standalone.

## Brief Evaluation
The prototype delivers the core proposed mechanics — momentum movement, twin-stick combat, destructible terrain, multi-level progression — and demonstrates the requested game programming patterns (State, Object Pool, Event Queue, Component). Playtesting feedback directly shaped the final feature set (debris cleanup/hoover), demonstrating the iterative refinement cycle. The game compiles warning-free in VS2022 and runs on the lab machine with bundled dependencies. Future work: more levels, refined assets, save system, and deeper structured playtesting.
