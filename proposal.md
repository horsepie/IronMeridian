# Game Proposal: Iron Meridian (Working Title)

## 1. Game Title
Iron Meridian

## 2. Genre
Side-scrolling twin-stick mecha shooter with momentum-based platforming.

## 3. Synopsis
In a future war over dwindling energy, the player pilots a prototype assault suit through a collapsing industrial fortress to destroy a reactor and extract before the facility falls. The game combines fast, destructive mecha combat with heavy, momentum-driven movement. Aesthetics draw on Evangelion, Gundam and Armored Core; closest gameplay parallels are Cybernator (Assault Suits Valken) and Front Mission: Gun Hazard.

## 4. Core Gameplay Loop
1. Enter a handcrafted level with a mission objective.
2. Traverse using momentum, dash, hover and shield.
3. Fight enemies and bosses with twin-stick aiming and swappable weapons.
4. Destroy terrain to open routes, find secrets and power-ups.
5. Reach checkpoints and the extraction point.
Scope is limited to a single level with destructible environments.

## 5. Intended Mechanics
- Movement: acceleration/deceleration, slopes, jump, dash, hover (jetpack), shield, heavy inertia.
- Combat: twin-stick aiming (mouse or controller), Vulcan with power-up tiers, missiles, laser, melee punch with spacing risk.
- Destruction: tiles with health; explosions reveal paths and items; burn marks.
- Enemies: turrets, soldiers, tanks, drones, miniboss, boss.
- Pickups: health, power chips, weapons.
- Checkpoints and game-over/continue handling.

## 6. Intended Technical Features
- SDL3 renderer at a fixed ~60 FPS timestep.
- Modern C++ (C++17) with OOP entity hierarchy.
- State machine for player states (idle, run, jump, hover, dash, shield, melee).
- Object pooling for projectiles and particles.
- Event queue for destruction and explosions.
- File-loaded level and configuration data.
- AABB collision and camera follow.
- Optional SDL3_ttf (text) and SDL3_image (sprites); core builds with SDL3 only.

## 7. Architecture Overview
- Game: window, renderer, main loop, scene management.
- Level: tilemap, entity list, camera, spawners.
- Entity base class with Player, Enemy, Projectile, Pickup, DestructibleTile subclasses.
- Components: Weapon, Health, PhysicsBody.
- Systems: Input, Physics, Combat, Destruction, Rendering.
- Patterns (Nystrom): State, Command, Factory, Object Pool, Event Queue, Component.

## 8. External Libraries
- SDL3 (required).
- SDL3_ttf and SDL3_image (optional, auto-detected).

## 9. Intended Use of AI
AI may be used for sprite generation, UI assets, code assistance, refactoring and optimisation suggestions. All output is reviewed, tested and integrated manually. Usage is recorded in the AI Development Log.

## 10. Development Roadmap
- Week 2: Proposal submission.
- Week 3-4: Movement, collision and camera.
- Week 5-6: Combat and weapons.
- Week 7-8: Destructible environments and enemies.
- Week 9-10: Level layout, UI and HUD.
- Week 11: Playtesting and balancing.
- Week 12: Polish, documentation and submission.

## 11. UML Sketch (Textual)
Game
- Level
  - std::vector<std::unique_ptr<Entity>>
Entity (abstract)
- Player
- Enemy
- Projectile
- Pickup
- DestructibleTile
Components: Weapon, Health, PhysicsBody
Systems: Input, Physics, Combat, Destruction, Render

## Deviations from Proposal
- The proposal sketched an ECS architecture; the implemented codebase uses an OOP `Entity` hierarchy instead, retaining ECS ideas as components/systems within the design notes.
- External libraries Flecs, pocketmod and QOI were not added; only SDL3 (plus optional SDL3_ttf/SDL3_image) to keep dependencies minimal for VS2022.
- A second level (level2.txt) was added beyond the single-level scope to validate multi-level loading support.
