![IRON MERIDIAN logo](static/logo.png)

This is a simple side scroller shooter made with **SDL3** and **C++17** (ewww OOP) for my **COMP3016: Immersive Game Technologies** coursework.

You play as a mecha robot and need to kill all the other (probably) evil robots to win! It's *kind of* a roguelike in that there are 5 levels to beat with a different layout each time, and when you die, you go back to stage 1!

- `WASD` or arrows to move.
- Use the mouse to aim.
- Left click to shoot regular bullets.
- Right click to shoot your rockets (limited ammo).
- `Space` to dash into walls and enemies.
- `P` to pause
- `Esc` to leave
- `F2` to go to the level editor.
- `F11` for fullscreen.

Here's a screenshot of the game in action:
![screenshot](static/screenshot.png)

Oh yeah, there's a simple level editor too, but as with all developer tools, its not exactly user-friendly LOL:
![editor](static/editor.png)

I made this on my trusty Linux system but **hopefully** it works on Windows too! I've included the Visual Studio config and tried it in a VM and with Wine but we know how Micro$hit are with software ;)

## Buuuut how do I run it??? (clueless Windows users)
- Open `IronMeridian.sln` in Visual Studio 2022.
- Select configuration `Release x64` (or `Debug x64`).
- Press `Ctrl+Shift+B` to build, or `F5` to run.
- ???
- Profit!

## Makefile commands (literally all you need to do on Linux)

```bash
make            # Build
make run        # Build and run
make test       # Build and run unit tests
make smoke      # Run smoke tests (of COURSE an LLM added this shit, left in cause lol)
make clean      # Remove build artifacts
```

if you're still stuck, I included a `.zip` with a static Windows build of the game that should **just werk**!

[![werks on my machine :D](https://avatars.githubusercontent.com/u/150309928)](https://blog.codinghorror.com/the-works-on-my-machine-certification-program/)

## Dependencies
I vendored these into the repo directly as I don't really trust dynamic linking, and it makes it easier for the examiners.
- **SDL3**: bundled under `SDL3/`.
- **libxmp**: for tracker music, under `third_party/libxmp/` (LGPL-2.1 repo [here](https://github.com/libxmp/libxmp)).

## AI Notice!
I used some open weight models on OpenCode like DeepSeek to help me throughout development with architecture planning, writing tests, and generally managing with C++'s shite.

I ended up going with human-made assets other procedual slop for most of the characters to give it some much needed *sovl* but its still used for stuff like the terrain. I at least put a little thought into it and made it make varied wang tiles but I'll probably go fully human assets for my next project as it is more interesting.

I didn't use it for any of the text in this project as I value your time and won't just feed you generic drivel from an LLM. :)
