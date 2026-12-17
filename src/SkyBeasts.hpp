#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {

void skyDragon(Raster& r, Vec3 p, float yaw, float size, float time, float fury, bool friendly = false);
void skyRaider(Raster& r, Vec3 p, float yaw, float size, float time, float fury, int kind);

} // namespace snakecraft::wild
