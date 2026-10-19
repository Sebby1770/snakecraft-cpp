# Snakecraft

You are a small snake on the floor of a wet jungle. Ferns are taller than you are. Eat what you can carry, bring it back to the nest, and spend it on a body that can swim, climb, and see in the dark.

The simulation is headless and tested. The window is a raylib scene: height-mapped ground, wind-moved foliage, a river with a current, and a snake built from the path you actually travel.

Version 0.4 grid saves are not loaded. Nest progress lives in `~/.snakecraft/nest.json`. Each death and each extract also appends a row to `~/.snakecraft/runs.sqlite`, and the HUD shows the best score from that file. If SQLite is missing when you configure the build, the ledger is skipped and the game still builds.

## Play

| Input | Action |
| --- | --- |
| W / S or arrows | Throttle |
| A / D, arrows, or mouse | Steer |
| Space | Lunge (farther with Fangs) |
| E | Bank carried biomass at the nest |
| Tab | Upgrade wheel (pauses the jungle clock; wind keeps moving) |
| 1–9, 0, -, = | Buy the highlighted upgrade while the wheel is open, if you are at the nest |
| Q | Burrow, once you own it |
| P | Pause and orbit |
| Right click | Release or capture the mouse |
| F5 / F9 | Save / load nest and unlocks |
| R | Start another run; the nest remembers |
| Esc | Quit |

Swim is what lets you cross the river. Until then the current pushes you downstream. A hornbill marks the ground before it strikes. Dying drops what you are carrying and keeps the nest tier.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
open build/Snakecraft.app
```

The terminal build is a debug view of the same simulation:

```sh
./build/snakecraft
```

Commands there are single letters: `w a s d e b r q`.

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Tests cover the facing frame, the follow camera, seeded terrain, movement, eating, self-collision, the river current, swim, nest save/load, the run ledger, and the hornbill warning. They do not open a window. The ledger test uses a temporary sqlite file.

`SNAKECRAFT_SMOKE=1` runs the window for about a second and a half and exits. That path is for a local smoke check, not for CI.

## Layout

```text
src/sim/     headless jungle, snake, upgrades, nest save, run ledger
src/app/     raylib scene
src/term/    debug shell
assets/      ground, bark, scales, fern, grass, canopy
tests/       ctest
```

Raylib 5.5 is fetched by CMake. If that fetch fails, the core library and tests still build; pass `-DSNAKECRAFT_BUILD_DESKTOP=OFF` to skip the app on purpose.
