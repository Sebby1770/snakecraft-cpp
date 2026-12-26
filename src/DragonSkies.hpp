#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {
// Draw between wildSkies and the terrain. Pass -1 for the roaming weather
// front, or 0..3 for the elemental sky around a particular dragon.
void dragonSkies(Raster& r, Vec3 observer, float t, int kind, float strength, bool motion);
} // namespace snakecraft::wild
