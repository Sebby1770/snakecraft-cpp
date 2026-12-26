#include "DragonSkies.hpp"
#include "RangeMap.hpp"

namespace snakecraft::wild {
namespace {
constexpr Color Flame = 0xff4c26, Amber = 0xffb126, Moon = 0x8eeaff, Jade = 0x51ffbd, Lilac = 0xc5afff;
constexpr float Tau = 2 * Pi;
// Raster::resolve treats halos larger than 20 m as a source of sun shafts.
// Keep every weather glow local so a moving spark cannot redirect the sun.
constexpr float MaxHalo = 20;
float cycle(float t)
{
    return t - std::floor(t);
}

struct Seed {
    unsigned key;
    float unit()
    {
        key = key * 1664525u + 1013904223u;
        return (key >> 8) / 16777216.f;
    }
};

// Thin tapered filaments on the sky dome. Offset the rim along the camera
// plane to retain its width when a comet passes overhead.
void filament(Raster& r, Vec3 a, Vec3 b, float wa, float wb, Color ca, Color cb)
{
    Vec3 v = normalized(cross(b - a, r.aim));
    r.tintedFace(a - v * wa, a + v * wa, b - v * wb, ca, ca, cb, 1);
    if (wb > 0) r.tintedFace(a + v * wa, b - v * wb, b + v * wb, ca, cb, cb, 1);
}

void firefall(Raster& r, float t, float strength)
{
    // Each head cuts a ballistic arc. The wake samples the very same curve
    // at earlier times, breaking into sparks at its cool end.
    for (int i = 0; i < 23; ++i) {
        float angle = i * 2.4f + .3f;
        auto east = right(angle), north = forward(angle);
        auto center = r.eye + north * (285 + (i % 4) * 29) + Up * 60;
        if (!r.visible(center, 173)) continue;
        float u = cycle(t * (.138f + .012f * (i % 3)) + i * .678f + .19f);
        float glow = strength * clamp01(std::min(u, 1 - u) * 6);
        if (glow < .02f) continue;
        auto point
            = [&](float s) { return center + east * ((s - .5f) * 204) + Up * (77 - s * (54 + 119 * s)); };
        auto head = point(u);
        float size = glow * (i % 3 == 1 ? 1.7f : 3.1f);
        auto last = head;
        auto lateral = normalized(cross(point(u - .01f) - head, r.aim));
        Vec3 rim = last + lateral * size;
        for (int k = 1; k <= 12; ++k) {
            float age = k / 12.f;
            auto q = point(u - age * .34f);
            float rad = size * (1 - age);
            auto c = mix(Amber, Flame, age);
            auto next = q + lateral * (rad * (1 + .25f * std::sin(4 * t + k)));
            auto core = mix(Ivory, Amber, age);
            r.tintedFace(last, rim, q, core, c, core, 1);
            r.tintedFace(rim, next, q, c, c, core, 1);
            r.tintedFace(last, last * 2 - rim, q, core, c, core, 1);
            r.tintedFace(last * 2 - rim, q * 2 - next, q, c, c, core, 1);
            rim = next;
            r.sparkle(q, Flame, 11 - 5 * age, int(140 * glow * (1 - age)));
            if (k % 2 == 1) {
                auto flake = q + Up * (std::sin(1.f + k * 11 + i) * 6);
                filament(r, flake, flake + (q - last) * .75f, size * .19f, 0, Amber, Flame);
                r.sparkle(flake, Amber, 4, int(140 * glow * (1 - age)));
            }
            last = q;
        }
        r.orb(head, { size, size, size }, Amber, 6, 4, 1);
        r.sparkle(head - north * size, Flame, MaxHalo, int(198 * glow));
        r.sparkle(head - north * size, Ivory, size * 3, int(215 * glow), glow > .7f);
    }
}

// A circle of suspended ice crystals, each with a rotating cut and thin
// illuminated spines. Drifting across the spines are tiny glints of hoarfrost.
void frost(Raster& r, float t, float strength)
{
    for (int i = 0; i < 35; ++i) {
        float a = i * Tau / 35 + .081f + .056f * std::cos(i * 11.f);
        auto north = forward(a), east = right(a);
        auto center = r.eye + north * 378
            + Up * (82 + 27 * std::cos(a * 5) + 11 * std::sin(11.f * i) + 6 * std::sin(.34f * t + i));
        if (!r.visible(center, 58)) continue;
        float s = strength * (i % 4 == 1 ? 1.19f : .37f + .18f * std::sin(i * 5.f));
        auto head = center + Up * (18 * s);
        auto tip = center - Up * (28 * s);
        auto edge = [&](int j) { return center + right(j * Tau / 6 + .55f * t + i) * (7 * s); };
        for (int j = 0; j < 6; ++j) {
            auto v = edge(j), w = edge(j + 1);
            Color facet = j % 2 ? 0x65aaff : 0x9bfeff;
            r.tintedFace(head, v, w, Ivory, facet, Moon, 1);
            r.tintedFace(tip, v, w, 0x5581ef, facet, Moon, .95f);
        }
        auto core = center - north * (7.3f * s);
        r.sparkle(core, Moon, std::min(MaxHalo, 35 * s), 87);
        r.sparkle(core, Ivory, 14 * s, 160, s > .65f);
        if (i % 4 != 1) continue;
        for (int j = 0; j < 6; ++j) {
            float angle = j * Tau / 6 + i * .62f + t * .17f;
            auto dir = east * std::cos(angle) + Up * std::sin(angle);
            auto wing = cross(dir, north);
            auto q = core + dir * (22 * s);
            filament(r, core, q, 1.66f * s, .5f * s, Ivory, Moon);
            for (int side : { -1, 1 })
                filament(
                    r, q - dir * (9 * s), q + (wing * (side * 6) - dir * 2) * s, .95f * s, 0, Moon, Ivory);
            r.sparkle(q, Ivory, 6 * s, 163);
        }
        filament(r, head, head + Up * (43 * s), 1.2f * s, 0, Ivory, Moon);
        filament(r, tip, tip - Up * (36 * s), 1.2f * s, 0, Ivory, Moon);
    }
}

void lightning(Raster& r, Vec3 root, Vec3 axis, int seed, float strength)
{
    Seed noise { unsigned(seed) * 72493u };
    auto last = root;
    for (int j = 1; j <= 12; ++j) {
        float u = j / 12.f;
        auto next = root - Up * (u * 119) + axis * (noise.unit() * 18 + std::sin(j * .81f) * 9);
        auto c = mix(0x8685ff, 0xe0fdff, strength);
        filament(r, last, next, 1.13f * strength, .88f * strength, c, c);
        r.sparkle(next, 0x8178ff, 18, int(145 * strength));
        if (j % 4 == 1) {
            auto mid = next + axis * ((j == 5 ? 1 : -1) * (10 + noise.unit() * 10)) - Up * 6;
            auto end = mid + (mid - next) * .66f - Up * (12 + noise.unit() * 6);
            filament(r, next, mid, .69f * strength, .41f * strength, c, Lilac);
            filament(r, mid, end, .41f * strength, 0, Lilac, Moon);
        }
        last = next;
    }
}
void storm(Raster& r, float t, float strength, bool motion)
{
    for (int i = 0; i < 13; ++i) {
        float a = Tau * i / 13 + .08f * std::cos(t * .12f + i);
        auto north = forward(a), east = right(a);
        auto center = r.eye + north * 350 + Up * (80 + 19 * std::sin(i * 8.f + t * .24f));
        if (!r.visible(center, 137)) continue;
        // Keep the bolt shape fixed throughout a slow local discharge.
        // Only that cloud lights up and there is no full-screen flash.
        float phase = t * .16f + i * .383f + .21f;
        float charge = clamp01(1 - std::abs(cycle(phase) - .5f) * 2.8f);
        float pulse = motion ? strength * charge * charge * (3 - 2 * charge) : 0;
        float size = strength * (1.f + .24f * std::sin(i * 5.f));
        Seed noise { unsigned(i) * 4593412u };
        for (int j = 0; j < 20; ++j) {
            float v = (j - 9.5f) * .105f;
            float crest = 1 - v * v;
            auto pos = center + east * (v * 83 * size) + Up * ((noise.unit() * 56 * crest - 4) * size);
            pos += north * (size * 39 * (noise.unit() - .5f));
            float rad = (j == 10 ? 43.f : 14 + 26 * crest * noise.unit()) * size;
            auto c = mix(0x2f2166, 0x6357aa, noise.unit() * .59f + .32f * pulse);
            r.orb(pos, { rad * 1.27f, rad * .64f, rad }, c, 10, 6, .14f);
        }
        if (pulse < .025f) continue;
        auto root = center - Up * (11 * size) - north * (58 * size);
        r.sparkle(root, 0x9d69ff, std::min(MaxHalo, 27 * size), int(146 * pulse));
        r.sparkle(root, Moon, 11 * size, int(129 * pulse));
        lightning(r, root, east, i * 53 + int(std::floor(phase)), pulse);
    }
}

void bloom(Raster& r, float t, float strength)
{
    // A pair of crossing streams of stardust lit by travelling fireflies.
    for (int i = 0; i < 18; ++i) {
        float a = Tau * i / 18;
        auto origin = r.eye + forward(a) * 366;
        if (!r.visible(origin + Up * 70, 118)) continue;
        float phase = .18f * t + i * .77f;
        for (int j = 0; j < 26; ++j) {
            float u = (i + j / 26.f) * Tau / 18;
            auto center = r.eye + forward(u) * 366 + Up * (57 + 27 * std::sin(u * 6 - t * .18f));
            float wave = std::sin(u * 10 + .28f * t);
            for (int sign : { -1, 1 }) {
                auto q = center + Up * (18 * wave * sign);
                auto c = sign == 1 ? Jade : Gold;
                float swell = .5f + .5f * std::cos(u * 8 - 1.4f * t + sign * 2);
                r.sparkle(q, c, 10 + 10 * swell, int(strength * (10 + 16 * swell)));
                if (j % 7 == 1) {
                    auto mote = q + Up * (8 * std::sin(j * 1.8f + phase));
                    r.sparkle(mote, Ivory, 4.6f, int(strength * (68 + 115 * swell)));
                }
            }
        }
        auto star = origin + Up * (57 + 27 * std::sin(a * 6 - t * .18f) + 18 * std::sin(a * 10 + .28f * t));
        float size = strength * (12 + 3 * std::sin(t + i));
        for (int n = 0; n < 6; ++n) {
            float azimuth = n * Tau / 6 + phase;
            auto leaf = right(a) * std::cos(azimuth) + Up * std::sin(azimuth);
            auto tip = star + leaf * size * 1.47f, mid = (tip + star) * .5f;
            filament(r, mid, tip, size * .21f, 0, Jade, Gold);
            filament(r, mid, star, size * .21f, 0, Jade, Ivory);
        }
        r.sparkle(star, Gold, std::min(MaxHalo, 2.2f * size), 79);
        r.sparkle(star, Ivory, .67f * size, 149);
    }
}

// These particles drift through world space in a cell that tiles both map
// axes exactly. Each particle fades out before reaching the nearest-copy seam.
void drift(Raster& r, float t, int kind, float strength)
{
    constexpr float cell = 80;
    static_assert(int(RangeWidth) % int(cell) == 0 && int(RangeDepth) % int(cell) == 0);
    static const auto drops = [] {
        std::array<Vec3, 2100> points;
        Seed seed { 111959u };
        for (auto& v : points)
            v = { seed.unit() * cell, seed.unit() * cell, seed.unit() * cell };
        return points;
    }();
    auto offset = [](float d) { return wrapAxis(d + cell * .5f, cell) - cell * .5f; };
    constexpr Vec3 wind[] { { 5, 5, 1.2f }, { 2, -2, .76f }, { 5, -21, -.93f }, { 5, -1, 1.34f } };
    // Reduce the moving offset modulo the cell before adding the points,
    // so fine detail does not lose precision on long flights.
    auto travel = wind[kind] * t;
    Vec3 shift { offset(travel.x) - offset(r.eye.x), offset(travel.y) - offset(r.eye.y),
        offset(travel.z) - offset(r.eye.z) };
    int count = kind == 2 ? int(drops.size()) : 1250;
    for (int i = 0; i < count; ++i) {
        auto copy = drops[i] + shift;
        Vec3 delta { offset(copy.x), offset(copy.y), offset(copy.z) };
        float depth = dot(delta, r.aim);
        if (depth < 4 || !r.visible(r.eye + delta, 3)) continue;
        float d = length(delta);
        // A thinner foreground in the centre keeps the target lanes legible.
        float focus = clamp01((1 - depth / d) * 7);
        float gain = clamp01((d - 5) * .14f) * clamp01((38 - d) * .15f) * strength * (.46f + .54f * focus);
        if (gain < .03f) continue;
        auto p = r.eye + delta;
        if (kind == 2) {
            auto tail = p - wind[kind] * (.077f * gain);
            filament(r, p, tail, .026f * gain, 0, 0x92baff, 0x6f82cd);
            continue;
        }
        float a = i * .713f + t * (1.3f + .63f * std::sin(i * 1.f));
        float u = std::sin(a), v = std::cos(a);
        p += Vec3 { u, v * .68f, .56f * v };
        if (kind == 0) {
            auto tail = p - wind[0] * (.06f * gain);
            filament(r, p, tail, gain * .059f, 0, Gold, Flame);
            r.sparkle(p, i % 2 ? Flame : Amber, .43f * gain, int(177 * gain));
        } else if (kind == 1) {
            float s = gain * (i % 5 == 0 ? .18f : .056f);
            for (int j = 0; j < 3; ++j) {
                auto dir = r.side * std::cos(a + j * Pi / 3) + r.up * std::sin(a + j * Pi / 3);
                filament(r, p - dir * s, p + dir * s, .19f * s, .19f * s, Moon, 0xffffff);
            }
            r.sparkle(p, Moon, 2 * s, int(161 * gain));
        } else {
            auto tip = (r.side * v + r.up * u) * (.145f * gain);
            auto edge = (r.side * u - r.up * v) * (.088f * gain);
            auto mid = p + r.aim * (.06f * gain);
            auto color = i % 3 ? 0x57ffbc : 0xff91b3;
            r.face(p - tip, p + tip, mid - edge, color, .97f);
            r.face(p - tip, p + tip, mid + edge, mix(color, Ivory, .65f), .97f);
            if (i % 3 == 1) r.sparkle(p, Gold, .35f * gain, int(180 * gain));
        }
    }
}
} // namespace

void dragonSkies(Raster& r, Vec3 observer, float t, int kind, float strength, bool motion)
{
    if (!motion) t = 0;
    strength = clamp01(strength);
    if (kind == -1) {
        int region = regionAt(observer);
        // Fade to clear at the edge of each district, including world seams.
        auto d = rangeDelta(cityAt(region), observer);
        float rim = clamp01((RegionSize * .5f - std::max(std::abs(d.x), std::abs(d.z))) / 103);
        float gust = std::sin(t * .055f + region * 2.4f - .68f) + .32f * std::sin(.14f * t + region);
        strength *= rim * clamp01(gust + .12f) * .53f;
        constexpr int fronts[] { 3, 3, 1, 1, 0, 3, 0, 2, 2, 1, 2, 3 };
        static_assert(std::size(fronts) == RegionCount);
        kind = fronts[region];
    }
    if (kind < 0 || kind >= 4 || strength < .025f) return;
    switch (kind) {
    case 0:
        if (motion) firefall(r, t, strength);
        break;
    case 1: frost(r, t, strength); break;
    case 2: storm(r, t, strength, motion); break;
    case 3: bloom(r, t, strength); break;
    }
    if (motion) drift(r, t, kind, strength);
}
} // namespace snakecraft::wild
