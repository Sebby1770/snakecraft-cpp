#include "Island.hpp"
#include "Creatures.hpp"
#include "Evolution.hpp"
#include "FlightFX.hpp"
#include "Nova.hpp"
#include "SeaLife.hpp"
#include "Settlements.hpp"
#include "Skywhale.hpp"
#include "Weather.hpp"
#include "Whalesong.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

namespace snakecraft::wild {
namespace {

float sq(float f)
{
    return f * f;
}
float smooth(float t)
{
    t = clamp01(t);
    return t * t * (3 - 2 * t);
}
float trail(float x, float z)
{
    // The main causeway leads straight to the capital. Two smaller roads
    // branch off to Petalwick and Frostcoil.
    float d = std::abs(x);
    for (int i : { 1, 2 }) {
        Vec3 along = Towns[i].at();
        along.y = 0;
        Vec3 v { x, 0, z };
        float t = clamp01(dot(v, along) / dot(along, along));
        d = std::min(d, length(v - t * along));
    }
    return d;
}
Vec3 onGround(float x, float z)
{
    return { x, ground(x, z), z };
}
float flatDistance(Vec3 a, Vec3 b)
{
    return std::sqrt(sq(a.x - b.x) + sq(a.z - b.z));
}
// The two groves flank the opening trail, so the player can navigate by colour.
float frost(Vec3 p)
{
    return smooth((p.x - 9 + 2.6f * std::sin(p.z * .23f)) / 8);
}
float bloom(Vec3 p)
{
    return smooth((-p.x - 8 - 3.5f * std::cos(p.z * .2f)) / 8);
}
int styleAt(Vec3 p)
{
    return std::abs(int(p.x * 23 + p.z * 31));
}
}

Island::Island(Canvas& canvas)
    : r(canvas)
{
    // Cache the irregular triangular ground and tiny plants. Each hill is
    // sampled with the very same function that carries the snake's spine.
    std::mt19937 rng(2846);
    auto next = [&] { return (rng() % 10000) * .0001f; };
    constexpr int half = 42;
    Vec3 row[half * 2 + 1] { };
    for (int j = -half; j <= half; ++j) {
        Vec3 old { }, diag { };
        for (int i = -half; i <= half; ++i) {
            Vec3 pt = onGround(i + .55f * (next() - .5f), j + .55f * (next() - .5f));
            Vec3 before = row[i + half];
            if (j > -half && i > -half && pt.y > -1.8f) {
                auto patch = [&](Vec3 a, Vec3 b, Vec3 c) {
                    Vec3 p = (a + b + c) / 3;
                    float wave = .25f * std::sin(p.x * .43f + p.z * .11f) + .17f * std::cos(p.z * .56f);
                    Color meadow = mix(0x0c8659, 0x9fcd52, .52f + wave + .18f * (next() - .5f));
                    float path =
                        clamp01(1.46f + .24f * std::cos(p.z * 1.75f) + next() * .38f - trail(p.x, p.z));
                    Color base = meadow;
                    base = mix(base, mix(0x398e7a, 0xe6a7a8, .5f + wave), bloom(p));
                    base = mix(base, mix(0x87cee7, 0xf3f6ff, .51f + wave), frost(p));
                    base = mix(base, mix(0xd89c60, 0xffdf98, .4f + wave), path * .93f);
                    float edge = (flatDistance(p, { }) - 34.8f) * .51f + next() * .4f;
                    base = mix(base, mix(0xe1a76c, 0xffde8f, next()), edge);
                    int town = townAt(p);
                    if (town >= 0) {
                        Color paving[] = { 0xf6d290, 0xffdbb4, 0xd7edf2 };
                        float d = flatDistance(p, Towns[town].at());
                        bool ring = std::abs(d - 4.7f) < .29f || std::abs(d - 8.7f) < .33f;
                        auto stone = ring ? 0x766577 : paving[town];
                        base = mix(stone, 0x503148, .04f + .13f * std::abs(std::sin(i * 5.f + j * 47.f)));
                    }
                    ground_.push_back({ a, b, c, base });
                };
                patch(diag, before, pt);
                patch(diag, pt, old);
            }
            old = pt;
            diag = before;
            row[i + half] = pt;
        }
    }
    // Shallow, staggered stepping stones follow each road over the hills.
    auto paving = [&](Vec3 finish) {
        finish.y = 0;
        Vec3 f = normalized(finish), x = cross(f, Up);
        for (float t = 2.f; t < length(finish); t += .92f) {
            for (int k = -1; k <= 1; ++k) {
                auto p = f * (t + .28f * (k % 2) + .13f * next()) + x * (.7f * k + .09f * next());
                if (townAt(p) >= 0 || (k && next() < .27f)) continue;
                p.y = ground(p.x, p.z) + .06f;
                float s = .3f + .08f * next();
                Color face = mix(0xf2b776, 0xffe1a7, next());
                Vec3 prev { };
                for (int i = 0; i <= 8; ++i) {
                    float a = (i + .5f) * Pi / 4;
                    auto v = p + x * (s * std::cos(a)) + f * (s * 1.15f * std::sin(a));
                    v.y = ground(v.x, v.z) + .053f;
                    if (i) ground_.push_back({ p, prev, v, face });
                    prev = v;
                }
            }
        }
    };
    for (auto& town : Towns)
        paving(town.at());
    paving({ 0, 0, 34 });

    for (int i = 0; i < 9200; ++i) {
        auto point = onGround(next() * 74 - 37, next() * 74 - 37);
        if (townAt(point) >= 0 || flatDistance(point, { }) > 36 || trail(point.x, point.z) < 1.1f) continue;
        int type = next() * 100;
        herbs_.push_back({ point, .1f + next() * .24f, next() * 2 * Pi, type });
    }
}

float Island::nightLevel(float phase)
{
    return smooth((phase - 39.f) / 9.f) * smooth((75.f - phase) / 6.f);
}

void Island::sky()
{
    // Distant sun and moon, cloud banks and overlapping ridges around the island.
    r.aurora(time_);
    Vec3 sun = r.eye + Vec3 { 33, 15 - 8 * r.dusk, -111 };
    if (r.darkness > .5f) sun.y += 6;
    if (preview_) sun = r.eye + Vec3 { 58, 20.9f, -108 };

    // Layered moon with a pale silver rim and a scattering of lunar seas.
    float radius = preview_ ? 6.7f : 6.f;
    auto toward = normalized(r.eye - sun);
    if (r.darkness > .5f) {
        auto x = normalized(cross(Up, toward)), y = cross(toward, x);
        auto ellipse = [&](float a, float b, float w, float h, float depth, Color color, int sides) {
            auto center = sun + (x * a + y * b + toward * depth) * radius;
            auto prev = center + x * (radius * w);
            for (int i = 1; i <= sides; ++i) {
                float angle = i * 2 * Pi / sides;
                auto v = center + (x * (w * std::cos(angle)) + y * (h * std::sin(angle))) * radius;
                r.face(center, prev, v, color, 1.f);
                prev = v;
            }
        };
        ellipse(0, 0, 1, 1, 0, 0xdbf8ff, 48);
        ellipse(.053f, .056f, .914f, .914f, .01f, 0xfff5da, 48);
        ellipse(-.39f, .35f, .26f, .23f, .02f, 0xb7ceea, 10);
        ellipse(-.23f, .18f, .27f, .14f, .03f, 0xc2d9f1, 12);
        ellipse(.21f, -.54f, .23f, .16f, .04f, 0xbacfeb, 10);
        ellipse(-.45f, -.27f, .14f, .14f, .05f, 0xcadbed, 10);
        ellipse(.57f, .14f, .13f, .17f, .06f, 0xc2d9f1, 9);
        r.sparkle(sun + toward, 0x8adfff, 28, 107);
    } else {
        r.orb(sun, { radius, radius, radius }, 0xfff5b3, 20, 11, 1);
        r.sparkle(sun + toward * radius, 0xffe08d, 26, 194);
    }
    std::mt19937 skySeed(417);
    auto rnd = [&] { return float(skySeed() % 1000) * .001f; };
    if (r.darkness > .25f) {
        for (int i = 0; i < 12; ++i) {
            float age = std::fmod(time_ * .66f + i * .38197f, 2.6f);
            if (age > 1) continue;
            auto azimuth = i * Pi / 6.f;
            auto trail = normalized(Up * .52f + right(azimuth));
            Vec3 center = r.eye + forward(azimuth) * 96.f + Up * 38.f - trail * (age * 45.f);
            float strength = std::sin(age * Pi) * r.darkness;
            r.sparkle(center, 0xffecbf, 3.f, int(244 * strength), true);
            for (int j = 1; j < 23; ++j)
                r.sparkle(center + trail * (j * .47f), 0x9aefff, 1.f, int((1.f - j / 23.f) * 101 * strength));
        }
        for (int i = 0; i < 400; ++i) {
            float angle = rnd() * 2 * Pi;
            auto v = r.eye + forward(angle) * 95 + Up * (rnd() * 46);
            float radius = .6f + rnd() * 1.4f;
            if (r.visible(v, 1) && dot(normalized(r.eye - v), toward) < .997f)
                r.sparkle(
                    v, 0xcff4ff, radius, int((192 + 62 * std::sin(time_ * 2.f + i)) * r.darkness), true);
        }
        // The horizon must stay fixed across nightfall, independent of the stars.
        skySeed.seed(417);
    }
    for (int i = 0; i < 25; ++i) {
        Vec3 base = r.eye + forward(i * 2.4f + .002f * time_) * 103 + Up * (11 + rnd() * 26);
        Color white = mix(0xfff9e1, 0x3d4770, r.darkness);
        if (!r.visible(base, 17) || preview_ || dot(normalized(r.eye - base), toward) > .977f) continue;
        float size = .65f + .29f * (i % 4);
        for (int j = -3; j <= 3; ++j) {
            float h = size * (1.5f + (.38f + .32f * std::sin(22.f * i + j)) * (3 - std::abs(j)));
            Vec3 center = base + (r.side * (j * 3.94f) + Up * (.64f * std::sin(i + j) + h * .43f)) * size;
            r.orb(center, { 6.f * size, h, 4.f }, mix(white, 0xffb596, .27f * r.dusk), 9, 5, .59f);
        }
        r.orb(base - r.side * (16.f * size) - Up * 2.2f, { 5.5f * size, .7f, 2.f }, white, 7, 4, .65f);
    }
    // Suspended islands carry windmills above the mountains. The rotating
    // sails and the waterfalls are visible landmarks while gliding.
    if (!preview_)
        for (int i = 0; i < 6; ++i) {
            float angle = .48f + i * Pi / 3;
            auto p = forward(angle) * 65 + Up * (10.4f + 1.8f * std::sin(time_ * .36f + i * 2));
            if (!r.visible(p, 11)) continue;
            auto side = right(angle), towardSea = -forward(angle);
            r.pole(p - Up * 7.3f, p, .72f, 6.2f, 0x514779, 8);
            r.pole(p - Up * .51f, p + Up * .58f, 6.18f, 6.42f, 0x59a66f, 8);
            for (int k = 0; k < 5; ++k) {
                auto q = p + forward(k * 1.25f) * 4.76f;
                r.pole(q - Up * (3.3f + .39f * k), q, .16f, 1.96f, 0x725280, 6);
                r.orb(q + Up * .61f, { 1.88f, 1.41f, 1.72f }, k % 2 ? 0x3fa586 : 0x9bc559, 5, 3);
            }
            auto top = p + Up * 4.f;
            r.pole(p, top, 1.52f, 1.27f, 0xffdfbc, 7, .54f);
            r.pole(top, top + Up * 2.25f, 1.87f, .09f, 0xcf5c62, 7, .31f);
            auto hub = top + towardSea * 1.67f - Up * .19f;
            for (int k = 0; k < 4; ++k) {
                float a = k * Pi * .5f + time_ * .61f;
                auto beam = side * std::cos(a) + Up * std::sin(a);
                auto sail = Up * std::cos(a) - side * std::sin(a);
                r.pole(hub, hub + beam * 3.9f, .13f, .1f, 0x672f4e, 4);
                r.face(hub + beam * .79f, hub + beam * 3.9f, hub + beam * 3.9f + sail * .86f, 0xfff3d5, .82f);
            }
            r.orb(hub, { .34f, .34f, .34f }, Gold, 6, 3, .9f);
            auto fall = p + side * 2.36f + towardSea * 5.45f + Up * .62f;
            for (int j = 0; j < 4; ++j) {
                auto start = fall + side * (j * .32f);
                auto end = start - Up * (9.5f + std::sin(time_ * 2 + j)) + towardSea * .85f;
                r.face(start, start + side * .44f, end, j % 2 ? 0x6ae5ff : 0xd4ffff, .73f);
                r.sparkle(start + (end - start) * std::fmod(time_ * .68f + j * .31f, 1.f), 0x64f1ff, .89f,
                    167, true);
            }
        }

    for (int i = 0; i < 54; ++i) {
        float a = i * 2.4f;
        float h = (i % 2 == 0 ? 6.f : 9.f) + rnd() * 9;
        float size = 10 + rnd() * 11;
        Vec3 base = forward(a) * (i % 2 == 0 ? 76.f : 92.f);
        Vec3 peak = base + Up * h + right(a) * (rnd() * 8 - 4);
        Color rock = i % 2 ? 0x8476ae : 0x468d9f;
        if (!r.visible(base + Up * h * .5f, size + 10)) continue;
        Vec3 prev { }, last { };
        for (int j = 0; j <= 9; ++j) {
            Vec3 edge = base + forward(j * 2 * Pi / 9) * size - Up * 3;
            Vec3 snowline = peak + (edge - peak) * (.16f + .14f * (j % 2));
            if (j) {
                r.face(peak, snowline, last, h > 14 ? 0xf6f6ff : rock);
                r.face(edge, snowline, last, rock);
                r.face(edge, last, prev, rock);
            }
            prev = edge;
            last = snowline;
        }
    }
    for (int j = 0; j < 62; ++j) {
        float a = j * 2 * Pi / 62;
        Vec3 p = forward(a) * (67 + 3 * std::sin(j * .7f)) - Up * 2;
        if (!r.visible(p, 14)) continue;
        float h = 4.8f + 1.8f * std::sin(a * 7) + 1.5f * std::cos(a * 4);
        r.pole(p, p + Up * h, 10, 3, 0x277e79, 7);
        auto foot = p - forward(a) * 6.2f + Up * 1.6f;
        r.orb(foot, { 4.9f, 1.55f, 2.8f }, 0x297982, 7, 4, 0, a);
        r.orb(foot + Up * .85f, { 3.7f, 1.24f, 2.1f }, 0x5b9263, 7, 4, 0, a);
        for (int i = 0; i < 4; ++i) {
            Vec3 q = p + Up * (h - 1) + right(a) * (i - 2.f);
            r.pole(q, q + Up * (2.5f + 1.8f * std::cos(i * 1.f + j)), 1.2f, 0, 0x166357, 5);
        }
    }
}

void Island::landscape()
{
    for (const auto& tri : ground_) {
        if (r.visible(tri.a, 2)) r.face(tri.a, tri.b, tri.c, tri.color);
    }
    // Concentric wave fronts share vertices, with foam following the first crest.
    constexpr int count = 114;
    auto wave = [&](int i, int k) {
        if (i == count) i = 0;
        float a = 2 * Pi * i / count;
        float swell = .35f * std::sin(1.75f * time_ + i * .44f);
        float dist = k == 0 ? 36.f
            : k == 1        ? 38.35f + swell
            : k == 2        ? 38.54f + swell
                            : 39.f + 2.85f * (k - 3);
        return forward(a) * dist + Up * (.076f * std::sin(a * 16 + time_ * 1.57f + k * .84f));
    };
    for (int i = 0; i < count; ++i) {
        if (!r.visible(forward(i * 2 * Pi / count) * 55.f, 21.f)) continue;
        auto a = wave(i, 0), b = wave(i + 1, 0);
        for (int k = 0; k < 15; ++k) {
            auto c = wave(i + 1, k + 1), d = wave(i, k + 1);
            if (r.visible(a, 7)) {
                float ref = .5f + .5f * std::sin(time_ * 1.33f + i * .96f + k * 2.67f);
                auto tint = mix(0x31e4bf, 0x1867ae, k / 8.f + .16f * ref);
                if (k == 1) tint = 0xcaffee;
                r.face(a, b, c, tint, .12f);
                r.face(a, c, d, mix(tint, 0x9efff9, .19f * ref), .14f);
                if (k > 2) {
                    auto p = (a + c) * .5f + Up * .066f;
                    auto span = r.side * (1.2f * ref);
                    r.face(p - span, p + span, p + Up * .069f, 0x93ffff, .56f);
                    if (ref > .94f) r.sparkle(p, 0xcefaff, .51f, int((ref - .94f) * 3000), true);
                }
            }
            a = d;
            b = c;
        }
    }
    // Little boats give scale to the sea beyond the playable shore.
    for (int i = 0; i < 8; ++i) {
        float a = i * Pi / 4 + time_ * .017f;
        auto x = right(a), p = forward(a) * (45.f + i % 3 * 2) + Up * (.11f * std::sin(time_ * 2 + i));
        if (!r.visible(p, 5)) continue;
        r.orb(p, { 1.53f, .39f, .52f }, 0x6c3642, 8, 4, 0, a);
        auto peak = p + Up * 3.44f + x * (.16f * std::cos(time_ * 1.62f + i));
        r.pole(p, peak, .057f, .039f, 0x623445, 5);
        auto sheet = p + Up * .6f;
        r.face(sheet, peak, sheet - x * 1.63f, 0xfff4cd, .59f);
        r.face(sheet, peak - Up * .98f, sheet + x * 1.21f, i % 2 ? 0xfa5864 : 0xff9726, .47f);
        r.face(peak, peak - Up * .33f, peak - x * .71f, 0xff3a59, .56f);
        r.sparkle(p + Up * .43f, Gold, .71f, int(r.darkness * 220));
    }
}

namespace {
// Folded petals make flowers readable even when the chase camera is low.
void blossom(Raster& r, Vec3 p, float s, float a, Color color, float glow)
{
    Vec3 normal = normalized(Up - r.aim * .67f);
    Vec3 u = normalized(cross(normal, r.side));
    for (int i = 0; i < 5; ++i) {
        float angle = a + i * 2 * Pi / 5;
        auto f = (r.side * std::cos(angle) + u * std::sin(angle)) * s;
        auto x = cross(f, normal) * .4f;
        auto rim = p + f * .74f + normal * s * .18f;
        r.face(p, rim - x, rim + x, color, glow);
        r.face(rim - x, rim + x, p + f + normal * s * .34f, mix(color, Ivory, .36f), glow);
    }
    r.orb(p + normal * s * .12f, Vec3 { .29f, .27f, .29f } * s, 0xffbd26, 4, 2, .68f);
}

void fronds(Raster& r, Vec3 p, float s, float angle, Color color)
{
    for (int i = 0; i < 6; ++i) {
        Vec3 f = forward(angle + i * 2.4f) * s;
        auto rib = p + f * .54f + Up * (.58f * s);
        auto wing = cross(f, Up) * .24f;
        auto tip = p + f + Up * ((i % 2 ? .64f : 1.22f) * s);
        auto green = mix(color, 0xc1e849, .11f * i);
        for (float sign : { -1.f, 1.f }) {
            auto edge = rib + wing * sign - Up * (.12f * s);
            r.face(p, edge, rib, color);
            r.face(tip, rib, edge, green, .09f);
        }
    }
}
}

void Island::foliage()
{
    for (const auto& herb : herbs_) {
        auto p = herb.pos;
        if (!r.visible(p, .8f) || (preview_ && p.z > 8.8f && p.x > -.28f)) continue;
        float d = distance(r.eye, p);
        int type = herb.type;
        // A low photo orbit should look through the nearest grass.
        if (d < .95f || d > 25 || (d > 16 && type < 56)) continue;
        float s = herb.size * smooth((d - .95f) / .72f), a = herb.angle;
        Vec3 x = right(a) * s, z = forward(a) * s;
        bool icy = frost(p) > .54f;
        if (icy && type < 79) {
            if (type % 5 == 0) {
                r.face(p - x, p + x, p + Up * s * 1.43f + z, 0x6386ad);
                r.face(p - x, p - z, p + Up * s * 1.43f + z, 0x98cdf0);
            }
            continue;
        }
        auto sway = Vec3 { .16f * std::sin(2 * time_ + p.x + p.z), 0, 0 };
        if (type < 62) {
            Color leaf = type % 2 ? 0x629f3c : 0x267a49;
            r.face(p - x * .44f - Up * .058f, p + x * .15f - Up * .056f, p + (Up + sway) * s - x * .7f, leaf);
            r.face(
                p - z * .52f - Up * .05f, p + z * .35f - Up * .058f, p + (Up * 1.31f + sway) * s, 0x98d951);
            if (d < 15) r.face(p - x * .25f, p + x * .5f, p + x * .8f + Up * s * .77f, 0x488541);
        } else if (type < 75) {
            if (d < 17) fronds(r, p, s * 1.4f, a + .16f * sway.x, 0x10684d);
        } else if (type < 96) {
            Vec3 top = p + (Up * 1.23f + sway) * s;
            float neon = .34f + .55f * r.darkness;
            Color petal = icy ? 0x6be9ff
                : type < 82   ? 0xfffaf0
                : type < 87   ? 0xffad2b
                : type < 91   ? 0xfa598d
                              : 0xb471ff;
            if (r.darkness > .1f && type % 3 == 0) {
                petal = mix(petal, icy ? 0x7aefff : 0x5dffe4, r.darkness);
                if (d < 16) r.sparkle(top, petal, .42f, int(125 * r.darkness));
            }
            r.face(p - r.side * .024f, p + r.side * .024f, top, 0x286436);
            if (d < 16) {
                blossom(r, top, s * .64f, a, petal, neon);
                if (type % 2 && d < 11) {
                    blossom(r, top + x * .83f - Up * .1f, s * .45f, a + 1, petal, neon);
                    r.face(p - r.side * .021f, p + r.side * .021f, top + x * .83f - Up * .1f, 0x387734);
                }
            } else {
                auto v = r.side * (s * .49f), w = r.up * (s * .37f);
                r.face(top - v, top + v, top + w, petal, neon);
                r.face(top - v, top + v, top - w, petal, neon);
            }
        } else if (d < 16) {
            auto top = p + Up * s;
            r.pole(p - Up * .04f, top, .07f, .04f, 0xffdda8, 5);
            r.orb(top, { s * .68f, s * .46f, s * .68f }, icy ? 0x4dd6ff : 0xdb2e32, 6, 3, .12f);
            if (d < 11)
                for (int i = 0; i < 4; ++i)
                    r.orb(top + (forward(a + i * 1.57f) * .36f + Up * .32f) * s,
                        Vec3 { .12f, .08f, .12f } * s, Ivory, 4, 2, .3f);
        }
    }

    if (preview_) {
        // Cherry branches lean into the corners of the portrait. Positions
        // are in the camera basis so the framing follows its gentle sway.
        auto local = [&](float x, float y, float depth) {
            return r.eye + (r.aim + r.side * x + r.up * y) * depth;
        };
        for (float sign : { -1.f, 1.f }) {
            Vec3 last = local(sign * .81f, .31f, 3.2f);
            for (int i = 0; i < 6; ++i) {
                float x = .78f - .021f * i, y = .31f + .023f * i;
                auto p = local(sign * x, y, 3.2f) + r.side * (.014f * std::sin(time_ * 1.1f + i * .7f));
                r.pole(last, p, .074f - .009f * i, .062f - .008f * i, 0x693147, 7);
                for (int j = 0; j < 4; ++j) {
                    float a = 1.87f * j + i;
                    auto center = p + (r.side * std::sin(a) + r.up * std::cos(a)) * .13f;
                    auto tint = j % 2 ? 0xd95495 : 0xff9ab7;
                    r.orb(center, { .135f, .092f, .094f }, tint, 7, 4, .42f, a);
                    blossom(r, center - r.aim * .09f, .068f, a, 0xffd6df, .87f);
                }
                last = p;
            }
            for (int i = 0; i < 9; ++i) {
                float x = .764f - .032f * i;
                auto p = local(sign * x, -.412f, 2.9f);
                fronds(r, p, .31f - .014f * i, 2.4f * i, 0x126552);
                auto bloom = p + r.up * (.076f + .055f * std::sin(i)) - r.aim * .046f;
                blossom(r, bloom, .108f, i * .96f, i % 2 ? 0xff82bf : 0xffd267, .81f);
            }
        }
        for (int i = 0; i < 21; ++i) {
            float age = std::fmod(time_ * .081f + i * .618f, 1.f);
            float phase = age * Pi * 5.f + i;
            float x = (i % 2 ? 1.f : -1.f) * (.57f + .084f * std::sin(phase) + .062f * std::cos(i));
            auto p = local(x, .46f - age * .94f, 4.f + .35f * (i % 6));
            auto a = r.side * (.028f * std::cos(phase)) + r.up * .019f,
                 b = r.up * (.021f * std::sin(phase)) - r.side * .021f;
            r.face(p + a, p + b, p - a, 0xff8fcf, .68f);
            r.face(p + a, p - b, p - a, 0xffd9d6, .9f);
        }
        return;
    }

    // Butterflies drift over the flowering verges in daylight.
    if (r.darkness < .6f)
        for (int k = 0; k < 45; ++k) {
            float t = time_ * .73f + k;
            auto p = forward(k * 2.4f) * (4.5f + k % 27) + forward(t) * 1.35f;
            if (!r.visible(p, 2) || distance(p, r.eye) > 16 || townAt(p) >= 0) continue;
            p.y = ground(p.x, p.z) + 1.16f + .51f * std::sin(t * 2);
            auto wing = k % 3 == 0 ? 0xffb51a : k % 3 == 1 ? 0x50e1ff : 0xf58cc7;
            Vec3 spine = right(t) * .09f;
            for (float sign : { 1.f, -1.f }) {
                auto tip = p + normalized(forward(t) * sign * .44f + Up * std::sin(22 * time_ + k)) * .17f;
                r.face(p - spine, p + spine, tip + spine * .6f, wing, .58f);
                r.face(tip - spine, p, tip + spine * .47f, wing, .48f);
            }
        }
}

void Island::tree(Vec3 p, float size, int style)
{
    if (!r.visible(p + Up * (size * 2.6f), 3.7f * size)) return;
    Vec3 v = p - r.eye;
    float front = dot(v, r.aim);
    if (preview_ && front < 7 && std::abs(dot(v, r.side)) < 5) return;
    if (preview_) size *= .72f;
    bool near = front < 18;
    int n = front > 29 ? 5 : 8;
    auto side = forward(style * 1.2f);
    bool cherry = bloom(p) > .45f || (preview_ && p.x < 0);
    float snow = frost(p);
    bool oak = cherry || (style % 4 == 1 && snow < .5f);
    auto wood = cherry ? 0x774255 : 0x824934;
    Vec3 waist = p + (Up * 1.59f + side * .13f) * size;
    auto top = p + (Up * 3.76f - side * .17f) * size;
    r.pole(p - Up * .19f, waist, .49f * size, .32f * size, wood, n);
    r.pole(waist, top, .32f * size, .17f * size, wood, n);
    if (near) {
        for (int i = 0; i < 5; ++i) {
            auto d = forward(i * 2 * Pi / 5 + style);
            auto toe = p + d * .85f * size;
            r.pole(
                p + (Up * .6f + side * .06f) * size, toe - Up * .19f, .23f * size, .08f * size, 0x603c37, 4);
            if (i % 2 && front < 14 && snow < .5f) fronds(r, toe, .43f * size, i, 0x0f5948);
        }
    }
    auto wind = right(style) * (.049f * size * std::sin(time_ * 1.35f + style));
    if (oak) {
        bool amber = style % 12 == 1;
        Color hue = cherry ? 0xf36a9c : amber ? 0xf47c24 : 0x79b838;
        Color deep = cherry ? 0xad2964 : amber ? 0xc13d19 : 0x176641;
        Color sun = cherry ? 0xffcbdd : amber ? 0xffd54e : 0xc4eb5d;
        // Layered boughs with overlapping, scalloped masses of leaves.
        for (int j = 0; j < 6; ++j) {
            auto d = forward(j * 2.46f + style);
            Vec3 q = top + (d * (j ? 1.24f : 0.f) + Up * (j ? -.45f + .35f * (j % 3) : 1.01f)) * size + wind;
            if (j && front < 24) {
                auto elbow = waist + (d * .86f + Up * .52f) * size;
                r.pole(waist, elbow, size * .18f, size * .13f, wood, 5);
                r.pole(elbow, q, size * .14f, size * .09f, wood, 5);
            }
            auto tone = mix(hue, sun, j ? .16f * (j % 3) : .89f);
            float s = (j ? 1.f : 1.23f) * size;
            r.orb(q, Vec3 { 1.32f, .99f, 1.22f } * s, tone, near ? 10 : n, near ? 6 : 4, .08f, style + j);
            if (!near || !r.visible(q, 1.9f * s)) continue;
            for (int i = 0; i < 4; ++i) {
                auto axis = forward(i * 1.57f + style + j);
                auto off = axis * (1.04f * s) + Up * ((i % 2 ? .34f : -.34f) * s);
                auto tint = i % 2 ? mix(tone, sun, .42f) : mix(hue, deep, .36f);
                auto end = q + off;
                r.orb(end, Vec3 { .62f, .49f, .69f } * s, tint, front < 14 ? 10 : 7, 5, .07f, i);
                if (front < 13 && dot(axis, r.aim) < -.35f) {
                    auto origin = end + axis * (.57f * s);
                    auto petal = cherry ? 0xffdae5 : sun;
                    for (int k = 0; k < 3; ++k) {
                        auto offset = right(k * 2.1f) * .141f + Up * (.119f * std::cos(k * 2.1f));
                        auto bud = origin + offset * s;
                        r.orb(bud, Vec3 { .075f, .081f, .069f } * s, petal, 5, 3, .38f);
                    }
                }
            }
        }
        // Paper lanterns mark the cherry grove and the old amber trees.
        if (front < 27 && (amber || cherry || style % 5 == 0)) {
            for (float sign : { -1.f, 1.f }) {
                auto hook = waist + side * (1.18f * size * sign) + Up * (1.78f * size);
                auto bob = hook - Up * (1.74f * size) + wind * 1.29f;
                r.pole(hook, bob, .019f * size, .019f * size, 0x6a2842, 4);
                r.pole(
                    bob - Up * .32f * size, bob + Up * .32f * size, .145f * size, .145f * size, 0x792d3b, 7);
                r.orb(bob, Vec3 { .215f, .31f, .215f } * size, 0xff952a, 8, 5, .9f);
                r.pole(bob - Up * .05f * size, bob + Up * .06f * size, .222f * size, .222f * size, 0xffdf99,
                    8, 1);
                r.sparkle(bob, 0xff9137, .93f * size, 48 + int(136.f * r.darkness));
            }
        }
    } else {
        Color pine = style % 3 ? 0x08734c : 0x076463;
        for (int j = 0; j < 4; ++j) {
            Vec3 base = p + Up * (1.62f + j * .85f) * size + wind * (.36f * j);
            float radius = (1.88f - j * .36f) * size;
            Color tint = mix(pine, style % 3 ? 0x9adb38 : 0x3aca93, j * .22f);
            auto tip = base + Up * ((j == 3 ? 2.05f : 1.88f) * size);
            Vec3 old { }, prev { }, last { };
            for (int k = 0; k <= n * 2; ++k) {
                auto f = forward(style + j * .53f + k * Pi / n);
                auto b = base + f * radius * (k % 2 ? .67f : 1.f) + Up * (k % 2 ? .15f : -.15f) * size;
                auto edge = base + f * radius * (k % 2 ? .53f : .79f) + Up * (k % 2 ? .41f : .21f) * size;
                auto t = base + f * radius * .39f + Up * (.91f * size);
                if (k) {
                    Color shade = mix(tint, 0x004b4d, .27f);
                    auto mid = mix(tint, 0xb6edfb, snow);
                    auto lit = mix(mix(tint, 0x9ce054, .22f), 0xffffff, snow);
                    r.face(old, last, edge, shade);
                    r.face(old, edge, b, shade);
                    r.face(last, prev, t, mid);
                    r.face(last, t, edge, mid);
                    r.face(prev, tip, t, lit);
                    r.face(old, b, base - Up * .08f, 0x114947);
                }
                old = b;
                prev = t;
                last = edge;
            }
        }
    }
}

void Island::rock(Vec3 p, float s)
{
    float snow = frost(p);
    r.orb(p + Up * .32f * s, Vec3 { 1, .82f, .9f } * s, 0x65779a, 7, 4, 0, p.x);
    auto lichen = mix(0x508553, 0xf5fbff, snow);
    if (distance(p, r.eye) < 21) {
        r.orb(p + Vec3 { -.108f, .98f, .02f } * s, Vec3 { .64f, .22f, .55f } * s, lichen, 7, 4, .04f, p.x);
        if (snow < .46f) fronds(r, p + Vec3 { .12f, 1.12f, .14f } * s, s * .22f, p.z, 0x40773b);
    }
    r.orb(p + Vec3 { .61f, .17f, .55f } * s, Vec3 { .46f, .5f, .46f } * s, 0x56667f, 5, 4);
    if (distance(p, r.eye) < 21)
        r.orb(p + Vec3 { -.6f, .15f, .55f } * s, Vec3 { .48f, .32f, .43f } * s, 0x94a0a3, 5, 3);
}

void Island::crystal(Vec3 p, float s)
{
    r.orb(p + Up * .1f, Vec3 { .95f, .38f, .87f } * s, 0x495273, 7, 4);
    for (int i = -1; i <= 1; ++i) {
        Vec3 base = p + Vec3 { i * .33f, .16f, i * .21f } * s;
        Vec3 joint = base + Vec3 { i * .24f, (i ? .82f : 1.45f), i * .13f } * s;
        Vec3 tip = joint + normalized(joint - base) * s * .49f;
        float radius = (i ? .28f : .38f) * s;
        // An irregular cut gives long reflections down the faces of the ore.
        constexpr Color faces[] = { 0x118adb, 0x5be7ef, 0x236ac9, 0x00b6e0, 0x96fcff, 0x1ac3dd };
        Vec3 old { }, prev { };
        for (int j = 0; j <= 6; ++j) {
            auto side = forward(j * Pi / 3 + i * .82f + p.z) * radius;
            Vec3 a = base + side * .72f, b = joint + side - Up * (s * .095f * (j % 2));
            if (j) {
                auto tint = faces[j - 1];
                r.face(old, prev, a, mix(tint, 0x3f269b, .53f), .25f);
                r.face(prev, b, a, tint, .41f);
                r.face(prev, b, tip, mix(tint, Ivory, .52f), .6f);
            }
            old = a;
            prev = b;
        }
        auto energy = .56f + .44f * std::sin(time_ * 2 + p.x + i * 3);
        r.sparkle(tip, 0x5cecff, (.45f + .56f * energy) * s, 112 + int(94 * energy), !i);
        if (!i && distance(p, r.eye) < 15) {
            for (int j = 0; j < 5; ++j) {
                auto age = std::fmod(.37f * time_ + .2f * j, 1.f);
                auto gem = base + (forward(j * 2.4f + age) * .64f + Up * (1.8f * age)) * s;
                r.sparkle(gem, Aqua, .17f, int(187 * std::sin(age * Pi)), true);
            }
        }
    }
}

void Island::fruit(Vec3 p, float s, bool gold)
{
    float bob = .095f * std::sin(time_ * 3.f + p.z);
    p += Up * ((.87f + bob) * s);
    auto color = gold ? 0xffb310 : 0xf62339;
    auto direction = normalized(r.eye - p);
    if (distance(p, r.eye) < 16) {
        // A broad shoulder, dimple and gently tapered base around the stem.
        struct Ring {
            float radius, height, slope;
        };
        constexpr Ring rings[] = { { .001f, -.43f, -.98f }, { .25f, -.48f, -.88f }, { .43f, -.31f, -.58f },
            { .548f, .01f, -.06f }, { .55f, .19f, .19f }, { .47f, .42f, .7f }, { .27f, .51f, .97f },
            { .001f, .37f, .81f } };
        Vec3 last[17] { }, normals[17] { };
        for (int j = 0; j < 8; ++j) {
            Vec3 a { }, b { }, na { }, nb { };
            auto [radius, h, slope] = rings[j];
            float plane = std::sqrt(1 - slope * slope);
            for (int k = 0; k <= 16; ++k) {
                float angle = k * Pi / 8;
                auto d = forward(angle);
                auto v = p + (d * (radius * (1 + .036f * std::cos(angle * 5))) + Up * h) * s;
                auto n = d * plane + Up * slope;
                if (j && k) {
                    r.smoothFace(a, v, b, na, n, nb, color, .23f);
                    r.smoothFace(a, last[k], v, na, normals[k], n, color, .23f);
                }
                a = last[k];
                na = normals[k];
                b = last[k] = v;
                nb = normals[k] = n;
            }
        }
    } else
        r.orb(p, Vec3 { .55f, .53f, .53f } * s, color, 10, 6, .19f);
    r.pole(p + Up * .41f * s, p + Vec3 { .08f, .78f, .02f } * s, .067f * s, .04f * s, 0x693c21, 6);
    Vec3 tip = p + Vec3 { .06f, .62f, 0 } * s;
    Vec3 leaf = tip + (r.side * .48f + Up * .2f) * s;
    r.face(tip, tip + (Up * .29f + r.side * .23f) * s, leaf, 0x85cd30, .4f);
    r.face(tip, tip + (r.side * .21f - Up * .045f) * s, leaf, 0x4ca834, .4f);
    Vec3 glint = p + direction * (.48f * s) + r.up * .22f * s - r.side * .19f * s;
    r.orb(glint, Vec3 { .075f, .092f, .07f } * s, 0xffefca, 6, 4, 1);
    r.sparkle(p, gold ? Gold : 0xff674a, 1.27f * s, gold ? 114 : 58);
    for (int j = 0; j < 3; ++j) {
        float angle = time_ * 1.4f + j * 2.09f;
        auto offset = (.77f * forward(angle) + Up * (.24f + .4f * std::sin(angle * 2))) * s;
        r.sparkle(p + offset, Gold, .34f * s, 132, true);
    }
}

void Island::fire(Vec3 p, float s)
{
    for (int i = 0; i < 9; ++i) {
        Vec3 q = p + .8f * s * forward(i * .698f);
        r.orb(q + Up * .14f, { .32f, .25f, .33f }, 0x5c5358, 5, 3);
    }
    for (int j = 0; j < 5; ++j) {
        auto off = forward(j * 1.257f) * s;
        r.pole(p + off * .69f + Up * .08f, p + .19f * off + Up * .72f, .14f, .14f, 0x8f4824, 6);
        Vec3 base = p + off * .28f + Up * .16f;
        Vec3 tip = base + Up * (.92f + .34f * std::sin(time_ * 8 + j)) + .18f * off;
        r.pole(base, tip, .29f * s, 0, 0xff5415, 5, 1);
        r.pole(base + .13f * off, tip - Up * .31f, .18f * s, 0, 0xffdf38, 6, 1);
        float t = std::fmod(time_ * .88f + j * .2f, 1.f);
        r.sparkle(tip + Up * t * 1.5f + off * (t * .5f), Gold, .18f, 185, true);
    }
    r.pole(p + Up * .21f, p + Up * (1.68f + .27f * std::sin(time_ * 10)), .45f, 0, 0xffcc42, 8, 1);
    for (int j = 0; j < 13; ++j) {
        float phase = j * 2.41f;
        float t = std::fmod(time_ * .48f + j * .073f, 1.f);
        auto ember =
            p + Up * (.69f + t * 2.4f) + forward(phase) * (.36f + .53f * t) + right(0) * (.66f * t * t);
        auto off = Up * (.09f * (1 - t));
        r.face(ember - off, ember + off, ember + r.side * .034f, 0xffc63e, 1);
        r.sparkle(ember, 0xff882f, .24f, int(195 * (1 - t)));
    }
    r.sparkle(p + Up * .94f, 0xff963e, 3.3f, 211);
}

void Island::snake(const std::vector<Vec3>& body, float yaw, bool shield, bool hit)
{
    const bool range = r.isRange();
    const Vec3 f = forward(yaw), x = right(yaw);
    const Vec3 head = body.front() + Up * ((preview_ ? 0.f : .27f) + (range ? .035f * std::sin(time_ * 2.5f) : 0.f));
    const Color skin = hit ? 0xff9754 : suit_.scales;
    const Color belly = suit_.belly;
    constexpr int sides = 20;
    std::array<Vec3, sides> prev { }, ring { }, normal { }, lastNormal { };
    // Parallel-transport the rings down the actual trail. A single connected
    // tapered skin bends with the terrain, including the arc of each leap.
    Vec3 lateral = x;
    for (size_t i = 0; i < body.size(); ++i) {
        Vec3 center = i == 0 ? head : body[i];
        Vec3 direction = normalized(body[i ? i - 1 : 0] - body[std::min(body.size() - 1, i + 1)]);
        Vec3 top = normalized(cross(lateral, direction));
        if (length(top) < .1f) top = Up;
        lateral = normalized(cross(direction, top));
        const bool inverted = dot(top, Up) < -.05f;
        if (inverted) {
            lateral = -lateral;
            top = -top;
        }
        float ratio = float(i) / body.size();
        float radius = .435f * (1 - .26f * ratio) * std::min(1.f, (body.size() - 1 - i) * .24f);
        if (i < 2) radius = .42f;
        for (int k = 0; k < sides; ++k) {
            float t = k * 2 * Pi / sides;
            normal[k] = top * std::cos(t) + lateral * std::sin(t);
            ring[k] = center + radius * normal[k];
        }
        if (i > 0) {
            // A vertical bend can flip the local up vector. Realign the old
            // ring before joining it, or every face goes through the neck.
            if (inverted) {
                std::rotate(prev.begin(), prev.begin() + sides / 2, prev.end());
                std::rotate(lastNormal.begin(), lastNormal.begin() + sides / 2, lastNormal.end());
            }
            for (int k = 0; k < sides; ++k) {
                const int j = (k + 1) % sides;
                int arc = std::min(k, sides - k - 1);
                Color tone = arc >= 6 ? belly : arc >= 4 ? suit_.flank : skin;
                if (arc == 5) tone = mix(belly, suit_.flank, .5f);
                if (arc >= 6 && i % 2) tone = mix(tone, 0xe2a669, .12f);
                // Mirror the triangles on either side of the spine to form
                // tapered, two-tone diamond scales that follow the curve.
                float emission = preview_ ? .53f : .12f + .14f * r.darkness;
                int stamp = i % 4;
                bool flip = k >= sides / 2;
                auto section = [&](bool high) {
                    if (range) return tone;
                    if (arc == 3 && stamp == 2) return suit_.highlight;
                    if (arc >= 3) return tone;
                    if (stamp == 0 && arc == 0) return high ? suit_.highlight : suit_.spots;
                    if (stamp == 1 && arc == 0) return high ? suit_.spots : suit_.highlight;
                    if (stamp == 0 && (arc < 2 || high)) return suit_.spots;
                    if (stamp == 1 && (arc < 2 || !high)) return suit_.spots;
                    return tone;
                };
                int a = flip ? j : k, b = flip ? k : j;
                if (stamp == 1) std::swap(a, b);
                r.smoothFace(prev[a], prev[b], ring[b], lastNormal[a], lastNormal[b], normal[b],
                    section(stamp == 1), emission);
                r.smoothFace(prev[a], ring[b], ring[a], lastNormal[a], normal[b], normal[a],
                    section(stamp != 1), emission);
            }
            // Each scale follows the same two transported rings as the skin.
            // Fade between its four rim points and a raised, polished keel.
            // Limit fine geometry to the part of the trail visible up close.
            if (range && i >= 2 && radius > .21f && distance(center, r.eye) < 15.f && r.visible(center, 1.f)) {
                for (int k : { 0, 2, 4, 16, 18 }) {
                    int left = (k + sides - 1) % sides, right = (k + 1) % sides;
                    Vec3 n = normalized(lastNormal[k] + normal[k]);
                    if (dot(n, r.eye - center) < 0) continue;
                    Vec3 a = prev[k] + lastNormal[k] * .007f;
                    Vec3 b = ring[k] + normal[k] * .009f;
                    float arc = k ? .44f : .34f;
                    auto rim = [&](int j) {
                        return prev[j] + (ring[j] - prev[j]) * arc + (normal[j] + lastNormal[j]) * .006f;
                    };
                    auto l = rim(left), h = rim(right);
                    auto crest = a + (b - a) * .39f + n * .024f;
                    bool mark = !k || (k % 4 && i % 3 == 0);
                    Color base = mark ? mix(suit_.spots, skin, .14f) : mix(skin, suit_.flank, .36f);
                    float sheen = .5f + .5f * std::cos(.83f * i - 2.3f * time_ + dot(n, r.aim));
                    Color tip = mix(suit_.highlight, 0xfaffea, .11f + .24f * sheen);
                    Color gleam = mix(base, tip, mark ? .32f : .54f);
                    float light = preview_ ? .54f : .28f;
                    r.tintedFace(a, l, crest, base, base, gleam, light);
                    r.tintedFace(a, h, crest, base, base, gleam, light);
                    r.tintedFace(b, l, crest, gleam, base, gleam, light);
                    r.tintedFace(b, h, crest, tip, base, gleam, light);
                    if (k == 0 && i % 3 == 0) {
                        Vec3 point = crest + (b - crest) * .64f + n * .01f;
                        r.tintedFace(crest + (l - crest) * .43f, crest + (h - crest) * .43f,
                            point, tip, tip, 0xfff4b9, .74f);
                    }
                }
            }
        }
        prev = ring;
        lastNormal = normal;
    }
    auto local = [&](float across, float rise, float ahead) {
        return head + x * across + Up * rise + f * ahead;
    };
    auto ball = [&](Vec3 p, Vec3 size, Color color, float glow = .17f, int n = 14) {
        r.orb(p, size, color, n, n / 2,
            preview_ ? std::max(glow, .58f) : glow + (1 - glow) * .12f * r.darkness, yaw);
    };
    int detail = preview_ ? 32 : (range && distance(head, r.eye) < 4.8f ? 26 : 18);
    ball(local(0, 0, 0), { .81f, .708f, .82f }, skin, .19f, detail);
    ball(local(0, -.22f, .33f), { .75f, .46f, .85f }, belly, .35f, detail);
    ball(local(0, -.05f, .49f), { .743f, .415f, .77f }, skin, .2f, detail);
    for (int sign : { -1, 1 }) {
        ball(local(.23f * sign, .102f, 1.168f), { .042f, .061f, .047f }, 0x25412b);
        float blink = std::fmod(time_ + .5f, 4.3f);
        float open = .12f + .88f * clamp01(std::abs(blink - 2.65f) * 13);
        Vec3 eye = local(.506f * sign, .344f, .394f);
        ball(eye - f * .105f, { .315f, .356f, .269f }, skin, .2f, detail);
        if (range) {
            if (dot(normalized(r.eye - head), f) < -.76f) continue;
            // The iris sits a little in front of the limbal ring. Offset the
            // pupil upwards to leave a turquoise crescent under the gaze.
            float phase = std::fmod(time_ + .41f, 6.7f);
            float blinkAt = std::min(
                { std::abs(phase - 2.47f), std::abs(phase - 5.8f), std::abs(phase - 6.1f) });
            open = .045f + .955f * smooth((blinkAt - .016f) * 9.f);
            Vec3 gaze = x * (.025f * std::sin(1.75f * time_) - .012f * sign)
                + Up * (.016f * open * std::cos(2.3f * time_));
            Vec3 pupil = eye + f * .115f + gaze;
            ball(eye, { .286f, .32f * open, .262f }, 0xfcfff3, .48f, detail);
            ball(pupil, { .25f, .30f * open, .224f }, 0x131735, .39f, detail);
            if (open > .12f) {
                ball(pupil + f * .028f - Up * (.012f * open), { .232f, .265f * open, .224f }, 0x007e88, .61f, detail);
                ball(pupil + f * .051f - Up * (.048f * open), { .204f, .219f * open, .21f }, 0x28d8bc, .72f, detail);
                ball(pupil + f * .079f + Up * (.039f * open), { .204f, .228f * open, .212f }, 0x10132f, .28f, detail);
                Vec3 shine = pupil + f * .259f + Up * (.114f * open) + x * .058f;
                ball(shine, { .078f, .081f * open, .074f }, 0xfffefa, 1);
                ball(pupil + f * .248f + Up * (.059f * open) + x * .142f,
                    { .023f, .024f * open, .024f }, 0xecffff, 1, 8);
                ball(pupil + f * .26f - Up * (.062f * open) - x * .077f,
                    { .035f, .035f * open, .035f }, 0xfff2bf, 1, 10);
                if (open > .85f) r.sparkle(shine + f * .068f, 0xffffff, .137f, 78);
            }
            // Tiny sunlit freckles follow the curved cheek.
            ball(local(sign * .673f, -.094f, .746f), { .073f, .079f, .135f }, 0xff8270, .64f);
            ball(local(sign * .707f, -.068f, .806f), { .017f, .02f, .026f }, 0xffdbab, .87f, 8);
            for (int j = 0; j < 3; ++j) {
                auto spot = local(sign * (.675f - .05f * j), .048f + .049f * (j % 2), .751f + .106f * j);
                ball(spot, { .028f, .023f, .039f }, 0xfff7bc, .73f, 8);
            }
            continue;
        }
        ball(eye, { .286f, .32f * open, .262f }, 0xfcfff3, .35f, detail);
        Vec3 pupil = eye + f * .112f + x * (.017f * sign + .014f * std::sin(time_ * 1.5f));
        ball(pupil, { .245f, .302f * open, .219f }, 0x102038, .28f, detail);
        ball(pupil + f * .022f - Up * .011f, { .222f, .274f * open, .216f }, 0x17837d, .46f, detail);
        ball(pupil + f * .053f + Up * (.025f * open), { .195f, .236f * open, .214f }, 0x0a1023, .2f, detail);
        if (open > .5f) {
            ball(pupil + Up * .124f + f * .232f + x * .058f, { .078f, .078f, .073f }, 0xffffff, 1);
            ball(pupil + f * .231f - Up * .044f - x * .08f, { .034f, .034f, .034f }, 0xfff5b9, 1);
        }
        ball(local(sign * .704f, -.085f, .61f), { .063f, .077f, .153f }, 0xff9481, .5f);
        for (int j = 0; j < 3; j++) {
            auto spot = local(sign * (.692f - .04f * j), .043f + .049f * (j % 2), .727f + .093f * j);
            ball(spot, { .028f, .028f, .041f }, suit_.highlight, .48f, 8);
        }
        ball(local(sign * .34f, .46f, -.46f), { .095f, .07f, .081f }, suit_.flank);
        ball(local(sign * .235f, .59f, -.373f), { .078f, .044f, .071f }, suit_.highlight);
    }
    if (range) {
        // Keep the head markings flush to the ellipsoid even in close-up.
        auto patch = [&](float across, float height, float width, float size, int side, Color base) {
            auto point = [&](float u, float v, float rim) {
                float px = across + width * u, py = height + size * v;
                float d = .82f * std::sqrt(std::max(0.f, 1 - sq(px / .81f) - sq(py / .708f)));
                return local(px, py, side * (d + rim));
            };
            Vec3 crest = point(0, 0, .029f);
            for (int k = 0; k < 10; ++k) {
                auto edge = [&](int i) {
                    float t = 2 * Pi * i / 10;
                    return point(std::sin(t) * (.82f + .25f * std::cos(t)), std::cos(t), .01f);
                };
                r.tintedFace(edge(k), edge(k + 1), crest, base, base, mix(base, Ivory, .34f), .46f);
            }
        };
        for (int sign : { -1, 1 }) {
            patch(sign * .313f, .398f, .083f, .079f, -1, suit_.flank);
            patch(sign * .445f, .301f, .059f, .053f, -1, suit_.highlight);
            patch(sign * .15f, .492f, .054f, .058f, 1, suit_.highlight);
        }
        patch(0, .506f, .103f, .114f, -1, suit_.spots);
        patch(0, .296f, .129f, .145f, -1, suit_.flank);
        patch(0, .55f, .092f, .082f, 1, mix(suit_.highlight, 0xfff6ab, .65f));
    }
    for (int i = -8; i < 8; ++i) {
        auto lip = [&](float k) {
            float u = .072f * k, v = -.234f + .0016f * k * k;
            float front = .49f + .77f * std::sqrt(std::max(0.f, 1 - sq(u / .743f) - sq((v + .05f) / .415f)));
            return local(u, v, front + .007f);
        };
        r.pole(lip(i), lip(i + 1), .017f, .017f, 0x431a27, 6);
    }
    if (range) {
        // Two quick flicks, then a pause. Sweep a flexible fork through a
        // shallow arc instead of stretching the tips out of the smile.
        float phase = std::fmod(time_ + .27f, 2.81f);
        float reach = smooth(phase / .24f) * smooth((1.74f - phase) / .32f)
            * (.69f - .24f * std::cos(8.6f * phase));
        if (reach > .055f) {
            auto point = [&](float t) {
                float u = t * reach;
                return local(.083f * std::sin(5.5f * time_) * u, -.232f - .153f * u
                    + (.125f + .129f * std::sin(9.f * time_)) * u * u, 1.151f + .77f * u);
            };
            Vec3 fork = point(0);
            for (int i = 1; i <= 7; ++i) {
                Vec3 p = point(i / 7.f);
                r.pole(fork, p, .063f - i * .003f, .06f - i * .003f, mix(0xc21445, 0xff6687, i / 7.f), 8, .47f);
                fork = p;
            }
            for (int sign : { -1, 1 }) {
                Vec3 joint = point(1.14f) + x * (.053f * sign * reach);
                Vec3 tip = point(1.26f) + x * (.137f * sign * reach);
                r.pole(fork, joint, .04f, .028f, 0xff567d, 7, .51f);
                r.pole(joint, tip, .028f, .005f, 0xff8b98, 6, .54f);
            }
        }
    } else {
        float reach = preview_ ? .58f + .14f * std::sin(time_ * 4) : .24f + .31f * std::sin(time_ * 4);
        if (reach > 0) {
            Vec3 tail = local(0, -.24f, 1.12f),
                 tip = local(.02f, -.26f + .042f * std::cos(time_ * 5), 1.18f + reach);
            r.pole(tail, tip, .05f, .039f, 0xfc3f65, 6, .37f);
            for (int sign : { -1, 1 })
                r.pole(tip, tip + f * .15f + x * (.091f * sign), .034f, .007f, 0xff3959, 5, .43f);
        }
    }

    Vec3 neck = body[1] + (head - body[1]) * .12f;
    Vec3 scarf = normalized(head - body[1]);
    if (range && body.size() > 2) {
        neck = body[1] + (body[2] - body[1]) * .56f;
        scarf = normalized(head - body[2]);
        r.pole(neck - scarf * .182f, neck - scarf * .114f, .497f, .512f, Gold, 20, .52f);
    }
    r.pole(neck - scarf * .12f, neck + scarf * .22f, .49f, .535f, mix(suit_.scarf, Ink, .28f), 16, .22f);
    r.pole(neck, neck + scarf * .19f, .534f, .555f, suit_.scarf, 16, .2f);
    ball(neck - x * .45f + Up * .05f, { .22f, .2f, .21f }, suit_.scarf, .2f);
    for (int sign : { -1, 1 }) {
        if (range) {
            // Let the trailing ribbons roll in the wind. A folded centre seam
            // and narrow woven edge stay visible from the chase camera.
            auto ribbon = [&](float t) {
                float wind = std::sin(time_ * 5.7f - t * 6.8f + .48f * sign);
                return neck - x * (.425f + t * (preview_ ? .89f : .65f) + .093f * t * wind)
                    - f * (t * (1.24f + .16f * sign))
                    + Up * (.069f + t * (.195f * sign + .295f) + .136f * wind * t);
            };
            auto width = [&](float t) {
                float roll = .66f + .42f * std::sin(time_ * 4 - t * 5);
                return (Up * std::cos(roll) + x * std::sin(roll)) * (.16f - .04f * t);
            };
            Color red = suit_.scarf, bright = mix(red, 0xffdebc, .24f), dim = mix(red, Ink, .4f);
            Vec3 m = ribbon(0), w = width(0), a = m - w, b = m + w;
            for (int i = 1; i <= 12; ++i) {
                float t = i / 12.f;
                Vec3 w2 = width(t), q = ribbon(t);
                Vec3 c = q - w2, d = q + w2;
                q -= f * (i == 12 ? -.142f : .041f);
                r.tintedFace(a, m, q, dim, red, red, .31f);
                r.tintedFace(a, c, q, dim, dim, red, .31f);
                r.tintedFace(b, m, q, red, bright, bright, .4f);
                r.tintedFace(b, d, q, red, red, bright, .4f);
                r.pole(b, d, .012f, .012f, Gold, 5, .63f);
                a = c;
                b = d;
                m = q;
            }
            continue;
        }
        auto flap = [&](float t) {
            return neck - x * (.44f + t * (preview_ ? .98f : .47f)) - f * (t * 1.12f)
                + Up * (.04f + t * (.24f * sign + .26f) + .085f * std::sin(time_ * 5 - t * 6) * t);
        };
        for (int i = 0; i < 7; ++i) {
            Vec3 a = flap(i / 7.f), b = flap((i + 1) / 7.f);
            Vec3 w = Up * .106f + x * .054f;
            Vec3 w2 = i == 6 ? w * .19f : w;
            r.face(a - w, a + w, b + w2, mix(suit_.scarf, Ink, .1f), .24f);
            r.face(a - w, b - w2, b + w2, suit_.scarf, .22f);
        }
    }
    auto clasp = neck - x * .618f + Up * .067f;
    ball(clasp, { .122f, .129f, .122f }, Gold, .69f, 10);
    ball(clasp + normalized(r.eye - clasp) * .068f, { .081f, .086f, .081f }, 0x4cefc1, .74f, 10);
    // The first outfit grows a little pair of windblown seed leaves. Build
    // each from its midrib so the tips lag the head and the bases stay put.
    if (range && suit_.trim == Trim::Plain && form_ == Form::Hatchling) {
        Vec3 stem = local(.018f * std::sin(time_ * 3.5f), .842f, -.126f);
        r.pole(local(0, .64f, -.06f), stem, .045f, .034f, 0x297e38, 8, .37f);
        for (int sign : { -1, 1 }) {
            Vec3 prevL = stem, prevR = stem, mid = stem;
            for (int k = 1; k <= 7; ++k) {
                float t = k / 7.f;
                float arc = 4 * t * (1 - t), width = .15f * std::sqrt(arc);
                float sway = .045f * std::sin(4 * time_ + sign - 1.6f * t);
                Vec3 p = stem + x * ((.387f + .057f * sign) * t * sign)
                    + Up * ((.156f + .096f * sign + sway) * t + .085f * arc) - f * (.19f * t);
                Vec3 l = p - (Up * .86f - f * .72f) * width, h = p + (Up * .62f - f * .94f) * width;
                Color light = mix(0x1fd37d, 0xd6ff61, t), dark = mix(0x096f4c, 0x56de59, t);
                r.tintedFace(prevL, mid, l, dark, light, dark, .44f);
                r.tintedFace(l, mid, p, dark, light, light, .47f);
                r.tintedFace(prevR, mid, h, dark, light, dark, .44f);
                r.tintedFace(h, mid, p, light, light, dark, .47f);
                r.pole(mid, p, .017f * (1.2f - t), .016f * (1.2f - t), 0xebff95, 5, .6f);
                prevL = l;
                prevR = h;
                mid = p;
            }
        }
    }
    headpiece(r, head, yaw, suit_);
    drawForm(r, head, body, yaw, form_, ascended_, time_);
    if (shield) {
        for (int j = 0; j < 7; ++j) {
            auto a = j * .898f + time_ * 2.1f;
            auto p = head + forward(a) * 1.03f + Up * (.28f + .29f * std::sin(2 * a));
            r.orb(p, { .07f, .097f, .07f }, 0x92ffff, 5, 2, 1);
            r.sparkle(p, Aqua, .36f, 124);
        }
    }
}

void Island::wolf(const Wolf& w)
{
    Vec3 f = forward(w.yaw), x = right(w.yaw);
    float run = time_ * 10 + w.pos.x;
    Vec3 p = w.pos + Up * (.66f + .08f * std::sin(run * 2));
    auto part = [&](Vec3 center, Vec3 size, Color tint) { r.orb(center, size, tint, 7, 5, .14f, w.yaw); };
    part(p, { .45f, .46f, .95f }, 0x423855);
    part(p + f * .52f + Up * .18f, { .54f, .62f, .6f }, 0x766682);
    Vec3 face = p + f * .94f + Up * .41f;
    part(face, { .46f, .42f, .48f }, 0x433b57);
    part(face + f * .36f - Up * .16f, { .31f, .19f, .42f }, 0xc0b1ac);
    part(face + f * .71f - Up * .1f, { .17f, .13f, .19f }, Ink);
    for (int side : { -1, 1 }) {
        Vec3 ear = face + x * (.29f * side) + Up * .21f;
        r.pole(ear, ear + x * (.05f * side) + Up * .48f, .21f, 0, 0x352947, 4);
        Vec3 eye = face + f * .388f + x * (.248f * side) + Up * .054f;
        r.orb(eye, { .096f, .064f, .067f }, 0xff431c, 6, 3, 1);
        r.sparkle(eye, 0xff5422, .47f, 188);
        for (int leg : { -1, 1 }) {
            Vec3 root = p + x * (.25f * side) + f * (.53f * leg);
            Vec3 foot = root + f * (.26f * side * leg * std::sin(run));
            foot.y = w.pos.y + .08f + .14f * std::max(0.f, std::cos(run) * side * leg);
            r.pole(root, foot, .185f, .112f, 0x32283e, 5);
            part(foot, { .15f, .11f, .21f }, 0x221d36);
        }
    }
    auto tail = p - f * 1.45f + Up * .51f + x * (.17f * std::sin(run));
    r.pole(p - f * .66f, tail, .09f, .24f, 0x5c526d, 6);
    r.pole(tail, tail - f * .29f + Up * .16f, .24f, .01f, 0xb5a6bf, 6);
}

void Island::shadows(const Survival& game)
{
    for (const auto& node : game.nodes) {
        auto p = node.pos;
        if (!r.visible(p, 3)) continue;
        float s = node.size;
        if (node.kind == Kind::Tree) {
            r.disc(p + Vec3 { 1.33f, 0, -.58f } * s, 2.48f * s, 1.69f * s, 0x09273d, 42);
            r.disc(p + Vec3 { 1.4f, 0, -.65f } * s, 2.16f * s, 1.48f * s, 0x072942, 78);
            r.disc(p, .88f * s, .79f * s, 0x102137, 102);
        } else {
            float size = node.radius;
            r.disc(p + Vec3 { size * .31f, 0, 0 }, size * 1.16f, size, 0x142538, 94);
        }
    }
    if (!preview_) {
        for (auto p : game.body) {
            r.disc(p + Vec3 { .21f, 0, -.08f }, .67f, .59f, 0x14262d, 48);
            r.disc(p + Vec3 { .14f, 0, -.06f }, .57f, .48f, 0x14262d, 87);
        }
        for (const auto& w : game.wolves)
            r.disc(w.pos, 1, .7f, 0x171031, 126);
    }
    for (const auto& camp : game.fires) {
        for (int k = 0; k < 42; ++k) {
            auto q = camp.pos + forward(k * Pi / 21) * FireRadius;
            q.y = ground(q.x, q.z) + .103f;
            r.sparkle(q, Gold, .18f, 163, true);
        }
    }
}

void Island::effect(Event type, Vec3 pos, float t)
{
    auto color = type == Event::Hatch                 ? 0xd98fff
        : type == Event::Mine || type == Event::Glide ? Aqua
        : type == Event::Hit                          ? Coral
                                                      : Gold;
    bursts_.push_back({ pos, t, color });
}

void Island::particles()
{
    std::erase_if(bursts_, [&](const Burst& b) { return time_ - b.time > 1; });
    for (const auto& b : bursts_) {
        float t = time_ - b.time;
        for (int k = 0; k < 23; ++k) {
            auto center = b.p + forward(k * 2.4f) * (t * (1.2f + .45f * (k % 5)))
                + Up * t * (3.f + .68f * (k % 6) - 6 * t);
            r.sparkle(center, b.color, .25f * (1 - t), 190, true);
        }
    }
    // Falling petals and ice crystals stay in world space as the camera turns.
    for (int i = 0; i < 510; ++i) {
        float season = i % 2 ? 1.f : -1.f;
        Vec3 p { season * (12.f + std::fmod(i * 11.563f, 24.f)), 0, std::fmod(i * 23.19f, 63.f) - 31.5f };
        p.x += .74f * std::sin(time_ + i);
        p.y = ground(p.x, p.z) + 7 - std::fmod(time_ * (.59f + .17f * (i % 3)) + i * 2.146f, 7.f);
        if (!r.visible(p, .2f) || distance(p, r.eye) > 29) continue;
        if (season > 0)
            r.sparkle(p, 0xd8ffff, .119f, 142);
        else {
            Vec3 edge = forward(time_ * 3 + i) * .098f;
            r.face(p - edge, p + r.side * .082f + Up * .04f, p + edge, 0xffacca, .6f);
        }
    }
    for (int i = 0; i < 97; ++i) {
        Vec3 p = forward(i * 2.4f) * (6.f + i % 31) + Up * (1.85f + i % 4 + std::sin(time_ + i));
        if (r.visible(p, .3f))
            r.sparkle(p, 0xffff99, .19f + .06f * std::sin(time_ * 2 + i), int(74 + 131 * r.darkness), true);
    }
}

void Island::showcase()
{
    float sway = std::sin(time_ * 1.9f);
    std::vector<Vec3> body { { 1.64f + .075f * sway, 3.12f + .05f * sway, 11.62f }, { 1.77f, 2.65f, 11.26f },
        { 1.82f, 2.24f, 11.04f }, { 1.58f, 1.93f, 10.9f } };
    for (int i = 0; i <= 37; ++i) {
        float t = i * .24f;
        float rad = .98f + t * .082f;
        float x = 1.56f - rad * std::sin(t), z = 11.76f - rad * .75f * std::cos(t);
        body.push_back({ x, ground(x, z) + .4f + .29f * clamp01(1 - t / 6), z });
    }
    for (auto point : body)
        r.disc(point, .46f, .44f, 0x182a25, 68);
    snake(body, -2.37f + .067f * std::sin(time_), false, false);
    starGem(r, { -.15f, 2.67f + .06f * sway, 11.9f }, .46f, time_);
    skywhale(r, { .12f + .055f * sway, 3.78f + .088f * std::sin(2.3f * time_), 10.74f }, 2.62f, .52f, time_,
        true, .68f);
    crystal(onGround(3.3f, 12.1f), .73f);
}

void Island::draw(const Survival& game, float time, float yaw, float zoom, bool preview, std::size_t outfit,
    const PhotoLens* lens, int market, Form previewForm, bool ascended, const SkyRush* rush,
    const FlightRecord* ghost, bool nori, const Whalesong* story, bool tavi)
{
    suit_ = Outfits.at(outfit);
    form_ = preview ? previewForm : game.realm.form;
    ascended_ = preview ? ascended : game.realm.ascended;
    applyForm(suit_, form_, ascended_);
    time_ = time;
    preview_ = preview;
    float night = preview ? .82f : nightLevel(game.phase());
    float dusk = preview ? .74f : smooth((game.phase() - 31) / 10) * smooth((49 - game.phase()) / 7);
    auto f = forward(lens ? lens->yaw : yaw);
    Vec3 p = game.head();
    p.y = ground(p.x, p.z) + .61f + (p.y - ground(p.x, p.z) - .48f) * .28f;
    if (story && story->flying()) {
        p = game.head();
        r.begin(p - f * 9.f + Up * 4.55f, p + f * 5.5f - Up * 1.1f, 66, night, dusk);
    } else if (preview) {
        r.begin({ -.17f + .07f * std::sin(time * .3f), 3.34f, 16.55f }, { 0, 2.46f, 10.2f }, 46, night, dusk);
    } else if (market >= 0) {
        auto merchant = Towns[market].at(Lots[9].x, Lots[9].z);
        auto eye = merchant + Vec3 { 2.4f, 2.03f, 3.2f };
        auto target = merchant + Vec3 { -.99f, 1.41f, .74f };
        r.begin(eye, target, 58, night, dusk);
        r.light(eye);
    } else if (lens) {
        Vec3 target = game.head() + Up * .29f;
        Vec3 from = target - f * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
        from.y = std::max(from.y, std::max(.58f, ground(from.x, from.z) + .56f));
        r.begin(from, target, 52, night, dusk);
    } else {
        auto from = p - f * (8.65f * zoom) + Up * (4.75f * zoom);
        auto look = p + f * 4.55f;
        float kick =
            time > 0 && game.dashRemaining > 0 ? 6.f * std::sin(Pi * game.dashRemaining / DashTime) : 0.f;
        r.begin(from, look, 58 + kick, night, dusk);
    }
    if (preview)
        r.light({ 1.1f, 5.f, 17.36f });
    else
        for (const auto& camp : game.fires)
            r.light(camp.pos + Up);
    sky();
    landscape();
    shadows(game);
    foliage();
    if (preview)
        drawSettlement(r, 0, time, p, true);
    else
        for (int i = 0; i < 3; ++i) {
            if (r.visible(Towns[i].at() + Up * 4, 15.f))
                drawSettlement(r, i, time, market >= 0 ? r.eye : game.head(), false,
                    (game.realm.quests & (1u << i)) != 0);
        }
    // Lower trees along the camera's line of sight to a nearby King Cobra.
    // Ease them back to full size at the edges of the fight.
    Vec3 toKing;
    float danger = 0;
    if (!lens && !preview && market < 0) {
        for (const auto& enemy : game.realm.enemies) {
            if (enemy.kind != EnemyKind::King) continue;
            toKing = enemy.pos - r.eye;
            toKing.y = 0;
            danger = smooth((17.f - flatDistance(p, enemy.pos)) / 5.f) * smooth(dot(toKing, f) / 4.f);
            break;
        }
    }
    for (const auto& node : game.nodes) {
        auto v = node.pos;
        if (!r.visible(v, 6)) continue;
        if (preview
            && (flatDistance(v, { 0, 0, 4 }) < 17 || node.kind == Kind::Apple || node.kind == Kind::Golden))
            continue;
        // Lower foreground props along the sightline. Measuring from the snake
        // keeps its head visible even while orbiting at different zoom levels.
        float size = node.size;
        if (lens) {
            // A low orbit can pass through a tree or an apple. Hide anything
            // touching the lens, then ease it back in outside the portrait.
            float separation = flatDistance(v, r.eye);
            float near = node.kind == Kind::Tree ? 2.4f : 1.2f;
            if (r.eye.y < v.y + (node.kind == Kind::Tree ? 7.f : 2.2f)) {
                if (separation < near) continue;
                size *= smooth((separation - near) / .9f);
            }
            float ahead = dot(v - game.head(), f);
            float side = std::abs(dot(v - game.head(), r.side));
            if (ahead < -.64f && side < 1.66f && lens->pitch < .48f) continue;
        }
        if (!preview && (node.kind == Kind::Tree || node.kind == Kind::Ore)) {
            float side = std::abs(dot(v - p, r.side));
            float ahead = dot(v - p, f);
            bool tall = node.kind == Kind::Tree;
            float clear = std::max((side - 1.f) / (tall ? 3.f : 1.f), (ahead + 2.25f) / 3.25f);
            // Shrink broad canopies close to the lens before they cover a charge warning.
            if (tall && !lens) {
                float cameraGap = flatDistance(v, r.eye);
                clear = std::min(clear, (cameraGap - 2.5f) / 3.8f);
                if (danger > 0) {
                    float along = clamp01(dot(v - r.eye, toKing) / dot(toKing, toKing));
                    float gap = flatDistance(v, r.eye + toKing * along);
                    clear = std::min(clear, 1.f - danger * clamp01((5.f * size - gap) / (3.5f * size)));
                }
            }
            size *= tall ? .13f + .87f * smooth(clear) : .41f + .59f * smooth(clear);
        }
        switch (node.kind) {
        case Kind::Tree:
            tree(v, size, styleAt(v));
            break;
        case Kind::Rock:
            rock(v, size);
            break;
        case Kind::Ore:
            crystal(v, size);
            break;
        default:
            fruit(v, size, node.kind == Kind::Golden);
            break;
        }
    }
    if (preview)
        showcase();
    else {
        for (const auto& enemy : game.realm.enemies)
            drawEnemy(r, enemy, time);
        drawPulse(r, game.realm);
        if (story)
            journey(game, *story);
        else if (rush)
            drawCourse(r, *rush, ghost, game.head(), time);
        else
            for (std::size_t i = 0; i < game.stars.size(); ++i)
                shrine(r, game.stars[i], time, (game.starMask & (1u << i)) != 0);
        for (const auto& w : game.wolves)
            wolf(w);
        for (const auto& camp : game.fires)
            fire(camp.pos, 1.f);
        if (market >= 0) {
            r.finish();
            return;
        }
        drawWake(r, game, time, rush && rush->boost > 0);
        if (game.gliding() || (story && story->flying())) wings(r, game.body[1], game.yaw, time, suit_.spots);
        if (nori || story) {
            Vec3 pet = game.head()
                - right(game.yaw) * ((game.gliding() || (story && story->flying())) ? 3.2f : 2.14f)
                + Up * (1.56f + .16f * std::sin(time * 2)) - forward(game.yaw) * 1.04f;
            skywhale(r, pet, game.yaw + .45f + .25f * std::sin(time), .43f, time, true, .33f);
        }
        if (tavi) {
            Vec3 pet = game.head() + right(game.yaw) * 2.12f + forward(game.yaw) * 1.62f
                + Up * (1.14f + .22f * std::sin(time * 2.4f));
            pet.y = std::max(pet.y, ground(pet.x, pet.z) + 1.06f);
            seaTurtle(r, pet, game.yaw - .46f, .74f, time);
            for (int i = 0; i < 7; ++i) {
                float t = std::fmod(time * .66f + i / 7.f, 1.f);
                auto p = pet - forward(game.yaw) * (1 + t) + Up * (.73f * t);
                r.sparkle(p, Aqua, .15f * (1 - t), 176, true);
            }
        }
        if (game.hasCompanion()) {
            Vec3 pet = game.head() + right(game.yaw) * (game.gliding() ? 2.75f : 1.62f)
                + Up * (1.57f + .19f * std::sin(3 * time))
                - forward(game.yaw) * (.9f + .24f * std::cos(time));
            pet.y = std::max(pet.y, ground(pet.x, pet.z) + 1.f);
            drawNova(r, pet, game.yaw - .91f + .34f * std::sin(time * 1.7f), .89f, time);
        }
        snake(game.body, game.yaw, game.shield, game.hurt > 0 && std::sin(time * 24) > 0);
    }
    if (!preview && !rush && !story && market < 0) drawWeather(r, game, time);
    particles();
    r.finish();
}

} // namespace snakecraft::wild
