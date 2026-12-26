#pragma once

#include <algorithm>
#include <cmath>

namespace snakecraft::wild {

constexpr float Radius = 38.f;
constexpr float Pi = 3.14159265f;

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3& operator+=(Vec3 v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }
    Vec3& operator-=(Vec3 v)
    {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }
    Vec3& operator*=(float f)
    {
        x *= f;
        y *= f;
        z *= f;
        return *this;
    }
    Vec3 operator-() const { return { -x, -y, -z }; }
    friend constexpr Vec3 operator+(Vec3 a, Vec3 b) { return a += b; }
    friend Vec3 operator-(Vec3 a, Vec3 b) { return a -= b; }
    friend Vec3 operator*(Vec3 a, float f) { return a *= f; }
    friend Vec3 operator*(float f, Vec3 a) { return a *= f; }
    friend Vec3 operator/(Vec3 a, float f) { return a * (1.f / f); }
    friend bool operator==(const Vec3&, const Vec3&) = default;
};
inline float dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec3 cross(Vec3 a, Vec3 b)
{
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
inline float length(Vec3 v)
{
    return std::sqrt(dot(v, v));
}
inline float distance(Vec3 a, Vec3 b)
{
    return length(a - b);
}
inline Vec3 normalized(Vec3 v)
{
    float n = length(v);
    return n > 1.e-6f ? v / n : Vec3 { };
}
inline Vec3 forward(float yaw)
{
    return { std::sin(yaw), 0, -std::cos(yaw) };
}

// The simulation and renderer use the same rolling terrain, fading to a sloping beach.
inline float ground(float x, float z)
{
    const float r = std::sqrt(x * x + z * z);
    float hills = .74f * std::sin(.19f * x + .12f * z) + .48f * std::sin(.35f * z - .08f * x)
        + .22f * std::cos(.45f * x + .28f * z) + .11f * std::sin(.67f * x - .5f * z);
    float inland = std::clamp((Radius - r) / 6.f, 0.f, 1.f);
    return .06f + inland * (1.14f + hills * (.28f + .56f * std::clamp(r / 24.f, 0.f, 1.f)))
        - .46f * std::max(0.f, r - Radius);
}

} // namespace snakecraft::wild
