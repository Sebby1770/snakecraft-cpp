#pragma once
#include "Raster.hpp"

namespace snakecraft::wild {
// All coordinates are the local copy of a ground point nearest the camera.
void drawForage(Raster& r, Vec3 feet, int kind, float t);
void drawDen(Raster& r, Vec3 feet, int level, float t, float fuel);
void drawOutpost(Raster& r, Vec3 feet, int biome, float t);
void drawAltar(Raster& r, Vec3 feet, int kind, float t, bool lit);
void drawClutch(Raster& r, Vec3 feet, int biome, float t, bool hatched);
// Center is the head position in flight, including the follower's hover height.
void drawHatchling(Raster& r, Vec3 center, float yaw, int biome, float t);
} // namespace snakecraft::wild
