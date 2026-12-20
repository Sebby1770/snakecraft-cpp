#pragma once
#include "RangeMap.hpp"

namespace snakecraft::wild {
// A sample shared by the playable surface, chart and streamed mesh. Negative
// bed heights are submerged. Rivers and lakes all use the same sea level.
struct RangeSample {
    float bed;
    std::uint32_t tint;
    int region;
    bool road, clearing;
};
RangeSample sampleLand(float x, float z);
inline float landHeight(float x, float z)
{
    return std::max(0.f, sampleLand(x, z).bed);
}
inline bool landWater(float x, float z)
{
    return sampleLand(x, z).bed < 0;
}
inline std::uint32_t landTint(float x, float z)
{
    return sampleLand(x, z).tint;
}
} // namespace snakecraft::wild
