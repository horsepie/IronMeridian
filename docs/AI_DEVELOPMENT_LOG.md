# AI Development Log

## AI Tools Used
- opencode (LLM assistant) for code generation, refactoring, and documentation.

## Categories of Use
- Code generation and refactoring.
- Asset pipeline scripting (Blender/Python, ImageMagick).
- Documentation drafting.
- Build and debugging assistance.
- Architecture and implementation planning.

## Example Prompts
- "Create a template SDL C++ project for me to get started with my project?"
- "Implement Iron Meridian prototype: scrolling level, combat, destructibles."
- "Improve mecha asset pipeline: toon materials, outlines, contact sheet, validation."
- "Document the project to an adequate level so it can be understood by the LLM in a fresh chat session."
- "Analyse my work on CW1 and plan next steps."
- "Expand the implementation plan and record it in the repository."

## Verification Process
- All generated code was compiled with `make` (C++17, `-Wall -Wextra -Wpedantic`) and run locally.
- Warnings fixed; runtime tested with playthroughs of both levels.
- Asset outputs validated with `tools/validate_sprites.py`.
- Git history reviewed for incremental commits; build artifacts excluded via `.gitignore`.

## Repository Evidence
- Incremental commits from initial template through feature additions.
- Pattern implementations: player state machine, projectile/particle pools, destruction event queue.
- Normalized `PlayerInput` and optional SDL3 controller support.
- Multi-level loading with `assets/level1.txt` and `assets/level2.txt`.
- Build artifacts excluded via `.gitignore`.

## Verification of AI Outputs
- AI-generated code was reviewed, corrected, and integrated manually.
- Changes were tested via clean builds and runtime playthroughs.
- Repository history demonstrates refinement beyond initial AI-generated output.