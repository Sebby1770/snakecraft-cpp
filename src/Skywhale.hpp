#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {

// A unit whale is two metres across. Positive yaw turns its nose toward +X.
void skywhale(Raster& r, Vec3 center, float yaw, float scale, float time, bool calf, float song);

} // namespace snakecraft::wild
