#include "Raster.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace snakecraft::wild {
namespace {
constexpr float Near = .24f;
constexpr int MaxSides = 32;
struct Angles {
    std::array<float, MaxSides + 1> x { }, z { };
    explicit Angles(int n = 1)
    {
        for (int i = 0; i <= n; ++i) {
            x[i] = std::cos(2 * Pi * i / n);
            z[i] = std::sin(2 * Pi * i / n);
        }
    }
};
const auto circle = [] {
    std::array<Angles, MaxSides + 1> tables;
    for (int n = 1; n <= MaxSides; ++n)
        tables[n] = Angles(n);
    return tables;
}();
Color rgb(float r, float g, float b)
{
    auto channel = [](float n) { return Uint32(std::clamp(n, 0.f, 255.f)); };
    return channel(r) << 16 | channel(g) << 8 | channel(b);
}
}

Raster::Raster(Canvas& canvas)
    : canvas_(canvas)
    , frame_(canvas.streaming(Width, Height))
    , pixels_(Width * Height)
    , depth_(Width * Height)
    , shade_(Width * Height)
{
}

void Raster::begin(Vec3 from, Vec3 look, float fov, float night, float sunfall)
{
    eye = from;
    aim = normalized(look - from);
    side = normalized(cross(aim, Up));
    up = cross(side, aim);
    focus_ = Height * .5f / std::tan(fov * Pi / 360.f);
    darkness = night;
    dusk = sunfall;
    sun_ = normalized({ -.62f, .86f - .52f * dusk, .34f });
    horizon = mix(mix(0xfff8cd, 0xffbd91, dusk), 0xb568b8, night);
    Color sky = mix(mix(0x40bceb, 0xb58bc5, dusk), 0x171049, night);
    const float skyline = Height * .5f + focus_ * aim.y / up.y;
    for (int y = 0; y < Height; ++y) {
        float high = clamp01((skyline - y) / (.37f * Height));
        auto c = mix(horizon, sky, std::sqrt(high));
        std::fill_n(pixels_.data() + y * Width, Width, rgba(c));
    }
    std::fill(depth_.begin(), depth_.end(), 0.f);
    std::fill(shade_.begin(), shade_.end(), 0);
    glows_.clear();
    lights_.clear();
}

void Raster::aurora(float seconds)
{
    // Each column samples a curtain at a fixed compass bearing. It drifts
    // gently with time but stays anchored as the camera pans or zooms.
    float skyline = Height * .5f + focus_ * aim.y / up.y;
    if (darkness <= .32f || skyline < 1) return;
    float strength = clamp01((darkness - .32f) * 2.16f);
    float yaw = std::atan2(aim.x, -aim.z);
    for (int x = 0; x < Width; ++x) {
        float theta = yaw + std::atan((x - Width * .5f) * up.y / focus_);
        float phase = theta * 6.f + .2f * seconds;
        float ripple = std::sin(phase) + .43f * std::sin(3 * phase + seconds * .38f);
        float low = skyline - focus_ * (.182f + .052f * ripple);
        float high = low - focus_ * (.23f + .043f * std::cos(phase * 1.86f));
        float flame = .81f + .11f * std::sin(theta * 157 + seconds * .8f)
            + .08f * std::sin(theta * 269 - 1.2f * seconds);
        Color light = mix(0x30f4c4, 0x73a8ff, .5f + .48f * std::sin(theta * 5 + seconds * .25f));
        float inv = 1.f / (low - high);
        for (int y = std::max(0, int(high)); y < std::min(Height, int(low) + 44); ++y) {
            float t = (low - y) * inv;
            float weight = t < 0 ? clamp01(1 + t * 5.f) : (1.f - t);
            if (weight <= 0) continue;
            Color hue = mix(light, 0xab4bff, clamp01(t * 1.5f));
            auto& pixel = pixels_[x + y * Width];
            pixel = rgba(mix(pixel, hue, weight * weight * strength * flame * .72f));
        }
    }
}

Vec3 Raster::camera(Vec3 p) const
{
    Vec3 v = p - eye;
    return { dot(v, side), dot(v, up), dot(v, aim) };
}

Vec3 Raster::screen(Vec3 v) const
{
    float inv = 1.f / v.z;
    return { Width * .5f + v.x * focus_ * inv, Height * .5f - v.y * focus_ * inv, inv };
}

Vec3 Raster::project(Vec3 p) const
{
    auto v = camera(p);
    return v.z >= Near ? screen(v) : Vec3 { -1, -1, -1 };
}

bool Raster::visible(Vec3 p, float radius) const
{
    auto v = camera(p);
    return v.z + radius > Near && std::abs(v.x) < v.z * Width * .5f / focus_ + 1.6f * radius
        && std::abs(v.y) < v.z * Height * .5f / focus_ + 1.3f * radius;
}

Color Raster::lightSurface(Color base, Vec3 n, Vec3 p, float glow, float depth) const
{
    float diffuse = std::max(0.f, dot(n, sun_));
    float sky = .5f + .5f * n.y;
    float lit = (.43f + .24f * sky + .54f * diffuse) * (1 - .68f * darkness);
    float fire = 0;
    for (auto pos : lights_) {
        Vec3 d = p - pos;
        float f = clamp01(1 - dot(d, d) / 53.f);
        fire += f * f * (.46f + .37f * darkness);
    }
    float r = lit * (.96f + .15f * diffuse + .16f * dusk) + fire;
    float g = lit * (1.f - .18f * dusk) + fire * .49f;
    float b = lit * (1.f - .11f * diffuse - .28f * dusk) + .055f + .23f * darkness + fire * .1f;
    Color surface = rgb((base >> 16) * (r + (1 - r) * glow) + 39 * fire,
        ((base >> 8) & 255) * (g + (1 - g) * glow) + 13 * fire,
        (base & 255) * (b + (1 - b) * glow) + 11 * darkness);
    float t = std::max(0.f, depth - 8);
    float haze = t / (t + 39.f - 14 * darkness);
    Color mist = mix(mix(0x9cdded, 0xffbca3, dusk), 0x303862, darkness);
    return mix(surface, mist, haze * (1 - .5f * glow));
}

void Raster::face(Vec3 a, Vec3 b, Vec3 c, Color color, float emission)
{
    Vec3 n = cross(b - a, c - a);
    if (dot(n, eye - a) < 0) n = -n;
    auto p = (a + b + c) / 3;
    float distance = dot(p - eye, aim);
    if (distance < -4) return;
    polygon(a, b, c, lightSurface(color, normalized(n), p, emission, distance));
}

// Clip against the near plane before dividing by z. The other four planes
// are handled by the clamped scanline ranges in triangle().
void Raster::polygon(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity)
{
    Vec3 v[] = { camera(a), camera(b), camera(c) };
    if (v[0].z >= Near && v[1].z >= Near && v[2].z >= Near) {
        triangle(screen(v[0]), screen(v[1]), screen(v[2]), color, opacity);
        return;
    }
    Vec3 cut[4];
    int count = 0;
    Vec3 last = v[2];
    for (auto p : v) {
        if ((last.z < Near) != (p.z < Near)) {
            auto t = (Near - last.z) / (p.z - last.z);
            cut[count++] = screen(last + (p - last) * t);
        }
        if (p.z >= Near) cut[count++] = screen(p);
        last = p;
    }
    for (int i = 2; i < count; ++i)
        triangle(cut[0], cut[i - 1], cut[i], color, opacity);
}

void Raster::triangle(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity)
{
    if (std::max({ a.x, b.x, c.x }) < 0 || std::min({ a.x, b.x, c.x }) >= Width) return;
    if (a.y > b.y) std::swap(a, b);
    if (a.y > c.y) std::swap(a, c);
    if (b.y > c.y) std::swap(b, c);
    if (c.y <= 0 || a.y >= Height || c.y - a.y < .0001f) return;
    int start = std::max(0, int(std::ceil(a.y - .5f)));
    int end = std::min(Height, int(std::ceil(c.y - .5f)));
    if (start >= end) return;
    const Vec3 edge = (c - a) / (c.y - a.y);
    const float w = b.x - a.x - (b.y - a.y) * edge.x;
    if (std::abs(w) < .0001f) return;
    const float dz = (b.z - a.z - (b.y - a.y) * edge.z) / w;
    const auto pixel = rgba(color);
    auto half = [&](Vec3 v, Vec3 u, int first, int last) {
        if (first >= last || u.y <= v.y) return;
        auto slope = (u.x - v.x) / (u.y - v.y);
        for (int y = first; y < last; ++y) {
            float x1 = a.x + (y + .5f - a.y) * edge.x;
            float x2 = v.x + (y + .5f - v.y) * slope;
            int lo = std::max(0, int(std::ceil(std::min(x1, x2) - .5f)));
            int hi = std::min(Width, int(std::ceil(std::max(x1, x2) - .5f)));
            float z = a.z + (y + .5f - a.y) * edge.z;
            auto row = y * Width;
            if (opacity == 255) {
                for (int x = lo; x < hi; ++x) {
                    float d = z + (x + .5f - x1) * dz;
                    if (d > depth_[row + x]) {
                        depth_[row + x] = d;
                        pixels_[row + x] = pixel;
                    }
                }
            } else {
                for (int x = lo; x < hi; ++x) {
                    // Overlapping contact shadows form one continuous silhouette.
                    int prev = shade_[row + x];
                    if (opacity > prev && z + (x + .5f - x1) * dz >= depth_[row + x]) {
                        pixels_[row + x] =
                            rgba(mix(pixels_[row + x], color, float(opacity - prev) / (255 - prev)));
                        shade_[row + x] = Uint8(opacity);
                    }
                }
            }
        }
    };
    int split = std::clamp(int(std::ceil(b.y - .5f)), start, end);
    half(a, b, start, split);
    half(b, c, split, end);
}

void Raster::disc(Vec3 p, float rx, float rz, Color tint, int opacity)
{
    const auto& dirs = circle[12];
    Vec3 prev { };
    p.y = ground(p.x, p.z) + .09f;
    for (int i = 0; i <= 12; ++i) {
        Vec3 v = { p.x + rx * dirs.x[i], 0, p.z + rz * dirs.z[i] };
        v.y = ground(v.x, v.z) + .09f;
        if (i) polygon(p, prev, v, tint, opacity);
        prev = v;
    }
}

void Raster::orb(Vec3 p, Vec3 size, Color color, int sides, int rings, float emission, float yaw)
{
    if (!visible(p, std::max({ size.x, size.y, size.z }))) return;
    sides = std::clamp(sides, 3, MaxSides);
    auto& dirs = circle[sides];
    Vec3 vx = right(yaw) * size.x, vz = forward(yaw) * size.z;
    Vec3 last[MaxSides + 1];
    for (int j = 0; j <= rings; ++j) {
        float angle = Pi * (float(j) / rings - .5f);
        float rad = std::cos(angle);
        Vec3 axis = p + Up * (size.y * std::sin(angle)), prev { }, old { };
        for (int i = 0; i <= sides; ++i) {
            Vec3 v = axis + rad * (vx * dirs.x[i] + vz * dirs.z[i]);
            if (j && i) {
                if (j > 1) face(old, last[i], v, color, emission);
                if (j < rings) face(old, v, prev, color, emission);
            }
            if (j) old = last[i];
            prev = last[i] = v;
        }
    }
}

void Raster::pole(Vec3 a, Vec3 b, float ra, float rb, Color color, int sides, float emission)
{
    sides = std::clamp(sides, 3, MaxSides);
    auto& dirs = circle[sides];
    Vec3 axis = normalized(b - a);
    Vec3 x = normalized(cross(axis, std::abs(axis.y) > .9f ? Vec3 { 0, 0, 1 } : Up));
    Vec3 z = cross(axis, x), lo { }, hi { };
    for (int i = 0; i <= sides; ++i) {
        auto delta = dirs.x[i] * x + dirs.z[i] * z;
        Vec3 v = a + ra * delta, u = b + rb * delta;
        if (i) {
            if (ra > 0) {
                face(lo, v, u, color, emission);
                face(a, lo, v, color, emission);
            }
            if (rb > 0) {
                face(lo, u, hi, color, emission);
                face(b, u, hi, color, emission);
            }
        }
        lo = v;
        hi = u;
    }
}

void Raster::sparkle(Vec3 p, Color color, float radius, int brightness, bool star)
{
    glows_.push_back({ p, color, radius, brightness, star });
}

void Raster::finish()
{
    if (SDL_UpdateTexture(frame_.get(), nullptr, pixels_.data(), Width * sizeof(Uint32)) != 0)
        throw std::runtime_error(SDL_GetError());
    canvas_.blit(frame_.get(), { 0, 0, ScreenW, ScreenH });
    for (const auto& s : glows_) {
        auto pos = project(s.p);
        if (pos.z <= 0 || pos.x < 0 || pos.y < 0 || pos.x >= Width || pos.y >= Height) continue;
        if (depth_[int(pos.y) * Width + int(pos.x)] > pos.z * (1 + 1.3f * pos.z)) continue;
        int size = std::clamp(int(s.radius * pos.z * focus_), 2, 320);
        canvas_.glow(int(pos.x), int(pos.y), size, s.color, s.brightness);
        if (s.star) canvas_.sparkle(int(pos.x), int(pos.y), std::max(2, size / 5), s.color);
    }
}
} // namespace snakecraft::wild
