#pragma once

#include "Terrain.hpp"
#include <array>
#include <cstdint>

namespace snakecraft::wild {
// Every system uses the same wrapped XZ coordinates, including the two cameras.
// Coordinates are metres. Positive X is east, positive Z is south.
inline constexpr float RangeWidth = 4800, RangeDepth = 3600, RegionSize = 1200;
inline constexpr int RegionCount = 12;
inline constexpr std::array<int, RegionCount> RegionGrid { 2, 9, 10, 5, 1, 0, 7, 3, 6, 8, 4, 11 };
inline constexpr std::array<std::uint32_t, RegionCount> RegionColor { 0x9fed77, 0xffbe3c, 0x8beafa, 0x7689ff,
    0xff6943, 0xea81e2, 0xffad61, 0x38ebca, 0xfac478, 0x8abdfc, 0xae94fe, 0xffaec1 };
inline constexpr std::array<const char*, RegionCount> CityNames { "Bloomhaven", "Amberkeep", "Frostgate",
    "Opal Quay", "Cinderwall", "Lunacrest", "Sunwatch", "Wickwater", "Brassport", "Cirrus", "Thunderhead",
    "Firstlight" };

inline float wrapAxis(float v, float extent)
{
    return v - extent * std::floor(v / extent);
}
inline Vec3 wrapRange(Vec3 p)
{
    return { wrapAxis(p.x, RangeWidth), p.y, wrapAxis(p.z, RangeDepth) };
}
inline Vec3 rangeDelta(Vec3 from, Vec3 to)
{
    auto d = to - from;
    d.x -= RangeWidth * std::round(d.x / RangeWidth);
    d.z -= RangeDepth * std::round(d.z / RangeDepth);
    return d;
}
inline Vec3 nearRange(Vec3 point, Vec3 observer)
{
    return observer + rangeDelta(observer, point);
}
inline float rangeDistance(Vec3 a, Vec3 b)
{
    auto d = rangeDelta(a, b);
    return std::sqrt(d.x * d.x + d.z * d.z);
}
inline int regionAt(Vec3 p)
{
    p = wrapRange(p);
    return RegionGrid[std::min(3, int(p.x / RegionSize)) + 4 * std::min(2, int(p.z / RegionSize))];
}
inline constexpr Vec3 cityAt(int region)
{
    for (int i = 0; i < RegionCount; ++i)
        if (RegionGrid[i] == region) return { (i % 4 + .5f) * RegionSize, 0, (i / 4 + .5f) * RegionSize };
    return { };
}
inline constexpr std::array<const char*, RegionCount> WonderNames { "Skybell Falls", "Amber Spiral",
    "Rime Cathedral", "Pearl Tide", "Cinder Crown", "Moonwell", "Sun Gate", "Lantern Fleet",
    "Clock Gardens", "Cloud Diver", "Storm Harps", "Wings of Dawn" };
inline constexpr Vec3 wonderAt(int region)
{
    return cityAt(region) + Vec3 { 405, 0, -91 };
}
inline constexpr Vec3 lookoutAt(int region)
{
    return wonderAt(region) + Vec3 { 0, 0, 130 };
}
inline constexpr Vec3 nestAt(int region, int index)
{
    constexpr Vec3 offsets[] { { 0, 0, 110 }, { 324, 0, -258 }, { -395, 0, 201 } };
    return cityAt(region) + offsets[index];
}
inline constexpr Vec3 relicAt(int region)
{
    return cityAt(region) + Vec3 { 265, 0, 392 };
}
inline constexpr Vec3 beaconAt(int region)
{
    return cityAt(region) + Vec3 { -147, 0, -399 };
}
inline constexpr Vec3 Haven { 1530, 0, 2130 };
inline constexpr Vec3 HeartTree { 2130, 0, 2150 };
inline constexpr Vec3 FirstTrail { 1800, 0, 1935 };
} // namespace snakecraft::wild
