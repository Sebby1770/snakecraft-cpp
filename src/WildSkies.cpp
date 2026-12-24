#include "WildSkies.hpp"
#include "RangeLand.hpp"

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 };
constexpr Vec3 South { 0, 0, 1 };

float fraction(float x)
{
    return x - std::floor(x);
}

// These gardens hang above the ridgelines. Their streams disperse into
// droplets above the tree canopy, leaving the ground routes unobstructed.
void skyGarden(Raster& r, Vec3 anchor, int region, float t, float size)
{
    auto p = nearRange(anchor, r.eye);
    float distance = length(p - r.eye);
    if (distance >= 840 || !r.visible(p, size * 66)) return;
    size *= clamp01((840 - distance) / 220);
    p += Up * (2.6f * std::sin(.33f * t + region));
    auto at = [&](float x, float y, float z) { return p + (x * East + y * Up + z * South) * size; };
    auto stone = [&](Vec3 a, Vec3 b, float wa, float wb, Color c) {
        r.pole(a, b, wa * size, wb * size, c, 7, .12f);
    };
    Color leaf = region == 0 ? 0xf44592 : RegionColor[region];
    Color grass = region == 0 ? 0x5ec249 : mix(leaf, 0x0b7d5b, .56f);
    bool close = distance < 390 * size;
    Vec3 base = at(0, -15, 0);
    stone(base, p, 9, 30, 0x463361);
    stone(base, at(-3, -34, 2), 9, 0, 0x2c2545);
    for (int n = 0; n < 9; ++n) {
        Vec3 v = forward(n * 2 * Pi / 9 + region);
        Vec3 a = p + v * (size * 20);
        Vec3 b = a - (v * 6 + Up * (13 + n % 4 * 5)) * size;
        stone(a, b, 11, 0, n % 2 ? 0x5b4779 : 0x3e3668);
        r.orb(a, Vec3 { 12, 5, 12 } * size, n % 2 ? grass : mix(grass, 0xf5dd79, .32f), 7, 3, .4f);
        if (n % 3 == 0) {
            auto end = b - Up * size * 4;
            r.orb(end, Vec3 { 1.2f, 3, 1.2f } * size, leaf, 5, 3, .94f);
            r.sparkle(end, leaf, size * 5, 162);
        }
    }
    r.orb(p, Vec3 { 29, 6, 29 } * size, grass, 9, 4, .4f);
    // A swept crown like a windswept mountain cedar. The fine tips hang
    // below each branch and carry small moving lanterns after sunset.
    auto trunk = at(-6, 17, 0);
    stone(p, trunk, 5, 2.8f, 0x522547);
    auto kink = at(1, 28, 2);
    stone(trunk, kink, 3, 1.8f, 0x4d2648);
    stone(kink, at(-4, 39, 1), 2, 1, 0x4d2648);
    for (int i = 0; i < 9; ++i) {
        auto v = forward(i * 2.4f + region);
        auto c = at(-3, 21 + i * 2.55f, 0) + v * size * (20 - i * 2.36f);
        auto joint = c - (v * 7 + Up * 6) * size;
        stone(i < 4 ? trunk : kink, joint, 1.9f, 1.17f, 0x522547);
        stone(joint, c, 1.21f, .57f, 0x522547);
        auto peach = region == 0 ? 0xffd690 : Ivory;
        Color hue = mix(leaf, peach, i * .071f);
        auto crown = c + Up * size * 7;
        Vec3 last;
        for (int j = 0; j <= 14; ++j) {
            int n = j % 14;
            auto dir = forward(n * Pi / 7 + i);
            auto rim = c + (dir * (n % 2 ? 13 : 17) - Up * (n % 2 ? 0.f : 2.6f)) * size;
            if (j) {
                r.tintedFace(last, rim, crown, hue, hue, mix(hue, Ivory, .51f), .55f);
                r.face(last, rim, c - Up * size * 4, mix(0x45114b, leaf, .5f), .33f);
            }
            if (close && n % 2 == 0 && j) {
                auto knot = rim + dir * size - Up * size * (4 + n % 4);
                knot += v * (size * .67f * std::sin(t * 1.7f + n + i));
                stone(rim, knot, .27f, .11f, Gold);
                r.orb(knot, Vec3 { .85f, 1.67f, .85f } * size, Ivory, 5, 3, .92f);
                r.sparkle(knot, peach, 2.6f * size, int(83 + 117 * r.darkness));
            }
            last = rim;
        }
    }
    // The falling strands accelerate, then dissolve into sparkling mist.
    for (int j = 0; j < 3; ++j) {
        auto v = forward(region + 1.5f + j * 2.1f);
        auto start = p + (v * 29 + Up * 1.9f) * size;
        auto side = cross(v, Up);
        auto stream = [&](float u) {
            return start + (v * (8 * u) + side * (u * std::sin(7 * u + t)) - Up * (62 * u * u)) * size;
        };
        Color foam = region == 4 ? 0xffb232 : 0x8ffaff;
        for (int i = 0; i < 7; ++i) {
            float u = i / 7.f;
            auto a = stream(u), b = stream(u + 1 / 7.f);
            auto left = side * (size * 4.7f * (7 - i) / 7);
            auto right = side * (size * 4.7f * (6 - i) / 7);
            auto hue = region == 4 ? 0xff411f : 0x1e9bd5;
            for (float sign : { -1.f, 1.f }) {
                auto m = a + left * sign, n = b + right * sign;
                r.tintedFace(m, n, a, foam, foam, hue, .81f);
                if (i < 6) r.tintedFace(n, a, b, foam, hue, hue, .81f);
            }
            r.pole(a, b, size * 1.43f * (7 - i) / 7, size * 1.43f * (6 - i) / 7, foam, 5, .89f);
        }
        for (int i = 0; i < 11; ++i) {
            auto u = fraction(t * .32f + i * .381f);
            auto c = stream(u) + side * (size * (i % 3 - 1) * (2 + u));
            r.sparkle(c, foam, 3.3f * size, int(169 * (1 - u * u)));
            if (close) r.pole(c, c + Up * size * (1 + u * 3), size * .33f, size * .11f, Ivory, 4, .94f);
        }
    }
    for (int j = 0; j < 3; ++j) {
        auto v = forward(region + j * 2.1f + .06f * t);
        auto moon = p + (v * (40 + j * 6) - Up * (j * 12.f - 2)) * size;
        stone(moon, moon - Up * size * 11, 6, 0, 0x544775);
        r.orb(moon, Vec3 { 6, 2.5f, 6 } * size, grass, 6, 3, .32f);
        auto root = moon + Up * size * 1.5f;
        auto spire = root + Up * size * (6 + j * 2);
        stone(root, spire, 2.17f, 1.36f, 0x704c72);
        r.pole(spire, spire + Up * size * 4, size * 3.37f, 0, leaf, 6, .41f);
        r.orb(spire + Up * size * 4, Vec3 { .89f, 1.59f, .89f } * size, Gold, 5, 3, .9f);
    }
}

void meteors(Raster& r, float t, float strength)
{
    for (int i = 0; i < 11; ++i) {
        float phase = fraction(t * .082f + i * .618f);
        if (phase > .26f) continue;
        float u = phase / .26f, a = i * 2.4f;
        auto p = r.eye + forward(a) * 495 + right(a) * (240 * (u - .5f)) + Up * (162 - 126 * u);
        Vec3 trail = Up * 47 - right(a) * 90;
        if (!r.visible(p, 103)) continue;
        float shine = std::sin(Pi * u) * strength;
        r.sparkle(p, 0xe7ffff, 5.8f, int(209 * shine));
        for (int n = 0; n < 53; ++n) {
            float age = n / 53.f;
            r.sparkle(
                p + trail * age, n % 3 == 0 ? 0xc5d5ff : 0x8deeff, 2.54f - age, int(169 * shine * (1 - age)));
        }
    }
}

// Use a world-space lattice, independent of camera turns and split-screen
// rendering order. Each sample wraps into the nearest copy of a 48 m cell.
void air(Raster& r, Vec3 observer, float t)
{
    constexpr float pitch = 48;
    constexpr int count = 860;
    unsigned key = 518615;
    auto unit = [&] {
        key = 1664525u * key + 1013904223u;
        return (key >> 8) / 16777216.f;
    };
    auto offset = [](float d) { return wrapAxis(d + pitch * .5f, pitch) - pitch * .5f; };
    int region = regionAt(observer);
    bool snow = region == 2;
    bool embers = region == 4 || region == 5 || region == 7 || region == 10;
    bool petal = region == 0 || region == 11;
    constexpr Color hues[] { 0xff88ba, 0xffd236, 0xffffff, 0x86ffff, 0xff710c, 0xff96fc, 0xffb33a, 0xffef54,
        0xffc959, 0xffe5fe, 0x5cffff, 0xffcea0 };
    static_assert(std::size(hues) == RegionCount);
    for (int i = 0; i < (snow ? count : count / 2); ++i) {
        float x = pitch * unit(), y = pitch * unit(), z = pitch * unit();
        float a = t * (1.2f + unit() * .78f) + z;
        float sway = std::sin(a);
        Vec3 delta { offset(x - r.eye.x + t * .87f + 1.5f * sway),
            offset(y - r.eye.y
                + (embers ? 1.35f
                          : snow ? -1.65f
                                 : -.82f)
                    * t
                + .39f * std::cos(a)),
            offset(z - r.eye.z + std::cos(.82f * a)) };
        if (dot(delta, r.aim) < 3.4f) continue;
        Vec3 p = r.eye + delta;
        if (!r.visible(p, .2f)) continue;
        float d = length(delta);
        float gain = clamp01((d - 4) / 6) * clamp01((24 - d) * .2f);
        if (gain <= .02f) continue;
        Color c = mix(hues[region], Ivory, .43f + .41f * std::sin(a * .8f));
        if (embers || r.darkness > .46f || region == 1 || region == 3)
            r.sparkle(p, hues[region], .18f * gain, int(gain * (110 + 65 * sway)));
        float size = gain * (petal ? .105f : snow ? .048f : .052f);
        Vec3 axis = r.side * std::cos(a) + r.up * sway;
        Vec3 tip = axis * size;
        Vec3 mid = cross(r.aim, axis) * (size * (.54f + .34f * std::cos(2.2f * a)));
        r.face(p - tip, p + tip, p - mid, c, .92f);
        r.face(p + tip, p - tip, p + mid, hues[region], .86f);
    }
}
}

void wildSkies(Raster& r, Vec3 observer, float t, float night, float dusk, bool motion)
{
    if (!motion) t = 0;
    if (night > .32f) r.aurora(t);
    if (motion && night + dusk * .47f > .1f) meteors(r, t, clamp01(night + dusk * .47f));
    for (int n = 0; n < RegionCount; ++n) {
        auto p = cityAt(n);
        skyGarden(r, p + Vec3 { -188, n == 0 ? 86.f : 116.f, -302 }, n, t, 1.f);
        skyGarden(r, p + Vec3 { 242, 100, 409 }, n, t, .72f);
    }
    if (motion) air(r, observer, t);
}
} // namespace snakecraft::wild
