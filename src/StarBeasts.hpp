#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {

// The local vertical follows the planet. Facing runs along its tangent plane.
void starGuardian(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge);
void starCub(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge);
void starHunter(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge);

} // namespace snakecraft::wild
