# Changelog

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
