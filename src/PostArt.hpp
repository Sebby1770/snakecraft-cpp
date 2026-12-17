#pragma once
#include "Raster.hpp"

namespace snakecraft::wild {
struct SkyPost;
void drawPost(Raster& r, const SkyPost& post, float t);
} // namespace snakecraft::wild
