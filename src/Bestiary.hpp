#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {
// Ground contact at feet. Size is the creature's nominal length or wingspan.
// Alert and hurt are normalized attack wind-up and hit intensity.
void drawBeast(Raster& r, Vec3 feet, float yaw, float size, int kind, float t, float alert, float hurt);
} // namespace snakecraft::wild
