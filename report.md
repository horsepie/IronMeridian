# Iron Meridian - Coursework Report

## Repository and Video
- Public GitHub repo: https://github.com/horsepie/IronMeridian
- Demo video (max 10 min, 1080p, unlisted YouTube): **[ADD YOUTUBE LINK HERE]**
  - It's me talking through this report plus a full playthrough, face on camera for the whole thing.

## Week 2 Proposal and Deviations
My Week 2 proposal is in `proposal.md`. The game still does the core stuff I promised
(momentum movement, twin-stick shooting, destructible terrain, multiple levels, the Nystrom
patterns) and then I went a bit overboard on top. Here's what changed and why:

- **Architecture (ECS to OOP):** I originally sketched an ECS, but the coursework wants OOP,
  so it's an `Entity` base class with `Player`, `Enemy`, `Projectile` and `Pickup`
  subclasses. I kept the ECS flavour as components (Weapon, Health, PhysicsBody) and
  systems (Input, Physics, Combat, Destruction, Rendering) in the notes. Basically I just didn't feel like fighting the mark scheme.
- **External libraries:** I did **not** add Flecs, pocketmod or QOI. It's SDL3 (plus SDL3_image
  for sprites) and libxmp for the tracker music, just to keep the dependency pile small and
  not fight VS2022.
- **Scope creep (blame playtesting and free time):** the single handcrafted level turned into
  a **five-stage procedural run** with per-stage colour themes, a title screen, dynamic 2D
  lighting, destructible solid props, a multi-phase final boss with a death animation, and a
  saved high score.
- **Added after playtesting:** The increased level variety. Testers kept moaning that the levels were the same (see Playtesting below).

## Gameplay Description
Iron Meridian is a 2D side-scrolling twin-stick mecha shooter. You pilot a prototype assault
suit through a **procedurally generated, branching industrial fortress** (new layout every
run, or pin it with `seed=` in `assets/config.txt`) across **five stages**, each with its own
colour theme and parallax backdrop.

- **Movement:** momentum-based acceleration and friction, jump, a stamina-gated **dash**
  (blows up on impact and leaves afterimages), a fuel-limited **hover or jetpack**, and a
  **shield**.
- **Combat:** twin-stick aiming (mouse or controller) with swappable weapons (Vulcan, Laser
  and a sketchy Punch melee) plus **missiles**, all with power-up tiers.
- **Destruction:** pixel-based destructible terrain. Explosions carve routes, reveal pickups
  and can drop destructible **solid props** (crates, barrels, crystals) that cough up pickups.
  Unsupported terrain collapses into debris that piles up and can be vacuumed.
- **Enemies:** soldiers, turrets, drones, tanks, a miniboss and a multi-phase **final boss**
  (33-frame animation plus its own death animation and an explosion burst).
- **Progression:** clear each stage, kill the boss, reach extraction. Your score and a
  persistent high score (`assets/highscore.txt`) keep track.

## Dependencies
- **SDL3**, bundled under `SDL3/`.
- **libxmp** (module music, vendored under `third_party/libxmp/` LGPL-2.1). It plays `assets/music/ambient_starfield.xm` and the boss track `assets/music/terrorist.mod`.

## Use of AI
I used open-weight models (DeepSeek, through OpenCode) for code generation, refactoring,
testing, planning and debugging, plus a bit of asset-pipeline scripting. The characters and
most art are human-made. I only leaned on AI for stuff like the terrain. Everything is
declared in `docs/AI_DEVELOPMENT_LOG.md` and mapped to the acceptable categories (code
assistant, programming testing, readme and report crafting, and some asset and terrain
support). I reviewed, compiled, tested and integrated all of it by hand, and the Git history
shows me refining well past the first generated version.

## Game Programming Patterns (following Robert Nystrom)
- **State:** `Player` state machine (Idle, Run, Jump, Fall, Hover, Dash, Shield, Melee,
  Dead) and `Game::State` (Title, Playing, Paused, GameOver, Victory, LevelCleared,
  Editing).
- **Object Pool:** `ProjectilePool` (512 pre-allocated projectiles) and pooled
  `ParticleSystem`.
- **Event Queue:** `Game::eventQueue_` carries destruction, explosion, camera-shake and spawn
  events, flushed every frame.
- **Component-style hierarchy:** `Entity` base with `Player`, `Enemy`, `Projectile` and
  `Pickup` subclasses, plus Weapon, Health and PhysicsBody components.
- **Factory:** `LevelGenerator` (seeded procedural layouts) and the spawner that
  materialises entities from the tile map.

## Mechanics and Coding Approach
- **Movement:** acceleration and friction, jump, dash, hover (fuel-limited jetpack), shield.
- **Combat:** twin-stick aiming, Vulcan/Laser/Punch with power-up tiers, missiles.
- **Destruction:** pixel terrain carving on impact or explosion. Unsupported terrain collapses
  into debris. Debris re-deposits and can be vacuumed.
- **Collision:** per-axis AABB resolution against `PixelTerrain`.
- **Procedural level:** `LevelGenerator` builds a branching room and corridor layout from a
  seeded xorshift32 PRNG (fresh seed each run, or pinned via `seed=`), with destructible
  barriers, enemy and pickup population, per-stage themes and a boss room.
- **File loading:** `assets/config.txt` is parsed at runtime by `FileManager`. The old text
  level loader is only kept as a debug fallback.
- **Audio:** libxmp module music plus procedural square-wave SFX with pitch variation,
  distance attenuation and overlapping playback via `AudioManager`.
- **Input:** normalised `PlayerInput` for keyboard and mouse plus optional SDL3 gamepad
  twin-stick.
- **Presentation:** 640x360 logical resolution, integer scaling, nearest-neighbour, chunky
  2px texels, trauma-based camera shake, additive screen flash, dithered fades and a
  bitmap-font HUD.

## UML Design Diagram
![Iron Meridian class architecture](diagrams/IronMeridian_Architecture.png)

Generated from `diagrams/iron_meridian_class.puml` with PlantUML
(`plantuml -tpng iron_meridian_class.puml`). The short version:

```
Game
- LevelGenerator, TileMap, PixelTerrain, BackgroundTerrain
- ProjectilePool, ParticleSystem, AudioManager, Editor
- std::unique_ptr<Player>, std::vector<std::unique_ptr<Enemy>>
- std::vector<GameEvent> eventQueue_

Entity (abstract)
- Player, Enemy, Projectile (pooled), Pickup

Components: Weapon, Health, PhysicsBody
Patterns (Nystrom): State, Object Pool, Event Queue, Component, Factory
```

## Sample Screens
Title screen:
![title](static/title.png)

Here's the game in action:
![screenshot](static/screenshot.png)

Boss fight!
![boss](static/boss.png)

And the level editor, which is a bit rough around the edges but gets the job done:
![editor](static/editor.png)

## Exception Handling and Test Cases
- `make test` runs the unit tests (TileMap, Editor, and procedural generation, covering
  determinism, connectivity and boss reachability). That's **22 tests, all passing** right
  now.
- `make smoke` runs the real game headless for 120 frames (`--validate`) and fails on an
  empty or disconnected level, a missing player or boss, or a blank rendered frame (it reads
  back the framebuffer and checks the non-background pixel ratio).
- `Game::LoadLevel` and `TileMap::LoadFromFile` return `bool` and log failures. Missing or
  invalid level files don't crash the game.
- `TileMap::LoadFromFile` sanity-checks the grid dimensions and row counts before using them.
- Missing audio files aren't fatal. `AudioManager` just carries on without sound.
- Out-of-bounds entity spawns are skipped with a log line.
- SDL init errors get reported and `Initialize` returns `false` so `main` exits cleanly
  (return code 1).
- Everything that owns heap memory uses `std::unique_ptr` or `std::vector` (RAII). No raw
  `new` or `delete`.
- It also runs under Wine (the Windows build) and in the SDL dummy-driver headless mode used
  by the smoke test.

## Playtesting Evidence and Reflection
**Who played:** me, plus informal external testers (friends and peers), on keyboard and mouse
and on gamepad.

**What got tested:**
- The full five-stage run and stage-to-stage progression.
- All weapons (Vulcan, Laser, Punch) and missiles.
- Movement, meaning dash, hover, shield and jump.
- Terrain destruction, debris physics and the hoover cleanup.
- Enemy types, meaning soldier, turret, drone, tank, miniboss and final boss.
- Audio, covering distance attenuation, pitch variation, overlapping playback and boss music.
- Controller, covering gamepad twin-stick aim and buttons.

**Feedback I got:** people liked the momentum and the destructible terrain, but everyone said
the levels needed more variety.

**What I changed:** I added unique level colour themes, backgrounds, and made the enemies harder each level. That came straight out of the
feedback and made the game harder, which I'm quite happy with. Along the
way I also replaced the buggy pixel gravity with debris-based destruction,
added knockback for extra feedback to the player, and made falling rubble deal damage.

My game tested on a Windows Thinkpad:
![tester](static/tester.png)

**Bug log:**

| # | Severity | Description | Reproduction | Status |
|----|----------|-------------|--------------|--------|
| 001 | Low | Falling rubble used to turn into terrain on wall or ceiling contact, leaving floating terrain stuck to surfaces. | Shoot near a ceiling or wall and watch debris lodge and turn solid. | Fixed |
| 002 | Medium | Terrain chunks shifted down one tile after destruction, leaving glitchy floating fragments. | Destroy terrain and watch unsupported fragments drop. | Fixed |
| 003 | Medium | Platforms that were already in the level files floated forever, because support checks only ran on dirty regions. | Load any level and see platforms that were never carved just hanging there. | Fixed |
| 004 | Low | Rapid fire cut off the previous shoot sound, because `SDL_ClearAudioStream` was called before each play. | Hold fire and the sounds cut out mid-playback. | Fixed |
| 005 | Low | Every sound played at full volume no matter how far away it was. | Fire off-screen and it's just as loud as on-screen. | Fixed |

**Feedback form fields I used:** tester number and date, device and input method, task completion
time, difficulty rating, control clarity rating, bugs hit, suggestions and overall enjoyment.

**What's still rough:** the enemy AI is basic (patrol and aggro only), there's no save system
beyond the high score, and the playtesting so far has been pretty informal. Proper structured
sessions with forms are the main next step for a higher mark.

## Further Details
- Fixed 640x360 logical resolution with integer scaling.
- Trauma-based camera shake and an additive screen flash on big explosions.
- Dithered fade transitions between stages and on start-up.
- Dynamic 2D lighting (ambient plus additive radial lights, multiply composite) with
  destructible lamps.
- Per-stage colour themes and a Wang-tile parallax background.
- Hoover or vacuum mode refuels you from debris.
- Optional SDL3 gamepad twin-stick support.
- Persistent high score written to `assets/highscore.txt`.
- In-game level editor (F2) and pause and restart.
- Post-build (VS2022), the SDL DLLs and `assets/` get copied next to the exe so it runs
  standalone. There's also a prebuilt Windows bundle via `PACKAGING.md`.

## Brief Evaluation
The prototype does the core stuff I proposed, meaning momentum movement, twin-stick combat,
destructible terrain and multi-level progression, and it hits the requested patterns (State,
Object Pool, Event Queue, Component, Factory). Then I went past the proposal with the
five-stage procedural run, dynamic lighting, destructible props, a multi-phase boss and a
saved high score. Playtesting feedback directly shaped the final feature set (the
hoover and debris cleanup), so there's a real refinement loop there. It compiles warning-free
in VS2022 and runs on the lab machine with the bundled deps. If I did it again I'd do proper
structured playtesting with forms, add more enemy variety, add a save system and go deeper on
optimisation.
