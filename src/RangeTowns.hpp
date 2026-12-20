#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {
struct Evercoil;

// Towns, nests, signal towers and the Heart Tree. "player" is the camera's
// current subject, in the same unwrapped coordinates as the camera.
void drawRangeTowns(Raster& r, Vec3 player, float t, const Evercoil& game);
} // namespace snakecraft::wild
