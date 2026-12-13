# Snakecraft

Keep a growing snake alive for three nights on a 3D island. Forage in the forest, leap over your tail and light a campfire before the wolves arrive. Reach the fourth sunrise to win, or keep going in endless survival.

![Snakecraft 3D Survival with a green snake in a red scarf watching an apple](docs/survival-title.png)

The desktop game opens in **3D Survival**. Select **Classic 2D** for the pixel-art adventure. The terminal edition also plays Classic.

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

## Your first night

Choose **New Survival**. Hold **E** for the first four seconds and let the snake follow the path straight ahead. You’ll eat two apples and gather enough wood and ore for both recipes. Press **C** to craft a shield. Save the wood for dusk.

![The follow camera looks over a striped snake toward apples and crystal outcrops](docs/survival-3d.png)

- **Forage during the day.** Steer with **A** and **D**. Apples help you grow and restore food and health. Golden apples give a bigger boost. If food runs out, you start losing health.
- **Watch your tail.** You can jump over rocks, wolves and your own body. Sprinting and jumping use stamina. Slow down to recover. A shield absorbs one impact.
- **Make camp at dusk.** Each cycle has 47 seconds of daylight and 28 seconds of night. Find open ground and press **B** to spend two wood on a 50-second fire. Hold **S** to stop in its glow. The safety timer tells you how long the fire will protect you. Hold **X** to rest at five times normal speed. Time returns to normal at dawn, when protection expires or when food gets low.
- **Scan the island.** The map rotates with the camera. Large red dots mark wolves, pink and gold dots mark fruit, and cyan dots mark crystals. Hold **Z** to check behind you. More wolves hunt each night.
- **Reach day four.** Choose **Keep Surviving** after your third night to play for a higher score with the same snake and supplies.

![The snake resting at a campfire beside the sea at night](docs/survival-night.png)

### Survival controls

| Input | Action |
| --- | --- |
| Enter | Select or start moving |
| A / D or Left / Right | Turn while moving or stopped |
| W or Up | Hold to sprint |
| S or Down | Hold to brake to a stop |
| Space | Jump |
| E | Hold to gather wood from trees and ore from blue crystals |
| B / C | Light a fire with two wood / craft a shield with one ore |
| X | Hold to rest at a campfire at night |
| Z / right mouse drag | Look back / look around |
| V or scroll wheel | Change camera distance |
| Esc or P | Pause, resume or go back |
| F5 / F9 | Save / load |
| R | Retry the same island when paused or after a run |
| M | Toggle music |
| F or F11 | Toggle fullscreen |
| Q | Quit |

You can click the crafting recipes, camera and pause controls. The game pauses when the window loses focus. Settings include reduced motion, camera distance and separate switches for music and sound effects.

## Classic 2D

Select **Classic 2D** from the main menu. Press **Esc** on the Classic title screen to return to Survival.


Select **New Adventure** and press **Enter**. Your first apple is straight ahead. Hold **Space** to carve a tunnel through the next obstacle and steer with the arrow keys. Choose **Relaxed** in Settings if you want more time to plan each turn.

![A player with a six-apple combo mining blocks in Sunrise Vale](docs/snakecraft-preview.png)

- **Complete three quests** to open the next valley. Each quest earns 50 points and restores a missing heart. Keep your snake, inventory and combo while the terrain changes around you. Sunrise Vale, Frost Hollow and Ember Ridge cycle with fresh layouts.
- **Mine blue ore** and press **C** to craft a shield. A collision breaks the shield and respawns your snake with your hearts and combo intact. Without a shield, it costs a heart and resets the combo.
- **Chase gold apples** for 25 base points. Red apples give 10. Each extra bite in a combo adds two points. Mine purple apples with Space to clear them before they break the combo and shrink your snake.
- **Build with your haul.** Select dirt, stone, wood or sand, then place it in the outlined cell. Turn away or mine the block before the next step.
- **Rewind a mistake** with **U**, even after losing the last heart. Up to 24 recent moves and actions can be undone. On desktop your score enters the local top five when you leave a finished run, so undoing a death cannot submit it twice.

### Classic controls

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

### Terminal edition

The terminal build needs CMake and a C++20 compiler. It starts moving immediately. Use WASD, tap Space to mine, press P to pause and use **5 / 9** for save / load.

```sh
cmake -S . -B build/terminal -DSNAKECRAFT_BUILD_DESKTOP=OFF
cmake --build build/terminal --parallel
./build/terminal/snakecraft
```

Both editions support `--seed 1770` for repeatable runs on the same build.

## Saves and preferences

**Survival** uses a manual save slot at `~/.snakecraft/survival.txt`. Press **F5** before quitting, then choose **Continue** when you return. Loading starts with the clock stopped until you move. The game saves the island, your trail and supplies, the wolves and remaining campfire time. The best score and settings live in `~/.snakecraft/survival-settings.txt`.

The desktop and terminal versions of **Classic** share one manual save slot at `~/.snakecraft/savegame.txt` and a leaderboard at `~/.snakecraft/highscores.txt`. The desktop edition remembers preferences in `~/.snakecraft/settings.txt`. Saving replaces the previous slot. Select **Continue** on the title screen to resume. The rewind history stays in memory only.

Version 1 Classic saves load with defaults for fields the previous format omitted. New saves retain health, shields, quests, fruit, wrap mode, streaks and random state. The random state uses the local C++ library's format, so moving saves between platforms can fail.

## Tests and screenshots

```sh
ctest --test-dir build --output-on-failure
```

The simulation tests cover terrain, movement, jumping, hunger, crafting, wolf encounters, victory, endless play and save recovery. Desktop tests use SDL’s dummy video and audio drivers and temporary data to check menus, camera controls, gameplay, focus loss, reloading and frame capture. Classic has its own simulation and desktop tests.

Capture the title screen on macOS with the command below. On Linux, use `./build/Snakecraft`. Other scenes include `game`, `ready`, `dusk`, `night`, `pause`, `guide`, `settings`, `classic` and `scores`.

```sh
SDL_VIDEODRIVER=dummy ./build/Snakecraft.app/Contents/MacOS/Snakecraft --scene title --screenshot build/title.png
```

## Artwork and licenses

The [island, wildlife and 3D title scene](src/Island.cpp) are built from meshes and drawn with a [software renderer](src/Raster.cpp). The [Classic title illustration](docs/title-art.md) was generated for Snakecraft. The logo, [sprite artwork](src/Sprites.hpp), terrain, effects and [music](src/Audio.cpp) are drawn or synthesized by the game. The bundled [Jersey 10](https://github.com/google/fonts/tree/main/ofl/jersey10) font by Sarah Cadigan-Fried is distributed under the [SIL Open Font License](assets/OFL.txt). The game code is [MIT licensed](LICENSE).
