#pragma once
#include "Raster.hpp"

namespace snakecraft::wild {
// Rotate a radius-12 planet into the current player's tangent frame.
void drawPlanet(
    Raster& r, int world, Vec3 axisX, Vec3 axisY, Vec3 axisZ, float t, int restored, bool showcase);
} // namespace snakecraft::wild
