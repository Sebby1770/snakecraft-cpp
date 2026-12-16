#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {

void seaTurtle(Raster& r, Vec3 p, float yaw, float size, float time, int kind = 0);
void seaJelly(Raster& r, Vec3 p, float size, float time);
void seaManta(Raster& r, Vec3 p, float yaw, float size, float time);
void seaShark(Raster& r, Vec3 p, float yaw, float size, float time, float anger);
void drawShoals(Raster& r, int zone, float time, Vec3 player);

} // namespace snakecraft::wild
