#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {

void drawSettlement(
    Raster& r, int index, float time, Vec3 player, bool showcase = false, bool completed = false);

} // namespace snakecraft::wild
