# SDL3 C++ Game Template

A minimal, OOP-structured starter project for COMP3016 Assignment A (SDL3 + modern C++).

## Build (Linux / Makefile)

```bash
make            # build
make run        # build and run
make clean      # clean
```

Object files are placed in `build/`. Requires SDL3 development headers. Optional: SDL3_ttf / SDL3_image (auto-detected via pkg-config). A font (`assets/font.ttf`) and player sprite (`assets/guy.png`) are vendored for convenience.

## Build (Windows / Visual Studio 2022)

1. Create an empty C++ project.
2. Add all files under `src/` to the project.
3. Set C++ standard to C++17 (or later).
4. Add SDL3 (and optionally SDL3_ttf / SDL3_image) include and lib directories.
5. Link `SDL3.lib` (plus `SDL3_ttf.lib`, `SDL3_image.lib` if used).
6. Copy required DLLs next to the executable.
7. Place the `assets/` folder next to the executable.

## Controls

- WASD / Arrow keys: move player
- P: pause / resume
- ESC / window close: quit

## Project Structure

```
src/
  main.cpp
  game.h / game.cpp
  game_object.h / game_object.cpp
  player.h / player.cpp
  file_manager.h / file_manager.cpp
assets/
  config.txt
build/          (generated)
```
