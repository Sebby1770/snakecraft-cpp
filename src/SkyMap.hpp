#pragma once
#include "Terrain.hpp"
#include <array>

namespace snakecraft::wild {
struct SkyIsle {
    Vec3 pos;
    float radius;
    const char* name;
};

inline constexpr std::array<SkyIsle, 10> Isles { { { { 0, 0, 12 }, 20, "Skyhold" },
    { { -32, 4, -25 }, 15, "Blossom Reach" }, { { 31, 2, -22 }, 16, "Amber Quarry" },
    { { -74, 11, -53 }, 17, "Winterglass" }, { { -62, 3, 32 }, 16, "Lagoon Key" },
    { { -16, 8, 75 }, 17, "Sundial Mesa" }, { { 48, 6, 59 }, 16, "Lilac Hollow" },
    { { 78, 13, 7 }, 17, "Cinderpeak" }, { { 34, 9, -70 }, 15, "Starfall Ruins" },
    { { -16, 16, -110 }, 20, "Tempest Keep" } } };
} // namespace snakecraft::wild
