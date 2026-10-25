# Iron Meridian - Coursework Report

## Repository and Video
- Public GitHub repository: (add link)
- Demonstration video (max 10 minutes, 1080p, unlisted YouTube): (add link)

## Week 2 Proposal and Deviations
See `proposal.md`. Deviations:
- The proposal sketched an ECS architecture; the coursework requires OOP, so an `Entity` hierarchy is used instead. ECS ideas are retained as components/systems in the design notes.
- External libraries (Flecs, pocketmod, QOI) were not added; only SDL3 (plus optional SDL3_ttf/SDL3_image) to keep dependencies minimal.
- Second level added beyond the single-level scope to validate multi-level support.

## Gameplay Description
Twin-stick side-scrolling mecha shooter. The player traverses destructible industrial levels, fights turrets, drones, soldiers, tanks, and a boss, collects pickups, and progresses through two levels.

## Dependencies
- SDL3 (required)
- SDL3_ttf (optional text)
- SDL3_image (optional sprites)

## Use of AI
AI (opencode) was used for code generation, refactoring, documentation, and planning. See `docs/AI_DEVELOPMENT_LOG.md`.

## Game Programming Patterns
- State (player state machine)
- Object Pool (projectiles, particles)
- Event Queue (destruction/explosions)
- Component-style entity hierarchy

## Mechanics and Coding Approach
- Movement: acceleration, friction, jump, dash, hover, shield.
- Combat: twin-stick aiming, Vulcan/Laser/Punch, missiles.
- Destruction: pixel terrain carving on impact.
- Collision: per-axis resolution against `PixelTerrain`.
- File loading: config and levels parsed at runtime.

## UML Design Diagram (Textual)
```
Game
- Player (Entity)
- Enemy (Entity)
- Projectile (Entity, pooled)
- Pickup (Entity)
- ParticleSystem (pooled)
- PixelTerrain
- TileMap
- AudioManager
```

## Sample Screens
(Add screenshots)

## Exception Handling and Test Cases
- `LoadLevel` returns bool and logs failures.
- `TileMap::LoadFromFile` validates dimensions and row counts.
- Missing audio is non-fatal.
- Out-of-bounds spawns are skipped with a log.

## Playtesting Evidence and Reflection
(Add tester feedback, bug log, changes)

## Further Details
- Fixed 320x240 logical resolution with integer scaling.
- Optional controller support via SDL3 gamepad API.

## Brief Evaluation
The prototype delivers the core proposed mechanics and demonstrates the requested patterns. Future work: more levels, refined assets, save system, and deeper playtesting.