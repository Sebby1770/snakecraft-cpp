#pragma once
#include "FlightRecord.hpp"
#include "Raster.hpp"

namespace snakecraft::wild {
void drawCourse(Raster& r, const SkyRush& race, const FlightRecord* ghost, Vec3 player, float time);
void drawWake(Raster& r, const Survival& game, float time, bool boosted);
} // namespace snakecraft::wild
