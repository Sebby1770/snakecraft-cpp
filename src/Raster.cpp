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
Color rgb(Vec3 c)
{
    auto channel = [](float n) { return Uint32(std::clamp(n, 0.f, 255.f)); };
    return channel(c.x) << 16 | channel(c.y) << 8 | channel(c.z);
}
Vec3 channels(Color c)
{
    return { float((c >> 16) & 255), float((c >> 8) & 255), float(c & 255) };
}
float square(float x)
{
    return x * x;
}
}

Raster::Raster(Canvas& canvas)
    : ambient_(GridWidth * GridHeight)
    , resolved_(Width * Height)
    , canvas_(canvas)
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
    sun_ = normalized({ -.62f, .86f - .46f * dusk, .34f });
    // Soft camera-side fill keeps faces readable while orbiting.
    key_ = normalized(up * .72f - side * .71f - aim * .52f);
    mist_ = channels(mix(mix(0xa4defa, 0xffaa9b, dusk), 0x494583, night));
    horizon = mix(mix(0xfff9d9, 0xffb57e, dusk), 0x8853a8, night);
    Color sky = mix(mix(0x318ee5, 0x746ac2, dusk), 0x101539, night);
    Color mid = mix(mix(0x7ce4f5, 0xfc92a3, dusk), 0x233778, night);
    const float skyline = Height * .5f + focus_ * aim.y / up.y;
    for (int y = 0; y < Height; ++y) {
        float high = clamp01((skyline - y) / (.44f * Height));
        auto c =
            high < .32f ? mix(horizon, mid, std::sqrt(high / .32f)) : mix(mid, sky, (high - .32f) / .68f);
        std::fill_n(pixels_.data() + y * Width, Width, rgba(c));
    }
    std::fill(depth_.begin(), depth_.end(), 0.f);
    std::fill(shade_.begin(), shade_.end(), 0);
    glows_.clear();
    lights_.clear();
}

void Raster::aurora(float seconds)
{
    // Two curtains of light rise at different speeds, fixed in world space.
    const float skyline = Height * .5f + focus_ * aim.y / up.y;
    if (darkness <= .32f || skyline < 1) return;
    const float strength = clamp01((darkness - .32f) * 2.16f);
    const float yaw = std::atan2(aim.x, -aim.z);
    for (int x = 0; x < Width; ++x) {
        float theta = yaw + std::atan((x - Width * .5f) * up.y / focus_);
        for (int k = 0; k < 2; ++k) {
            float t = theta * (k ? 5 : 7) + seconds * (k ? -.112f : .14f) + 1.82f * k;
            float ripple = std::sin(t) + .37f * std::sin(3 * t + seconds * .34f) + .09f * std::sin(7 * t);
            float low = skyline - focus_ * ((k ? .235f : .149f) + .046f * ripple);
            float length = focus_ * (.197f + .056f * std::cos(2 * t));
            float flame =
                .79f + .13f * std::sin(theta * 157 + seconds * .63f) + .08f * std::sin(theta * 269 - seconds);
            Color light = mix(k ? 0x5073ff : 0x2effbc, k ? 0xe348ff : 0x1e9fff,
                .5f + .48f * std::sin(theta * 5 + seconds * .23f));
            Vec3 core = channels(light);
            Vec3 tip = channels(k ? 0x582dce : 0x8259ff);
            float gain = strength * flame * (k ? .34f : .8f);
            for (int y = std::max(0, int(low - length)); y < std::min(Height, int(low + length * .19f));
                ++y) {
                float h = (low - y) / length;
                float weight = gain * square(clamp01(1 - std::max(h, -6 * h)));
                auto& pixel = pixels_[x + y * Width];
                auto hue = core + (tip - core) * clamp01(h * 1.85f);
                auto src = channels(pixel);
                pixel = rgba(rgb(src + (hue - src * .68f) * weight));
            }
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

Vec3 Raster::lightSurface(Color base, Vec3 n, Vec3 p, float emission, float depth, bool polished) const
{
    const float sky = .5f + .5f * n.y;
    float diffuse = clamp01(.07f + .93f * dot(n, sun_));
    float fire = 0;
    for (auto pos : lights_) {
        Vec3 d = pos - p;
        float f = clamp01(1 - dot(d, d) / 53.f);
        fire += f * f * (.44f + .37f * darkness);
    }

    // Cool hemispheric skylight, warm direct sun and local bounce from fires.
    const auto albedo = channels(base);
    Vec3 factor { .34f + .28f * sky + .62f * diffuse, .42f + .26f * sky + .48f * diffuse,
        .62f + .16f * sky + .28f * diffuse };
    factor.x *= (1 + .15f * dusk) * (1 - .71f * darkness);
    factor.y *= (1 - .15f * dusk) * (1 - .58f * darkness);
    factor.z *= (1 - .23f * dusk) * (1 - .31f * darkness);
    Vec3 shine { 3 + 4 * darkness, 4 + 7 * darkness, 9 + 14 * darkness };
    if (polished && emission < .98f) {
        // Smooth ellipsoids and the snake's curved spine take a broad key
        // highlight and a thin reflected edge, even in a moonlit portrait.
        Vec3 view = normalized(eye - p);
        float rim = square(1 - clamp01(dot(n, view)));
        float key = clamp01(dot(n, key_));
        float highlight = clamp01(dot(n, normalized(key_ + view)));
        float specular = square(square(square(highlight)));
        float fill = .45f + .55f * clamp01((emission - .3f) / .35f);
        Vec3 studio { .46f + .21f * sky + .6f * key, .49f + .19f * sky + .53f * key,
            .64f + .17f * sky + .3f * key };
        factor += (studio - factor) * (fill * (.89f - .44f * darkness * (1 - fill)));
        shine += Vec3 { 1, .95f, .74f } * (11 * specular + 35 * square(square(specular)));
        shine += Vec3 { .56f, .91f, 1 } * (rim * (7 + 66 * sky));
        fire *= .32f;
        emission *= .12f;
    }
    factor += Vec3 { 1, .49f, .09f } * fire;
    shine += Vec3 { 33, 13, 2 } * fire;
    Vec3 surface { albedo.x * factor.x, albedo.y * factor.y, albedo.z * factor.z };
    surface += shine;
    surface += (albedo - surface) * emission;
    float t = std::max(0.f, depth - 8);
    float haze = t / (t + 36.f - 10 * darkness);
    return surface + (mist_ - surface) * (haze * (1 - .87f * emission));
}

void Raster::face(Vec3 a, Vec3 b, Vec3 c, Color color, float emission)
{
    Vec3 n = cross(b - a, c - a);
    if (dot(n, eye - a) < 0) n = -n;
    auto p = (a + b + c) / 3;
    float distance = dot(p - eye, aim);
    if (distance < -4) return;
    polygon(a, b, c, rgb(lightSurface(color, normalized(n), p, emission, distance, false)));
}

void Raster::smoothFace(Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc, Color color, float emission)
{
    Vec3 u = camera(a), v = camera(b), w = camera(c);
    if (std::min({ u.z, v.z, w.z }) < Near) {
        face(a, b, c, color, emission);
        return;
    }
    shaded(screen(u), screen(v), screen(w), lightSurface(color, na, a, emission, u.z, true),
        lightSurface(color, nb, b, emission, v.z, true), lightSurface(color, nc, c, emission, w.z, true));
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

namespace {
// Both flat and smoothly lit geometry share the same coverage and reciprocal depth.
template <class Span> void scan(Vec3 a, Vec3 b, Vec3 c, Span draw)
{
    constexpr int Width = ScreenW, Height = ScreenH;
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
    auto half = [&](Vec3 v, Vec3 u, int first, int last) {
        if (first >= last || u.y <= v.y) return;
        auto slope = (u.x - v.x) / (u.y - v.y);
        for (int y = first; y < last; ++y) {
            float x1 = a.x + (y + .5f - a.y) * edge.x;
            float x2 = v.x + (y + .5f - v.y) * slope;
            int lo = std::max(0, int(std::ceil(std::min(x1, x2) - .5f)));
            int hi = std::min(Width, int(std::ceil(std::max(x1, x2) - .5f)));
            float z = a.z + (y + .5f - a.y) * edge.z;
            if (hi > lo) draw(y, lo, hi, z + (lo + .5f - x1) * dz, dz);
        }
    };
    int split = std::clamp(int(std::ceil(b.y - .5f)), start, end);
    half(a, b, start, split);
    half(b, c, split, end);
}

}

void Raster::triangle(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity)
{
    const auto pixel = rgba(color);
    scan(a, b, c, [&](int y, int lo, int hi, float z, float dz) {
        int row = y * Width;
        if (opacity == 255) {
            for (int x = lo; x < hi; ++x) {
                float d = z + (x - lo) * dz;
                if (d > depth_[row + x]) {
                    depth_[row + x] = d;
                    pixels_[row + x] = pixel;
                }
            }
        } else {
            for (int x = lo; x < hi; ++x) {
                int prev = shade_[row + x];
                if (opacity > prev && z + (x - lo) * dz >= depth_[row + x]) {
                    pixels_[row + x] =
                        rgba(mix(pixels_[row + x], color, float(opacity - prev) / (255 - prev)));
                    shade_[row + x] = Uint8(opacity);
                }
            }
        }
    });
}

void Raster::shaded(Vec3 a, Vec3 b, Vec3 c, Vec3 ca, Vec3 cb, Vec3 cc)
{
    Vec3 u = b - a, v = c - a;
    float det = u.x * v.y - u.y * v.x;
    if (std::abs(det) < .0001f) return;
    Vec3 dx = ((cb - ca) * v.y - (cc - ca) * u.y) / det;
    Vec3 dy = ((cc - ca) * u.x - (cb - ca) * v.x) / det;
    scan(a, b, c, [&](int y, int lo, int hi, float z, float dz) {
        int row = y * Width;
        Vec3 start = ca + dx * (lo + .5f - a.x) + dy * (y + .5f - a.y);
        for (int x = lo; x < hi; ++x) {
            float d = z + (x - lo) * dz;
            if (d > depth_[row + x]) {
                depth_[row + x] = d;
                pixels_[row + x] = 0xff000000 | rgb(start + dx * float(x - lo));
            }
        }
    });
}

void Raster::disc(Vec3 p, float rx, float rz, Color tint, int opacity)
{
    const auto& dirs = circle[12];
    rx *= 1.16f;
    rz *= 1.16f;
    Vec3 prev { };
    p.y = ground(p.x, p.z) + .09f;
    const Vec3 center = project(p);
    Vec3 last;
    for (int i = 0; i <= 12; ++i) {
        Vec3 v = { p.x + rx * dirs.x[i], 0, p.z + rz * dirs.z[i] };
        v.y = ground(v.x, v.z) + .09f;
        auto next = project(v);
        if (i && center.z > 0 && last.z > 0 && next.z > 0) {
            // Fade towards the edge of the footprint using the projected
            // barycentric coordinate of the center of this triangle fan.
            Vec3 a = next - last, b = center - last;
            float area = a.x * b.y - a.y * b.x;
            if (std::abs(area) > .001f) {
                float dx = -a.y / area, dy = a.x / area;
                scan(center, last, next, [&](int y, int lo, int hi, float z, float dz) {
                    float start = .5f - last.x;
                    for (int x = lo; x < hi; ++x) {
                        int idx = y * Width + x;
                        if (z + (x - lo) * dz < depth_[idx]) continue;
                        float fade = clamp01(2.05f * (dx * (start + x) + dy * (y + .5f - last.y)));
                        int alpha = std::min(255, int(opacity * 1.2f * fade * fade * (3 - 2 * fade)));
                        int old = shade_[idx];
                        if (alpha <= old) continue;
                        pixels_[idx] = rgba(mix(pixels_[idx], tint, float(alpha - old) / (255 - old)));
                        shade_[idx] = Uint8(alpha);
                    }
                });
            }
        } else if (i)
            polygon(p, prev, v, tint, opacity);
        last = next;
        prev = v;
    }
}

void Raster::orb(Vec3 p, Vec3 size, Color color, int sides, int rings, float emission, float yaw)
{
    float radius = std::max({ size.x, size.y, size.z });
    if (!visible(p, radius)) return;
    // Avoid sub-pixel tessellation on distant details.
    float depth = dot(p - eye, aim);
    if (depth > 0 && radius * focus_ < depth * 3.f) {
        sides = std::min(sides, 6);
        rings = std::min(rings, 3);
    }
    sides = std::clamp(sides, 3, MaxSides);
    auto& dirs = circle[sides];
    Vec3 vx = right(yaw), vz = forward(yaw);
    Vec3 axisX = vx * size.x, axisZ = vz * size.z;
    Vec3 normalX = vx * (size.y * size.z), normalZ = vz * (size.x * size.y);
    bool smooth = sides >= 10 && rings >= 5 && emission < .98f;
    struct Vertex {
        Vec3 point, screen, color;
    };
    Vertex last[MaxSides + 1];
    auto draw = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
        if (dot(cross(b.point - a.point, c.point - a.point), eye - a.point) <= 0) return;
        if (smooth && a.screen.z > 0 && b.screen.z > 0 && c.screen.z > 0)
            shaded(a.screen, b.screen, c.screen, a.color, b.color, c.color);
        else
            face(a.point, b.point, c.point, color, emission);
    };
    for (int j = 0; j <= rings; ++j) {
        float angle = Pi * (float(j) / rings - .5f);
        float rad = std::cos(angle);
        float sy = std::sin(angle);
        Vec3 axis = p + Up * (size.y * sy);
        Vertex prev, old;
        for (int i = 0; i <= sides; ++i) {
            Vertex v;
            float x = rad * dirs.x[i], z = rad * dirs.z[i];
            v.point = axis + axisX * x + axisZ * z;
            if (smooth) {
                v.screen = project(v.point);
                Vec3 n = normalized(normalX * x + normalZ * z + Up * (size.x * size.z * sy));
                v.color = lightSurface(color, n, v.point, emission, dot(v.point - eye, aim), true);
            }
            if (j && i) {
                if (j > 1) draw(old, last[i], v);
                if (j < rings) draw(old, v, prev);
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
    const bool base = ra > 0 && dot(axis, eye - a) < 0;
    const bool top = rb > 0 && dot(axis, eye - b) > 0;
    for (int i = 0; i <= sides; ++i) {
        auto delta = dirs.x[i] * x + dirs.z[i] * z;
        Vec3 v = a + ra * delta, u = b + rb * delta;
        if (i) {
            // Closed solids have consistent winding. Cull the hidden half and
            // the opposite cap before lighting, clipping and scan conversion.
            if (base) face(a, v, lo, color, emission);
            if (top) face(b, hi, u, color, emission);
            if (dot(cross(ra > 0 ? v - lo : u - hi, hi - lo), eye - lo) > 0) {
                if (ra > 0) face(lo, v, u, color, emission);
                if (rb > 0) face(lo, u, hi, color, emission);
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

namespace {
// Preserve straight edges. Colour breaks along both axes mark the stair
// steps on a diagonal contour, where a small coverage blend is useful.
Uint32 smoothStep(const Uint32* pixel)
{
    auto luma = [](Uint32 c) { return int(((c >> 8) & 255) * 2 + ((c >> 16) & 255) + (c & 255)); };
    const int center = luma(*pixel);
    const int top = luma(pixel[-ScreenW]) - center;
    const int bottom = luma(pixel[ScreenW]) - center;
    bool strongV = std::max(std::abs(top), std::abs(bottom)) >= 64;
    const int west = luma(pixel[-1]) - center;
    const int east = luma(pixel[1]) - center;
    bool strongH = std::max(std::abs(west), std::abs(east)) >= 64;
    bool up = std::abs(top) > std::abs(bottom);
    bool left = std::abs(west) > std::abs(east);
    bool same = ((up ? top : bottom) ^ (left ? west : east)) >= 0;
    Uint32 a = up ? pixel[-ScreenW] : pixel[ScreenW];
    Uint32 b = left ? pixel[-1] : pixel[1];
    auto avg = ((a ^ b) & 0xfefefefe) >> 1;
    avg += a & b;
    auto part = [](Uint32 p, Uint32 q, Uint32 mask) {
        return (((p & mask) * 5 + (q & mask) * 3) >> 3) & mask;
    };
    Uint32 blended = part(*pixel, avg, 0xff00ff) | part(*pixel, avg, 0x00ff00);
    return strongV && strongH && same ? blended : *pixel;
}
}

void Raster::resolve()
{
    // Use opposite pairs of reciprocal-depth samples. Planes give zero
    // curvature, while a nearby tree trunk meeting the ground occludes light.
    // Evaluate this low-frequency lighting at one third of frame resolution.
    for (int y = 0; y < GridHeight; ++y) {
        for (int x = 0; x < GridWidth; ++x) {
            int i = (3 * y + 1) * Width + 3 * x + 1;
            const float* z = &depth_[i];
            float center = *z, occlusion = 0;
            if (center > .025f && x > 6 && x < GridWidth - 7 && y > 6 && y < GridHeight - 7) {
                auto pair = [&](int offset, float weight) {
                    float a = (z[offset] - center) * weight, b = (z[-offset] - center) * weight;
                    float attenuation = clamp01(1 - .12f * std::max(std::abs(a), std::abs(b)));
                    return attenuation * clamp01(a + b - .085f);
                };
                float w = 1.f / (center * .011f + .001f);
                float contact =
                    pair(6, w) + pair(6 * Width, w) + pair(Width * 4 + 4, w) + pair(Width * 4 - 4, w);
                w *= .36f;
                float ambient =
                    pair(18, w) + pair(18 * Width, w) + pair(Width * 13 + 13, w) + pair(Width * 13 - 13, w);
                int margin = std::min({ x, y, GridWidth - 1 - x, GridHeight - 1 - y });
                float weight = clamp01((margin - 6) * .15f) * clamp01((center - .025f) * 36);
                occlusion = (contact * .052f + ambient * .048f) * weight;
            }
            float d2 =
                square((x - GridWidth * .5f) / GridWidth) + square((y - GridHeight * .5f) / GridHeight);
            float vignette = d2 * d2 * .66f;
            auto rgb = channels(pixels_[i]);
            float energy = std::max(0.f, (rgb.x + rgb.y - 419.f) * .39f);
            ambient_[y * GridWidth + x] = { 1.023f - occlusion - vignette, energy };
        }
    }
    // Filter the light grid independently of fine surface geometry.
    std::array<float, Width> values, blooms;
    std::array<LightSample, GridWidth + 2> row;
    for (int y = 0; y < Height; ++y) {
        int gy = y / 3;
        int next = std::clamp(gy + y % 3 - 1, 0, GridHeight - 1);
        int above = std::max(0, gy - 2), below = std::min(GridHeight - 1, gy + 2);
        for (int x = 0; x < GridWidth; ++x) {
            auto a = ambient_[gy * GridWidth + x];
            auto b = ambient_[next * GridWidth + x];
            auto c = ambient_[above * GridWidth + x];
            auto d = ambient_[below * GridWidth + x];
            row[x + 1] = { (5 * a.intensity + 3 * b.intensity + c.intensity + d.intensity) * .1f,
                (a.bloom + b.bloom + c.bloom + d.bloom) * .25f };
        }
        row[0] = row[1];
        row[GridWidth + 1] = row[GridWidth];
        for (int x = 0; x < GridWidth; ++x) {
            auto left = row[x], center = row[x + 1], right = row[x + 2];
            auto mix = [&](LightSample& a, LightSample& b, LightSample& c, int k) {
                values[3 * x + k] = (2 * a.intensity + 5 * b.intensity + c.intensity) * .125f;
                blooms[3 * x + k] = (2 * a.bloom + 3 * b.bloom + c.bloom) * .1f;
            };
            mix(left, center, right, 0);
            mix(right, center, left, 2);
            values[3 * x + 1] = (left.intensity + 6 * center.intensity + right.intensity) * .125f;
            blooms[3 * x + 1] = (left.bloom + 4 * center.bloom + right.bloom) * .1f;
        }
        int offset = y * Width;
        auto* src = pixels_.data() + offset;
        auto* dst = resolved_.data() + offset;
        auto grade = [&](Uint32 pixel, int x) {
            return 0xff000000 | rgb(channels(pixel) * values[x] + Vec3 { 1, .81f, .55f } * blooms[x]);
        };
        if (y == 0 || y == Height - 1) {
            for (int x = 0; x < Width; ++x)
                dst[x] = grade(src[x], x);
            continue;
        }
        dst[0] = grade(src[0], 0);
        dst[Width - 1] = grade(src[Width - 1], Width - 1);
        for (int x = 1; x < Width - 1; ++x)
            dst[x] = grade(smoothStep(src + x), x);
    }
}

void Raster::finish()
{
    resolve();
    if (SDL_UpdateTexture(frame_.get(), nullptr, resolved_.data(), Width * sizeof(Uint32)) != 0)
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
