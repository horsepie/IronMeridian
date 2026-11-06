# Game Proposal: Iron Meridian (Working Title)

## 1. Game Title
Iron Meridian

## 2. Genre
Side-scrolling twin-stick mecha shooter with momentum-based platforming.

## 3. Synopsis
In a future war over dwindling energy, you pilot a prototype assault suit through a
collapsing industrial fortress to blow up a reactor and get out before the place comes down.
It's fast, destructive mecha combat with heavy, momentum-driven movement. The look pulls from
Evangelion, Gundam and Armored Core. The closest gameplay comparisons are Cybernator (Assault
Suits Valken) and Front Mission: Gun Hazard.

## 4. Core Gameplay Loop
1. Drop into a level with a mission objective.
2. Get around using momentum, dash, hover and shield.
3. Fight enemies and bosses with twin-stick aiming and swappable weapons.
4. Blow up terrain to open routes and find secrets and power-ups.
5. Reach checkpoints and the extraction point.

Scope is one level with destructible environments.

## 5. Intended Mechanics
- Movement: acceleration/deceleration, slopes, jump, dash, hover (jetpack), shield, heavy
  inertia.
- Combat: twin-stick aiming (mouse or controller), Vulcan with power-up tiers, missiles,
  laser, and a melee punch with spacing risk.
- Destruction: tiles with health. Explosions reveal paths and items. Burn marks.
- Enemies: turrets, soldiers, tanks, drones, a miniboss and a boss.
- Pickups: health, power chips, weapons.
- Checkpoints and game-over/continue handling.

## 6. Intended Technical Features
- SDL3 renderer at a fixed ~60 FPS timestep.
- Modern C++ (C++17) with an OOP entity hierarchy.
- A state machine for player states (idle, run, jump, hover, dash, shield, melee).
- Object pooling for projectiles and particles.
- An event queue for destruction and explosions.
- File-loaded level and config data.
- AABB collision and camera follow.
- Optional SDL3_ttf (text) and SDL3_image (sprites). The core builds with SDL3 only.

## 7. Architecture Overview
- Game: window, renderer, main loop, scene management.
- Level: tilemap, entity list, camera, spawners.
- `Entity` base class with Player, Enemy, Projectile, Pickup, DestructibleTile subclasses.
- Components: Weapon, Health, PhysicsBody.
- Systems: Input, Physics, Combat, Destruction, Rendering.
- Patterns (Nystrom): State, Command, Factory, Object Pool, Event Queue, Component.

## 8. External Libraries
- SDL3 (required).
- SDL3_ttf and SDL3_image (optional, auto-detected).

## 9. Intended Use of AI
I might use AI for sprite generation, UI assets, code help, refactoring and optimisation
suggestions. Anything it produces gets reviewed, tested and integrated by hand, and it's all
recorded in the AI Development Log.

## 10. Development Roadmap
- Week 2: Proposal submission.
- Weeks 3-4: Movement, collision and camera.
- Weeks 5-6: Combat and weapons.
- Weeks 7-8: Destructible environments and enemies.
- Weeks 9-10: Level layout, UI and HUD.
- Week 11: Playtesting and balancing.
- Week 12: Polish, documentation and submission.

## 11. UML Sketch (Textual)
```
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
```
