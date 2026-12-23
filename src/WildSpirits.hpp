#pragma once
#include "Raster.hpp"

namespace snakecraft::wild {
// The center lies between the wing roots, and span is the full wingspan in metres.
void drawSpirit(Raster& r, Vec3 center, float heading, float span, int region, float t, bool restored);
void drawSongGate(
    Raster& r, Vec3 center, Vec3 normal, float radius, int region, float t, bool active, bool finale);
} // namespace snakecraft::wild
