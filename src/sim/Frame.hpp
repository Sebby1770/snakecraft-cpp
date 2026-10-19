#pragma once

#include <cmath>

namespace snakecraft {

// Right-handed, Y up. Yaw 0 looks along -Z. Positive yaw turns toward +X.
// forward = (sin(yaw), 0, -cos(yaw)). Camera, body, and hit volumes all use this.

struct Vec3 {
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
};

inline Vec3 forwardFromYaw(float yaw)
{
    return Vec3 { std::sin(yaw), 0.f, -std::cos(yaw) };
}

inline float len2(float x, float z)
{
    return std::sqrt(x * x + z * z);
}

} // namespace snakecraft
