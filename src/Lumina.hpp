#pragma once

#include "Raster.hpp"

namespace snakecraft::wild {
struct Evercoil;
void drawWonders(Raster& r, const Evercoil& world, Vec3 observer, float time);
void drawPanorama(Raster& r, const Evercoil& world, int region, float time, bool cover, int hour, int film);
void lightPreset(int hour, float& night, float& dusk);
} // namespace snakecraft::wild
