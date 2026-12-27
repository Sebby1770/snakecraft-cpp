#pragma once

#include "Terrain.hpp"
#include <array>

namespace snakecraft::wild {
inline constexpr float FrontierWidth = 96000, FrontierDepth = 72000;
inline constexpr Vec3 FrontierStart { 48500, 0, 36500 };
inline constexpr std::array<const char*, 12> FrontierNames { "Jade Hollow", "Sunspires", "Frostpine",
    "Ashfall", "Lotus Marsh", "Starcap Grove", "Coral Strand", "Copperwood", "Orchid Vale", "Ghostlight Fen",
    "Quartz Peaks", "Liongrass" };
inline constexpr std::array<unsigned, 12> FrontierColors { 0x82e973, 0xffc66a, 0xbbecff, 0xff795a, 0x3adabc,
    0xc292ff, 0x53f4ee, 0xef943a, 0xff94ba, 0x8adfab, 0x828aff, 0xf0dd60 };

int frontierBiome(Vec3 p);
float frontierHeight(float x, float z);
bool frontierWater(Vec3 p);

// Signed river bed, local ground palette and distance to the district glade.
struct FrontierSite {
    float bed, hue, radius;
    int biome;
};
FrontierSite frontierSite(float x, float z);
} // namespace snakecraft::wild
