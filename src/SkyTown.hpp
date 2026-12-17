#pragma once

#include "Raster.hpp"
#include <array>

namespace snakecraft::wild {
void drawTown(Raster& r, float time, Vec3 player, const std::array<int, 6>& levels, unsigned freed);
}
