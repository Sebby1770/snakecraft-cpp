# Changelog

## [1.1.0] - 2026-10-20

### Added
- The camera sits behind the body and looks at the head, so the opening view shows the tail, the body, and the eyes together.
- A clip-space sky: blue-green at noon, amber at dusk, deep blue at night. Fireflies still come out on the night window.
- Grass and ferns are drawn only within 8 m of the snake, with their stems on the heightmap. A few nearby trees have a trunk and three leaf cards whose bottoms meet the upper third of that trunk.
- A local run ledger at `~/.snakecraft/runs.sqlite`. Each death and each extract writes seed, score, tier, owned upgrades, and cause. The HUD shows the best score from that file. Nest progress stays in `nest.json`.

## [1.0.0] - 2026-10-19

### Added
- A continuous 3D jungle. The snake is small, the camera sits in the leaf litter, and the body is a tube along the path.
- Nest upgrades: length, digest, fangs, venom, armor, iridescence, camouflage, heat pits, tremor sense, swim, climb, and burrow.
- A river current that swim removes, vine gates that climb opens, predators with a hornbill telegraph, and prey worth biomass.
- Persistent nest tier and unlocks in `~/.snakecraft/nest.json`. Death drops carried biomass and keeps the nest.
- Headless CTest coverage for frame, terrain, movement, eating, collision, river, save, and the telegraph.
- Raylib window with terrain, water, wind-moved foliage, fog, light shafts, dusk fireflies, and a procedural scale shader.

### Removed
- The SDL2 tile board, mining, and block placement. Old 0.4 save files are not loaded.

## [0.4.0] - 2026-08-18

### Added
- Three lives, poison food, and a terminal `--seed`.

## [0.3.0] - 2026-08-18

### Added
- Wrap mode, combo scoring, golden food, and undo.

## [0.2.0] - 2026-07-06

### Added
- Biomes, sand, ore, high scores, and save/load for the tile game.

## [0.1.0] - 2026-05-11

### Added
- SDL2 snake with mining, building, and a terminal fallback.
