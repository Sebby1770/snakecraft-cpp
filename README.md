# Snakecraft

Eat apples, tunnel through mountains and build your way across an endless series of valleys. Snakecraft is a C++20 game with a pixel-art desktop edition and a terminal edition that share the same simulation and local saves.

![Snakecraft title screen with a green snake, a red apple and a waterfall](docs/title.png)

## Play on macOS

With the Xcode command line tools and Homebrew installed, run these commands from the repository.

```sh
brew install cmake pkg-config sdl2 sdl2_ttf sdl2_image
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
open build/Snakecraft.app
```

For a self-contained local Mac build, run `scripts/package-macos.sh build`. This bundles the Homebrew libraries, their notices and the game assets into `build/portable/Snakecraft.app` and `build/portable/Snakecraft.zip`. The app uses an ad-hoc signature for local use and has no Apple notarization.

## Play on Ubuntu

```sh
sudo apt-get install build-essential cmake pkg-config libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/Snakecraft
```

Keep the adjacent `assets` directory with the Linux executable. The desktop edition includes its own font, a synthesized stereo soundtrack and sound effects. If there is no audio device, play continues silently.

## Your first run

Select **New Adventure** and press **Enter**. Your first apple is straight ahead. Hold **Space** to carve a tunnel through the next obstacle and steer with the arrow keys. Choose **Relaxed** in Settings if you want more time to plan each turn.

![A player with a six-apple combo mining blocks in Sunrise Vale](docs/snakecraft-preview.png)

- **Complete three quests** to open the next valley. Each quest earns 50 points and restores a missing heart. Keep your snake, inventory and combo while the terrain changes around you. Sunrise Vale, Frost Hollow and Ember Ridge cycle with fresh layouts.
- **Mine blue ore** and press **C** to craft a shield. A collision breaks the shield and respawns your snake with your hearts and combo intact. Without a shield, it costs a heart and resets the combo.
- **Chase gold apples** for 25 base points. Red apples give 10. Each extra bite in a combo adds two points. Mine purple apples with Space to clear them before they break the combo and shrink your snake.
- **Build with your haul.** Select dirt, stone, wood or sand, then place it in the outlined cell. Turn away or mine the block before the next step.
- **Rewind a mistake** with **U**, even after losing the last heart. Up to 24 recent moves and actions can be undone. On desktop your score enters the local top five when you leave a finished run, so undoing a death cannot submit it twice.

## Controls

| Desktop key | Action |
| --- | --- |
| WASD or arrows | Steer, with a second turn buffered for tight corners |
| Enter | Select a menu item or start moving |
| Space | Mine ahead, hold to keep digging |
| Tab / E | Cycle materials / place a block |
| C | Craft a shield with one ore |
| T | Switch between solid edges and wrap-around portals |
| U | Undo a move or action |
| P or Esc | Pause, resume or go back |
| F5 / F9 | Save / load |
| R | Retry the same world from the start |
| M | Toggle music |
| F or F11 | Toggle fullscreen |
| Q | Quit |

Click a menu item, inventory block, shield, music button or pause button to use it. The game pauses if the window loses focus during play. Settings include three speeds, reduced motion and separate music and effect switches.

## Terminal edition

The terminal build needs CMake and a C++20 compiler. It starts moving immediately. Use WASD, tap Space to mine, press P to pause and use **5 / 9** for save / load.

```sh
cmake -S . -B build/terminal -DSNAKECRAFT_BUILD_DESKTOP=OFF
cmake --build build/terminal --parallel
./build/terminal/snakecraft
```

Both editions support `--seed 1770` for repeatable runs on the same build.

## Saves and preferences

Both editions share one manual save slot at `~/.snakecraft/savegame.txt` and a leaderboard at `~/.snakecraft/highscores.txt`. The desktop edition remembers preferences in `~/.snakecraft/settings.txt`. Saving replaces the previous slot. Select **Continue** on the title screen to resume. The rewind history stays in memory only.

Version 1 saves load with defaults for fields the previous format omitted. New saves retain health, shields, quests, fruit, wrap mode, streaks and random state. The random state uses the local C++ library's format, so moving saves between platforms can fail.

## Tests and screenshots

```sh
ctest --test-dir build --output-on-failure
```

Desktop tests use SDL's dummy video and audio drivers and temporary data. They exercise navigation, steering, collisions, mining, shields, save and load, score submission and frame capture. The core suite also runs without SDL.

Capture the title screen on macOS with the command below. On Linux, use `./build/Snakecraft`. The other scenes are `game`, `ready`, `pause`, `guide`, `scores` and `settings`.

```sh
SDL_VIDEODRIVER=dummy ./build/Snakecraft.app/Contents/MacOS/Snakecraft --scene title --screenshot build/title.png
```

## Artwork and licenses

The [title illustration](docs/title-art.md) was generated for Snakecraft. The logo, [sprite artwork](src/Sprites.hpp), terrain, effects and [music](src/Audio.cpp) are drawn or synthesized by the game. The bundled [Jersey 10](https://github.com/google/fonts/tree/main/ofl/jersey10) font by Sarah Cadigan-Fried is distributed under the [SIL Open Font License](assets/OFL.txt). The game code is [MIT licensed](LICENSE).
