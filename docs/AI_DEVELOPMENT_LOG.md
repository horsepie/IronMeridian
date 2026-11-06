# AI Development Log

## AI Tools Used
- Open-weight models (DeepSeek) through OpenCode, for code generation, refactoring, testing,
  planning and debugging.
- A bit of Blender/Python scripting help for the asset pipeline (mostly the terrain).

## Categories of Use
- **Code assistant:** generating and refactoring the player state machine, object pools,
  event queue, input handling, procedural level generator, destructible terrain and stage
  progression. Build and debug help (VS2022 SDL_Init ordering, SDL3 include/library paths).
  And architecture planning around the Nystrom patterns.
- **Programming testing:** playthroughs, clean builds, driving warnings to zero, headless
  smoke validation, and reviewing the development history for steady progress.
- **Readme/report crafting:** drafting `README.md`, `report.md`, `proposal.md` and this log.
- **Asset support (limited):** the characters and most art are human-made. AI mainly helped
  with the terrain (the varied Wang tiles). I didn't use it for the actual text.

## Example Prompts
- Code assistant:
  - "Create a template SDL C++ project for me to get started with my project?"
  - "Implement Iron Meridian prototype: scrolling level, combat, destructibles."
  - "Configure VS2022 project to link SDL3 and SDL3_image from a bundled SDK directory."
  - "Fix SDL_Init ordering so base path and config loading work on VS2022."
- Programming testing:
  - "Analyse my work on CW1 and plan next steps."
  - "Expand the implementation plan and record it in the repository."
- Readme/report crafting:
  - "Document the project to an adequate level so it can be understood in a fresh chat
    session."
  - Drafting `proposal.md`, `report.md` and this log.

## Verification Process
- All generated code was compiled with `make` (C++17, `-Wall -Wextra -Wpedantic`) and run
  locally.
- Warnings fixed to zero. Runtime tested with full playthroughs.
- Headless validation via `make smoke` (`--validate`, framebuffer read-back) and unit tests
  via `make test` (22 tests).
- Development history reviewed for steady progress. Build artifacts excluded via `.gitignore`.
- VS2022 Release|x64 build verified on the development machine (and under Wine). SDL DLLs
  copied to the output directory via PostBuildEvent.

## Repository Evidence
- Incremental development from the initial template through feature additions, all on
  `main`.
- Pattern implementations: player state machine, projectile/particle pools, destruction
  event queue, seeded procedural level generator.
- Normalised `PlayerInput` and optional SDL3 controller support.
- Five-stage procedural progression with per-stage themes, dynamic lighting, destructible
  props, a multi-phase boss and a persistent high score.
- Build artifacts excluded via `.gitignore`.
- VS solution file `IronMeridian.sln` and project `IronMeridian.vcxproj` included for
  VS2022.

## Verification of AI Outputs
- AI-generated code was reviewed, corrected and integrated manually.
- Changes were tested via clean builds and runtime playthroughs.
- The development history shows refinement beyond the initial AI output, with clear change
  messages (e.g. "Introduce player state machine states and transitions", "Add object pools
  for projectiles and particles").
- No AI output was included without review. All generated code compiles and runs.