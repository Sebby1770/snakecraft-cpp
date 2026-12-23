#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {
// Draw the far skyline and local particles immediately after beginRange.
void wildSkies(Raster& r, Vec3 observer, float t, float night, float dusk, bool motion);
} // namespace snakecraft::wild
