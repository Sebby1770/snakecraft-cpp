#pragma once

#include "Raster.hpp"
#include <vector>

namespace snakecraft::wild {
// Head is the origin. The dragon faces forward(yaw), with wingspan size
// and a trailing tail reaching about 1.3 spans behind it. A player can
// supply the continuous body samples from their own flight path instead.
void drawWyrm(Raster& r, Vec3 head, float yaw, float size, int kind, float t, float hurt, bool freed,
    const std::vector<Vec3>* trail = nullptr);

// A pulse lasts .8s. Life decreases from 1 to 0.
void dragonBreath(Raster& r, Vec3 head, float yaw, int kind, float t, float life);
} // namespace snakecraft::wild
