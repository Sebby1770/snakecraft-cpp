#include "sim/Jungle.hpp"

#include <algorithm>
#include <cmath>

namespace snakecraft {
namespace {

float fade(float t)
{
    return t * t * (3.f - 2.f * t);
}

float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

} // namespace

Jungle::Jungle(unsigned seed)
    : seed_(seed == 0 ? 1u : seed)
{
}

float Jungle::hash(int ix, int iz, float salt) const
{
    std::uint32_t n = static_cast<std::uint32_t>(seed_) * 374761393u;
    n ^= static_cast<std::uint32_t>(ix) * 668265263u;
    n ^= static_cast<std::uint32_t>(iz) * 2147483647u;
    n ^= static_cast<std::uint32_t>(salt * 1000.f) * 1274126177u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return static_cast<float>(n & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFF);
}

float Jungle::noise(float x, float z, float salt) const
{
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const float tx = fade(x - fx);
    const float tz = fade(z - fz);
    const int ix = static_cast<int>(fx);
    const int iz = static_cast<int>(fz);
    const float a = lerp(hash(ix, iz, salt), hash(ix + 1, iz, salt), tx);
    const float b = lerp(hash(ix, iz + 1, salt), hash(ix + 1, iz + 1, salt), tx);
    return lerp(a, b, tz);
}

bool Jungle::inRiver(float x, float z) const
{
    return std::fabs(x) < 36.f && std::fabs(z - kRiverZ) < kRiverHalfWidth;
}

bool Jungle::onVine(float x, float z) const
{
    return std::fabs(x - 14.f) < 0.55f && z > -10.f && z < -2.f;
}

Vec2 Jungle::thorn(int index) const
{
    const Vec2 spots[3] = {
        { -12.f, 6.f },
        { 8.f, -16.f },
        { -18.f, 22.f },
    };
    return spots[std::clamp(index, 0, 2)];
}

bool Jungle::inThorns(float x, float z) const
{
    for (int i = 0; i < thornCount(); ++i) {
        const Vec2 t = thorn(i);
        const float dx = x - t.x;
        const float dz = z - t.z;
        if (dx * dx + dz * dz < 1.1f * 1.1f) {
            return true;
        }
    }
    return false;
}

float Jungle::moisture(float x, float z) const
{
    const float broad = noise(x * 0.045f, z * 0.045f, 2.5f);
    const float detail = noise(x * 0.11f, z * 0.11f, 8.5f);
    float value = broad * 0.75f + detail * 0.25f;
    if (inRiver(x, z)) {
        value = std::min(1.f, value + 0.45f);
    }
    return std::clamp(value, 0.f, 1.f);
}

float Jungle::height(float x, float z) const
{
    const float n = noise(x * 0.07f, z * 0.07f, 1.f) * 0.65f
        + noise(x * 0.16f, z * 0.16f, 4.f) * 0.25f
        + noise(x * 0.37f, z * 0.37f, 9.f) * 0.10f;
    if (inRiver(x, z)) {
        const float edge = std::fabs(z - kRiverZ) / kRiverHalfWidth;
        return 0.02f + edge * edge * 0.12f;
    }
    const float nestDx = x - nest_.x;
    const float nestDz = z - nest_.z;
    const float nestD = std::sqrt(nestDx * nestDx + nestDz * nestDz);
    float h = 0.18f + n * 2.4f;
    if (nestD < 4.5f) {
        const float t = nestD / 4.5f;
        h = h * t + 0.16f * (1.f - t);
    }
    return h;
}

} // namespace snakecraft
