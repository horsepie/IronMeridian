# AI Development Log

## AI Tools Used
- opencode (LLM assistant) for code generation, refactoring, documentation, planning and debugging.

## Categories of Use
- Creating game assets: models, sprites, font and title art, music and sound effects (via Blender/Python render scripts, post-processing, and validation tools).
- Code assistant: code generation and refactoring (player state machine, object pools, event queue, input handling), build and debugging assistance (VS2022 SDL_Init ordering, SDL3 include/library paths), and architecture/implementation planning (Nystrom patterns: State, Object Pool, Event Queue, Component).
- Programming testing: runtime playthroughs of both levels, clean builds, warning fixes to zero, asset validation with tools/validate_sprites.py, and repository history review for incremental commits.
- Readme report crafting: documentation drafting including this AI Development Log, proposal.md, report.md, and playtesting templates.

## Example Prompts
- Asset creation: "The 64px post-process is noisy/dithered; the visor is barely visible. Make the rifle chunkier." / "I want more of a stocky and less tall look, similar to Cybernator and walking-tank Gundam designs." / "Improve mecha asset pipeline: toon materials, outlines, contact sheet, validation."
- Code assistant: "Create a template SDL C++ project for me to get started with my project?" / "Implement Iron Meridian prototype: scrolling level, combat, destructibles." / "Configure VS2022 project to link SDL3, SDL3_image and SDL3_ttf from a bundled SDK directory." / "Fix SDL_Init ordering so base path and config loading work on VS2022."
- Programming testing: "Analyse my work on CW1 and plan next steps." / "Expand the implementation plan and record it in the repository."
- Readme report crafting: "Document the project to an adequate level so it can be understood by the LLM in a fresh chat session." / proposal.md, report.md, and this AI Development Log.

## Verification Process
- All generated code was compiled with `make` (C++17, `-Wall -Wextra -Wpedantic`) and run locally.
- Warnings fixed to zero; runtime tested with playthroughs of both levels.
- Asset outputs validated with `tools/validate_sprites.py`.
- Git history reviewed for incremental commits; build artifacts excluded via `.gitignore`.
- VS2022 Release|x64 build verified on the development machine; SDL DLLs copied to OutDir via PostBuildEvent.

## Repository Evidence
- Incremental commits from initial template through feature additions (40 commits on main).
- Pattern implementations: player state machine, projectile/particle pools, destruction event queue.
- Normalized `PlayerInput` and optional SDL3 controller support.
- Multi-level loading with `assets/level1.txt` and `assets/level2.txt`.
- Build artifacts excluded via `.gitignore`.
- VS solution file `IronMeridian.sln` and project `IronMeridian/IronMeridian.vcxproj` committed for VS2022.

## Verification of AI Outputs
- AI-generated code was reviewed, corrected, and integrated manually.
- Changes were tested via clean builds and runtime playthroughs.
- Repository history demonstrates refinement beyond initial AI-generated output, with meaningful commit messages (e.g. "Introduce player state machine states and transitions", "Add object pools for projectiles and particles").
- No AI output was committed without review; all generated code compiles and runs.
