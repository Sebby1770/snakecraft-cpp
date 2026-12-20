#pragma once

#include "Graphics.hpp"

namespace snakecraft::wild {
enum class SceneArt { Galaxy, Keep, Reef, Whale, Camp, Race, Classic, Cabin };
Texture postcard(Canvas& c, SceneArt art);
} // namespace snakecraft::wild
