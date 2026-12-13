#pragma once

#include "Graphics.hpp"
#include "Terrain.hpp"
#include <vector>

namespace snakecraft::wild {

constexpr Vec3 Up { 0, 1, 0 };
inline Vec3 right(float yaw)
{
    return { std::cos(yaw), 0, std::sin(yaw) };
}
inline float clamp01(float f)
{
    return std::clamp(f, 0.f, 1.f);
}

// Perspective rasterizer. Keeps the same SDL display, offline screenshots and
// compositing path on machines with or without hardware acceleration.
class Raster {
public:
    explicit Raster(Canvas& canvas);
    void begin(Vec3 from, Vec3 look, float fov, float night, float sunfall);
    void aurora(float seconds);
    void finish();
    void light(Vec3 p) { lights_.push_back(p); }
    bool visible(Vec3 at, float radius) const;
    Vec3 project(Vec3 p) const;
    void sparkle(Vec3 p, Color color, float radius, int brightness, bool star = false);
    void face(Vec3 a, Vec3 b, Vec3 c, Color color, float emission = 0);
    void disc(Vec3 p, float rx, float rz, Color tint, int opacity);
    void orb(Vec3 p, Vec3 size, Color color, int sides = 8, int rings = 5, float emission = 0, float yaw = 0);
    void pole(Vec3 a, Vec3 b, float ra, float rb, Color color, int sides = 7, float emission = 0);

    Vec3 eye, aim, side, up;
    float darkness = 0, dusk = 0;
    Color horizon = 0;

private:
    static constexpr int Width = ScreenW, Height = ScreenH;
    struct Halo {
        Vec3 p;
        Color color;
        float radius;
        int brightness;
        bool star;
    };
    Vec3 camera(Vec3 p) const;
    Vec3 screen(Vec3 p) const;
    Color lightSurface(Color base, Vec3 normal, Vec3 center, float emission, float depth) const;
    void polygon(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity = 255);
    void triangle(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity);
    Canvas& canvas_;
    Texture frame_;
    float focus_ = 0;
    Vec3 sun_;
    std::vector<Uint32> pixels_;
    std::vector<float> depth_;
    std::vector<Uint8> shade_;
    std::vector<Halo> glows_;
    std::vector<Vec3> lights_;
};

} // namespace snakecraft::wild
