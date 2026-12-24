#include "Lumina.hpp"
#include "Evercoil.hpp"
#include "RangeLand.hpp"
#include "RangeScape.hpp"
#include "WildSkies.hpp"
#include "RangeTowns.hpp"

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };
constexpr Color Brass = 0xe67b29, Sun = 0xffcf56, Mist = 0xfff6e4, Sea = 0x33faef, Jade = 0x177181,
                Berry = 0xc42466, Rock = 0x48436e;
constexpr float Tau = 2 * Pi;
Vec3 arch(float a)
{
    return { std::cos(a), std::sin(a), 0 };
}
Vec3 groundAt(Vec3 p)
{
    p.y = landHeight(p.x, p.z);
    return p;
}

// A single set of animated sculptures for flight, the album and the title.
// All parts are anchored to the nearest copy of the region across the seam.
struct Monument {
    Raster& r;
    Vec3 p;
    float t;
    bool detail;
    void gem(Vec3 a, float radius, float h, Color c, float glow = .48f)
    {
        r.pole(a - Up * h, a, 0, radius, c, 6, glow);
        r.pole(a, a + Up * h, radius, 0, mix(c, Mist, .32f), 6, glow);
    }
    void hoop(Vec3 at, float radius, float width, Color c, float tilt = 0, float glow = .2f)
    {
        int count = detail ? 48 : 24;
        Vec3 axis = Up * std::cos(tilt) + South * std::sin(tilt);
        Vec3 last = at + East * radius;
        for (int j = 1; j <= count; ++j) {
            float a = Tau * j / count;
            auto next = at + (East * std::cos(a) + axis * std::sin(a)) * radius;
            r.pole(last, next, width, width, c, 5, glow);
            last = next;
        }
    }
    void lantern(Vec3 at, float size)
    {
        r.pole(at - Up * size, at + Up * size, .42f * size, .42f * size, Brass, 6);
        r.orb(at, { size, .88f * size, size }, 0xff6b25, 8, 5, .72f);
        r.pole(at - Up * (size * .19f), at + Up * (size * .19f), size, size, Sun, 8, .88f);
        r.sparkle(at + South * size, Sun, size * 2, 142);
    }
    // Hanging basalt columns, broken rims and draping moss.
    void isle(Vec3 at, float s, Color turf)
    {
        r.pole(at - Up * (s * .92f), at, s * .04f, s, Rock, 10);
        r.pole(at - Up * (s * .08f), at + Up * (s * .045f), s * 1.03f, s * .95f, turf, 10);
        for (int i = 0; i < 13; ++i) {
            auto q = at + right(Tau * i / 13) * (s * .85f);
            float h = s * (.33f + .39f * (i * 7 % 13) / 13.f);
            r.pole(q - Up * h, q, s * .058f, s * .245f, mix(Rock, Jade, (i % 3) * .21f), 5);
            r.pole(q - Up * (s * .14f), q + Up * (s * .058f), s * .15f, s * .24f,
                mix(turf, Mist, (i % 3) * .11f), 6);
            if (detail && i % 3) gem(q - Up * (h + 2), s * .045f, s * .11f, Sea);
        }
    }
    void cascade(Vec3 lip, float size, Color tint)
    {
        float drop = lip.y - groundAt(lip).y;
        for (int j = -3; j <= 3; ++j) {
            auto a = lip + East * (size * j * .27f);
            auto b = a + South * (1.8f + .1f * j) - Up * 2;
            auto c = b + South * (size * .45f) - Up * (drop - 1);
            auto color = mix(tint, Mist, (j + 4) % 3 * .3f);
            r.pole(a, b, size * .22f, size * .23f, color, 5, .52f);
            r.pole(b, c, size * .23f, size * .27f, color, 5, .45f);
            if (detail) {
                float v = std::fmod(t * .63f + (j + 3) * .36f, 1.f);
                auto splash = b + (c - b) * (v * v) + South * (size * .26f);
                r.pole(splash, splash + Up * (1 + v * 3), .11f, .07f, Mist, 4, .9f);
                r.sparkle(splash, Mist, 1.1f, 183, true);
                r.orb(groundAt(c) + Up * (.61f * std::sin(j + t * 3)), { size * .54f, 1.5f, 2.1f }, Mist, 6,
                    4, .4f);
            }
        }
    }
    void blossom(Vec3 at, float s, Color c)
    {
        auto fork = at + Vec3 { -.24f, .86f, 0 } * s;
        r.pole(at - Up, fork, s * .16f, s * .11f, 0x5a3148, 8);
        for (int j = 0; j < 9; ++j) {
            auto tip = fork + (right(j * 2.4f) * (.85f - j * .084f) + Up * (.12f + .11f * j)) * s;
            auto elbow = fork + (tip - fork) * .68f - Up * (s * .14f);
            r.pole(fork, elbow, s * .084f, s * .046f, 0x73334a, 6);
            r.pole(elbow, tip, s * .055f, s * .023f, 0x773948, 6);
            auto tint = mix(c, Mist, .052f * j);
            r.orb(tip, Vec3 { .55f, .31f, .55f } * s, tint, 9, 5, .16f);
            if (detail)
                for (int k = 0; k < 5; ++k) {
                    auto bud = tip + (right(k * 1.27f + j) * .41f + Up * (.06f + .065f * (k % 3))) * s;
                    r.orb(bud, Vec3 { .26f, .18f, .23f } * s, mix(tint, Mist, .19f * (k % 3)), 7, 4, .25f);
                    if (k == 1 && j % 2 == 0) {
                        auto end = bud - Up * (s * .53f) + East * std::sin(t + j);
                        r.pole(bud, end, .07f, .07f, Sun, 4);
                        lantern(end, s * .064f);
                    }
                }
        }
    }
    void skybell()
    {
        auto at = p + Up * 39;
        isle(at, 23, 0x55b661);
        // The spring flows out of a bell shrine beneath the canopy.
        auto spring = at + South * 12;
        r.pole(spring + Up * 1.1f, spring + Up * 1.7f, 11, 11, 0x2ac8ed, 16, .63f);
        for (int j = 0; j < 3; ++j) {
            float radius = std::fmod(t * 2 + 3 * j, 9.f) + 1;
            hoop(spring + Up * 1.78f, radius, .086f, Mist, Pi / 2, .84f);
        }
        blossom(at + Up, 26, 0xff4480);
        for (int i : { -1, 1 }) {
            auto base = at + Vec3 { i * 9.f, 1, 13 };
            r.pole(base, base + Up * 14, .89f, .62f, Berry, 8, .33f);
            for (float h : { 1.f, 10.f, 13.f })
                r.pole(base + Up * h, base + Up * (h + .76f), 1.1f, 1.1f, Sun, 8, .56f);
            auto eave = base + Up * 13 + East * (i * 4.f);
            r.pole(eave, eave + Vec3 { i * 3.f, 2, 0 }, 1.17f, .27f, Jade, 5);
            r.pole(eave, eave - Up * 3, .13f, .12f, Sun, 4);
            lantern(eave - Up * 4, 1.31f);
            auto q = at + Vec3 { i * 39.f, i * 8.f - 4, -6 };
            isle(q, 10, 0x8ace52);
            blossom(q, 9, 0xff8b9d);
            for (int k : { -1, 1 }) {
                auto a = at + Vec3 { 19.f * i, 1, 3.f * k };
                auto b = q + Vec3 { -8.f * i, 1, 3.f * k };
                for (int j = 0; j < 10; ++j) {
                    float u = j * .1f;
                    auto board = a + (b - a) * u - Up * (u * (1 - u) * 16);
                    r.pole(board, board - South * (k * 3.1f), .65f, .65f, Brass, 4);
                    r.pole(board, board + Up * 2, .15f, .15f, Sun, 4);
                }
            }
            cascade(at + Vec3 { i * 14.f, 2, 18 }, 2.4f, Sea);
        }
        for (int j = 0; j < 3; ++j) {
            auto center = spring + Up * (11 + 1.6f * j) + South;
            auto span = East * (j == 1 ? 13.f : 14.f);
            r.pole(center - span, center + span, .85f, .85f, j == 2 ? Jade : j ? Sun : Berry, 6, .34f);
        }
        auto bell = spring + Up * 8 + South + East * (.55f * std::sin(t));
        r.pole(spring + Up * 11 + South, bell, .33f, .32f, Brass);
        r.pole(bell - Up * 2, bell + Up, 2.3f, 1, Sun, 9, .43f);
        r.orb(bell - Up * 2, { .8f, 1.18f, .8f }, Brass);
        r.sparkle(bell - Up + South * 2, Mist, 4, 173, true);
        cascade(at + Vec3 { 0, 2, 22 }, 5, 0x35d5ff);
    }
    void amber()
    {
        for (int i = 0; i < 30; ++i) {
            float a = t * .29f + i * .36f;
            float size = 3 + 1.9f * std::sin(i * .49f);
            for (int sign : { -1, 1 }) {
                auto q = p + Up * (14 + i * 2.5f) + right(a) * (sign * (19 + 6 * std::cos(i * .49f)));
                r.pole(q - Up * size, q + Up * size, size, size, Brass, 6, .1f);
                r.pole(q - Up * (size * .76f), q + Up * (size * .76f), size * 1.07f, size * 1.07f,
                    i % 4 ? Sun : 0xff6836, 6, .55f);
                if (i % 4 == 2) r.sparkle(q, Sun, 8, 171, true);
            }
        }
        auto core = p + Up * (52 + 4 * std::sin(t));
        gem(core, 15, 25, 0xff8830);
        hoop(core, 21, 1.25f, Mist, .49f, .7f);
        r.sparkle(core + South * 15, Sun, 29, 161, true);
    }
    void ice()
    {
        for (int i = -5; i <= 5; ++i) {
            float h = 91 - std::abs(i) * 12 + (i % 2 ? -14 : 0);
            auto q = p + Vec3 { 7.f * i, h, 4.f * std::abs(i) };
            r.pole(q - Up * (h + 16), q, 7, 3, i % 2 ? 0x3c74cd : 0x6adfff, 6, .19f);
            r.pole(q - Up * (h * .62f), q + Up * 11, 4, 0, 0xb2f8ff, 6, .43f);
            gem(q + Up * 10, 1.7f, 4, Mist, .9f);
            for (int j = 0; j < 3; ++j) {
                auto v = q - Up * (j * 4 + 2);
                r.pole(v, v + Up * .9f, 5, 5, Sun, 6, .36f);
            }
        }
        for (int j : { -1, 1 }) {
            auto lower = p + Vec3 { 30.f * j, 0, 24 };
            auto upper = p + Vec3 { 0, 53, 0 };
            for (int n = 0; n < 4; ++n) {
                auto start = lower + Up * (n * 5.f);
                r.pole(start, upper + Up * (n * 4.f), 2.f, .65f, n == 3 ? Sun : Sea, 6, .34f);
            }
        }
        auto heart = p + Vec3 { 0, 42, 16 };
        hoop(heart, 17, 1.1f, Sun);
        for (int j = 0; j < 12; ++j) {
            auto a = arch(Tau * j / 12 + t * .22f);
            r.pole(heart + a * 5, heart + a * 16, 2, .15f, Mist, 5, .88f);
            r.sparkle(heart + a * 17, Sea, 5, 180, true);
        }
        gem(heart, 6, 9, Sea);
    }
    void pearl()
    {
        auto base = p + Up * 20;
        isle(base, 20, 0x449ecc);
        // Scalloped fan of fluted nacre, hinged at the base.
        for (int i = -8; i <= 8; ++i) {
            float a = i * .158f;
            auto tip = base + Vec3 { 43 * std::sin(a), 28 + 33 * std::cos(a), -9 - 9 * std::cos(a) };
            Color tint = mix(0xec78ac, 0xffebda, (8 - std::abs(i)) * .112f);
            r.pole(base, tip, 1, 4.4f, tint, 8, .33f);
            r.orb(tip, { 4.45f, 4.6f, 4.4f }, tint, 8, 5, .36f);
            auto rim = base + Vec3 { 28 * std::sin(a), 9, 23 * std::cos(a) };
            r.pole(base, rim, 1.3f, 3, 0xda86c5, 6, .28f);
            gem(rim, 2, 4, Sun);
        }
        auto center = base + Up * (28 + 2.6f * std::sin(t));
        r.orb(center, { 14, 14, 14 }, 0x87f8ff, 24, 16, .37f);
        r.sparkle(center + Vec3 { 5, 6, 12 }, Mist, 12, 220, true);
        hoop(center, 19, .56f, Mist, .9f + .45f * std::sin(.6f * t), .75f);
    }
    void cinder()
    {
        auto peak = p + Up * 50;
        r.pole(p - Up * 14, peak, 55, 15, 0x48233b, 11);
        r.pole(peak - Up * 3, peak + Up, 18, 15, 0xff491f, 11, .82f);
        for (int i = 0; i < 15; ++i) {
            auto dir = right(Tau * i / 15);
            auto a = peak + dir * 15;
            for (int j = 1; j <= 5; ++j) {
                auto b = peak + dir * (16 + 6.3f * j) + right(Tau * i / 15 + Pi / 2) * (3 * std::sin(j * 3.f))
                    - Up * (10.f * j);
                r.pole(a, b, 1.65f, .95f, i % 3 ? 0xff4120 : Sun, 5, .89f);
                a = b;
            }
            float u = std::fmod(t * .4f + i * .683f, 1.f);
            auto q = peak + dir * (40 * u) + Up * (u * (137 - 176 * u));
            r.orb(q, { 2, 2, 2 }, Brass, 6, 4, .43f);
            r.sparkle(q, 0xff8f32, 8, 226, true);
            gem(peak + Up * (11 + i % 2 * 4) + dir * 18, 2.9f, i % 2 ? 10 : 6, 0xff9f23);
        }
        for (int j = 0; j < 26; ++j) {
            float a = Tau * j / 26;
            float h = 13 + (j * 31 % 17);
            auto q = p + right(a) * 42;
            r.pole(q - Up * 16, q + Up * h - right(a) * 8, 9, 2, j % 2 ? 0x572342 : 0x692941, 5, .15f);
            gem(q + Up * h - right(a) * 8, 1.64f, 4, 0xff5722, .69f);
        }
        if (detail)
            for (int j = 0; j < 80; ++j) {
                float u = std::fmod(t * .52f + j * .618f, 1.f);
                auto spark = peak + right(j * 2.39f) * (3 + u * 24) + Up * (u * (98 - 54 * u));
                r.pole(spark, spark + Up * (1 - u) * 3, .21f, .07f, Sun, 4, .94f);
                if (j % 3 == 1) r.sparkle(spark, Sun, 1.5f, 182, true);
            }
        r.sparkle(peak + Up * 5, 0xff5628, 33, 214);
    }
    void moon()
    {
        auto center = p + Up * 59;
        // Continuous tapered torus with a shared cross section at each
        // angle, so no light can leak between segments along the outside.
        auto point = [&](int i, int j) {
            float angle = .82f + i * (Tau - 1.68f) / 40;
            float width = 10 * std::sin(i * Pi / 40), phase = Tau * j / 12;
            return center + arch(angle) * (28 + width * std::cos(phase)) + South * (width * std::sin(phase));
        };
        for (int i = 0; i < 40; ++i)
            for (int j = 0; j < 12; ++j) {
                auto a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1), d = point(i, j + 1);
                auto tone = j == 0 || j == 11 ? Sun : 0xffe999;
                r.face(a, b, c, tone, .8f);
                r.face(a, c, d, tone, .8f);
            }
        for (int i = 2; i < 40; i += 4)
            r.sparkle(point(i, 3), Mist, 4.4f, 175, true);
        auto star = center + Vec3 { 8, 2 + 4 * std::sin(t), 0 };
        for (int i = 0; i < 8; ++i)
            r.pole(star, star + arch(Tau * i / 8 + t * .24f) * (i % 2 ? 6 : 13), 2, 0, Mist, 5, 1);
        r.sparkle(star, Sea, 18, 216, true);
        auto pool = p + Up * 14;
        isle(pool, 23, 0x9674e8);
        for (int i = 0; i < 12; ++i) {
            auto at = pool + right(Tau * i / 12) * 19;
            r.pole(at, at + Up * 7, 1.3f, .85f, Jade);
            gem(at + Up * 9, 1.86f, 3, Sea, .9f);
        }
        r.pole(pool, pool + Up * 2, 17, 17, 0x609bff, 18, .62f);
        cascade(pool + Vec3 { 0, 2, 22 }, 3, 0xbb77ff);
    }
    void sundial()
    {
        for (int i = 0; i < 9; ++i) {
            auto q = p + Up * (5.f * i);
            float w = 56 - 5 * i;
            r.pole(q - Up * (i ? 1 : 22), q + Up * 4, w, w - 1, i % 2 ? 0xaa4632 : 0xeda142, 4);
            r.pole(q + Up * 4, q + Up * 5, w, w, Sun, 4, .32f);
        }
        // Twin stairways with beacon braziers on the terraces.
        for (int side : { -1, 1 })
            for (int j = 0; j < 24; ++j) {
                auto step = p + Vec3 { side * (26 - j * .85f), j * 1.77f, 26 - j * .85f };
                auto along = Vec3 { side * 4.f, 0, -4 };
                r.pole(step - along, step + along, 1.8f, 1.8f, j % 3 ? 0xffc980 : Sun, 4, .19f);
                if (j % 6 == 0)
                    for (int k : { -1, 1 }) {
                        auto torch = step + along * k;
                        r.pole(torch, torch + Up * 5, 1.2f, .84f, Jade, 6);
                        gem(torch + Up * 6, 1.4f, 3, Sun, .95f);
                        r.sparkle(torch + Up * 7, Sun, 4, 192, true);
                    }
            }
        auto at = p + Up * 69;
        hoop(at, 21, 3, Brass);
        hoop(at + South * 2, 20, 1, Sun, 0, .79f);
        hoop(at, 15, .65f, Mist, 0, .91f);
        for (int i = 0; i < 24; ++i) {
            auto dir = arch(Tau * i / 24 + t * .15f);
            r.pole(at + dir * 23, at + dir * (i % 2 ? 28 : 36), 2.7f, 0, Sun, 4, .44f);
        }
        r.orb(at, { 9, 9, 9 }, 0xffbd25, 16, 10, .92f);
        r.sparkle(at + South * 9, Sun, 27, 213, true);
    }
    void ship(Vec3 at, float s)
    {
        auto point = [&](float x, float y, float z = 0.f) { return at + Vec3 { x, y, z } * s; };
        r.orb(at, Vec3 { 37, 8, 11 } * s, 0x863344, 16, 7);
        r.orb(point(0, 3), Vec3 { 38, 5, 12 } * s, Sun, 16, 5, .28f);
        r.orb(point(0, 5), Vec3 { 39, 4, 12 } * s, Jade, 16, 5);
        for (int j = -1; j <= 1; ++j) {
            float x = j * 19.f, h = j ? 36 : 48;
            r.pole(point(x, 6), point(x, h + 3), s, s * .51f, Brass, 6);
            gem(point(x, h + 4), 1.4f * s, 3 * s, Sun, .86f);
            for (int i = 0; i < 7; ++i) {
                auto edge = [&](int n, float side) {
                    float u = n / 7.f;
                    return point(x + side * (9 - 3 * u), 11 + (h - 11) * u + side * u * 3,
                        (4 + std::sin(t + j)) * std::sin(Pi * u) + 1);
                };
                auto a = edge(i, -1), b = edge(i, 1), c = edge(i + 1, 1), d = edge(i + 1, -1);
                auto cloth = i % 3 ? 0xff6844 : Sun;
                r.face(a, b, c, cloth, .55f);
                r.face(a, d, c, cloth, .55f);
                r.pole(a, b, s * .31f, s * .31f, 0x76273a, 4);
            }
        }
        for (int j = -4; j <= 4; ++j) {
            auto v = point(j * 8.f, 4, 12 - j * j * .34f);
            auto end = v - Up * s * (j % 2 ? 11 : 16) + East * (s * std::sin(t + j));
            r.pole(v, end, .19f * s, .19f * s, Brass, 4);
            lantern(end, 2.16f * s);
        }
    }
    void clock()
    {
        auto center = p + Up * 53;
        for (int i = 0; i < 3; ++i) {
            auto at = center + Vec3 { (i - 1) * 33.f, i == 1 ? 7.f : -11.f, i * 3.f };
            float size = i == 1 ? 21 : 13;
            hoop(at, size, 2.2f, Brass);
            hoop(at + South * 1.5f, size, 1, Sun);
            int teeth = i == 1 ? 20 : 12;
            for (int j = 0; j < teeth; ++j) {
                auto q = arch((Tau * j + (i == 1 ? 1 : -1) * t * 3) / teeth);
                r.pole(at + q * size, at + q * (size + 4), 2.1f, 2.1f, Sun, 4, .23f);
                if (j % 2 == 0) r.pole(at, at + q * size, .8f, 1.4f, Jade, 5);
            }
            r.pole(at, at + South * 4, 5, 4, Sun, 8);
            gem(at + South * 5, 2, 4, Sea);
            for (int j = 0; j < 2; ++j)
                r.pole(at + South * 6,
                    at + South * 6 + arch(t * (j ? .61f : .09f)) * size * (j ? .89f : .67f), 1.65f, .14f,
                    Mist, 4, .7f);
            auto q = p + Vec3 { (i - 1) * 33.f, i == 1 ? 24.f : 14.f, i * 3.f };
            isle(q, 12, 0x3da760);
            blossom(q, 6, 0xdf6638);
        }
    }
    void diver()
    {
        auto head = p + Vec3 { -19, 52 + 3 * std::sin(.76f * t), 0 };
        r.orb(head, { 29, 19, 19 }, 0x2972bf, 24, 14, .17f);
        r.orb(head + Vec3 { -1, -7, 0 }, { 27, 13, 18 }, 0xffedca, 20, 12, .24f);
        auto tail = head + East * 9;
        for (int i = 1; i <= 14; ++i) {
            auto next = head + Vec3 { 9 + i * 3.6f, i * (1.25f + std::sin(t - i * .19f)), 0 };
            r.pole(tail, next, 18 - i, 17 - i, 0x317dc5, 14, .21f);
            tail = next;
        }
        for (int sign : { -1, 1 }) {
            auto eye = head + Vec3 { -14, 0, 16.f * sign };
            r.orb(eye, { 3.8f, 4, 2 }, 0x142259, 12, 8);
            r.orb(eye + Vec3 { -1, 1, 1.7f * sign }, { 1.2f, 1.2f, 1 }, Mist, 8, 5, 1);
            auto fin = head + Vec3 { 10, -4, 13.f * sign };
            r.pole(fin, fin + Vec3 { 20, -19 + 5 * std::sin(t), 13.f * sign }, 7, .5f, 0x3396df, 6, .28f);
            auto fluke = tail + Vec3 { 5.f + sign * 13.f, 12 + 2 * std::cos(t), sign * 12.f };
            auto ridge = (tail + fluke) * .5f + South * 4;
            for (int k : { -1, 1 }) {
                auto outer = (tail + fluke) * .5f + Vec3 { 5.f * k, -4.f * k, 0 };
                r.face(tail, outer, ridge, 0x1a68a9, .31f);
                r.face(fluke, outer, ridge, 0x2e93ca, .24f);
            }
            r.pole(tail, fluke, 3.7f, .33f, 0x298dce, 6, .22f);
            auto lip = head + Vec3 { -27, -4, sign * 7.f };
            r.pole(lip, head + Vec3 { -21, -5, sign * 13.f }, .59f, .34f, 0x2d2f59, 6);
            r.orb(eye + Vec3 { 1, -3, 1.8f * sign }, { 2, .95f, .51f }, 0xff91ae, 8, 5, .33f);
            for (int i = 0; i < 7; ++i)
                gem(head + Vec3 { float(5 * i), 5, sign * (18 - i * .99f) }, .86f, 1.7f, Sun);
        }
        isle(head + Up * 19, 13, 0x61c754);
        blossom(head + Up * 19, 11, 0xf463a6);
        for (int i = 0; i < 13; ++i) {
            float u = std::fmod(t * .21f + i * .17f, 1.f);
            auto at = head + Vec3 { -31 - 18 * u, 5 + 29 * u, 15 * std::sin(i * 4.f) };
            r.orb(at, { 2, 2, 2 }, Sea, 7, 5, .51f);
            r.sparkle(at + South * 2, Mist, 3, 190, true);
        }
    }
    void storm()
    {
        auto core = p + Up * 75;
        for (int k = 0; k < 3; ++k)
            hoop(core, 11 + k * 2, .6f, k % 2 ? Sea : Sun, t * .51f + k * 1.2f, .8f);
        gem(core, 6, 10, 0xb596ff, .76f);
        r.sparkle(core + South * 6, Sea, 14, 220, true);
        for (int j = -3; j <= 3; ++j) {
            float h = 38 + 17 * std::abs(j);
            auto at = p + Vec3 { j * 14.f, h, 0 };
            r.pole(at - Up * (h + 15), at, 7, 1.85f, 0x38286c, 7);
            gem(at, 4, 10, 0x806bfc);
            r.pole(at - Up * 24, at, 3.4f, 1.5f, 0x9581ff, 7, .58f);
            r.sparkle(at, 0x91dfff, 14, 200);
            for (int i = 0; i < 4; ++i) {
                auto q = at - Up * (9 + i * 3.f);
                r.pole(q, q + Up * .86f, 4, 4, i % 2 ? Sun : Sea, 8, .75f);
            }
            auto gemAt = at - Up * 20 + South * 5;
            gem(gemAt, 1.9f, 5, Sea, .76f);
            r.pole(gemAt, Vec3 { gemAt.x, p.y + 3, gemAt.z }, .27f, .42f, 0x948aff, 5, .82f);
            if (j == -3) continue;
            auto end = at + Vec3 { -14, j > 0 ? -17.f : 17.f, 0 };
            auto last = at;
            for (int i = 1; i <= 12; ++i) {
                float u = i / 12.f;
                auto next = at + (end - at) * u + Up * (std::sin(i * 17 + j + t * 6) * std::sin(Pi * u) * 4);
                r.pole(last, next, 1.15f, 1.15f, 0x9276ff, 5, .86f);
                r.pole(last + South, next + South, .41f, .41f, Mist, 5, 1);
                last = next;
            }
        }
    }
    void phoenix()
    {
        auto at = p + Up * (52 + 3 * std::sin(1.4f * t));
        float beat = std::sin(1.4f * t);
        hoop(at - South * 13, 32, 1.25f, Sun, 0, .8f);
        hoop(at - South * 13, 36, .45f, Mist, 0, .7f);
        for (int j = 0; j < 24; ++j) {
            auto ray = arch(Tau * j / 24 + t * .13f);
            auto pos = at - South * 13;
            r.pole(pos + ray * 33, pos + ray * (j % 2 ? 37 : 40), 1.4f, 0, Sun, 4, .78f);
        }
        // Each flight feather bends across a raised central rachis. Overlap
        // warm vanes with a second row of pale, shorter coverts.
        for (int sign : { -1, 1 }) {
            Vec3 last;
            for (int i = 0; i < 15; ++i) {
                float u = i / 14.f;
                auto base = at
                    + Vec3 { sign * (4 + 31 * u), 5 + 10 * std::sin(u * Pi) + u * (15 + beat * 6), -3 * u };
                if (i) r.pole(last, base, 5 - 2 * u, 5 - 2 * u, 0xfe751a, 8, .55f);
                last = base;
                auto tip = at
                    + Vec3 { sign * (8 + 51 * u), -20 + 52 * u * u + beat * 10 * u,
                          -5 - 4 * std::sin(u * Pi) };
                auto endpoint = tip + Vec3 { 3.f * sign, 3 * u, 0 };
                for (int row = 0; row < 2; ++row) {
                    auto a = base + South * (2 + row * 2.f);
                    auto b = row ? a + (tip - base) * .55f : endpoint;
                    auto mid = (a + b) * .5f + South * 2;
                    auto wide = normalized(cross(b - a, South)) * (row ? 2.45f : 3.6f);
                    auto ridge = mid + South * 1.4f;
                    for (int k : { -1, 1 }) {
                        Color shade = row ? (k > 0 ? Mist : Sun) : (k > 0 ? 0xff6712 : 0xe82d34);
                        auto edge = mid + wide * k;
                        r.face(a, ridge, edge, shade, .66f);
                        r.face(edge, ridge, b, mix(shade, Sun, .32f), .71f);
                    }
                    r.pole(ridge, b, .26f, 0, Sun, 4, .9f);
                }
                if (i % 2 == 0) r.sparkle(tip, Sun, 4, 171, true);
            }
        }
        for (int i = -4; i <= 4; ++i) {
            auto tail = at;
            for (int j = 1; j <= 8; ++j) {
                float u = j / 8.f;
                auto q = at
                    + Vec3 { 6 * i * u + 5 * u * std::sin(t * 2 + i * .32f - u * 4),
                          (-45 + std::abs(i) * 4) * u, 6 * std::sin(4 * u) - 11 * u };
                r.pole(tail, q, 3.1f - 2.8f * u, 2.95f - 2.8f * u, i % 2 ? Berry : Sun, 6, .65f);
                tail = q;
            }
            gem(tail, 1.25f, 3, Sun, .87f);
        }
        r.orb(at + South * 4, { 7, 12, 7 }, 0xff6320, 12, 9, .46f);
        r.orb(at + South * 7 + Up, { 5, 10, 5 }, Sun, 12, 9, .52f);
        auto head = at + Vec3 { -3, 13, 8 };
        r.pole(at + South * 5, head, 6, 4, Sun, 8, .57f);
        r.orb(head, { 6, 6, 6 }, 0xff9532, 12, 9, .61f);
        for (int i = -1; i <= 1; ++i)
            r.pole(head, head + Vec3 { 10.f + i * 3, 12.f - i * 3, -4 }, 3, 0, i ? Sun : Mist, 6, .75f);
        r.pole(head, head + Vec3 { -12, -2, 5 }, 4, 0, Mist, 6, .85f);
        r.orb(head + Vec3 { -2, 1, 5 }, { 1.6f, 1.9f, 1.4f }, 0x3c1746, 9, 6);
        r.sparkle(head + Vec3 { -2, 2, 6.4f }, Mist, 1.6f, 215, true);
        gem(at + South * 12, 2.1f, 4.3f, Mist, .97f);
    }
    void draw(int region)
    {
        switch (region) {
        case 0: skybell(); break;
        case 1: amber(); break;
        case 2: ice(); break;
        case 3: pearl(); break;
        case 4: cinder(); break;
        case 5: moon(); break;
        case 6: sundial(); break;
        case 7:
            ship(p + Up * (43 + 2 * std::sin(t * .8f)), 1);
            ship(p + Vec3 { -59, 58 + 4 * std::cos(t), -22 }, .5f);
            ship(p + Vec3 { 61, 34 + 3 * std::cos(t), -22 }, .42f);
            break;
        case 8: clock(); break;
        case 9: diver(); break;
        case 10: storm(); break;
        case 11: phoenix(); break;
        }
        if (!detail) return;
        for (int i = 0; i < 72; ++i) {
            float u = std::fmod(i * .618f + t * .061f, 1.f);
            auto v = p + right(i * 2.4f + t * .14f) * (21 + i % 29) + Up * (12 + u * 74);
            if (region == 0) {
                v.y = p.y + 80 - 76 * u;
                auto side = right(i + 2 * t);
                r.face(v + side * .49f, v - side * .4f, v + Up * .65f, 0xffaccf, .84f);
            }
            if (i % 3 == 0) r.sparkle(v, i % 2 ? Sun : Mist, 1.68f, 179, true);
        }
    }
};
} // namespace

void drawWonders(Raster& r, const Evercoil& world, Vec3 observer, float t)
{
    for (int i = 0; i < RegionCount; ++i) {
        auto q = nearRange(wonderAt(i), observer);
        float d = distance(q, observer);
        if (d > 805) continue;
        if (r.visible(q + Up * 47, 96)) Monument { r, groundAt(q), t, d < 350 }.draw(i);
        auto pad = nearRange(lookoutAt(i), observer);
        if (!r.visible(pad + Up * 12, 23) || distance(pad, observer) > 360) continue;
        pad = groundAt(pad);
        bool seen = world.wonders & (1u << i);
        auto tint = seen ? Sea : Sun;
        r.disc(pad + Up * .18f, 7, 7, 0x171c53, 145);
        for (int j = 0; j < 16; ++j) {
            auto a = groundAt(pad + right(Tau * j / 16) * 7);
            auto b = groundAt(pad + right(Tau * (j + 1) / 16) * 7);
            r.pole(a + Up * .19f, b + Up * .19f, .14f, .14f, tint, 4, .74f);
            if (j % 4 == 0) r.sparkle(a + Up * .3f, tint, 1.2f, 189, true);
        }
        auto at = pad + Up * (10 + .58f * std::sin(t * 2));
        Monument mark { r, pad, t, false };
        if (seen)
            for (int j = 0; j < 28; ++j) {
                float u = std::fmod(t * .67f + j * .61f, 1.f);
                auto mote = pad + right(j * 2.4f + t) * (4 + 4 * u) + Up * (2 + u * 23);
                r.pole(mote, mote + Up * (1.6f * u), .08f, .018f, j % 2 ? Sun : Sea, 4, .8f);
                r.sparkle(mote, Sea, .5f, 160, true);
            }
        if (seen && rangeDistance(pad, observer) < 28) continue;
        mark.hoop(at, 3.4f, .24f, tint, 0, .77f);
        mark.gem(at, 1.12f, 2.4f, tint, .86f);
        r.sparkle(at + South, tint, 3, 181, true);
    }
}
void lightPreset(int hour, float& night, float& dusk)
{
    if (hour == 0) return;
    night = hour == 3 ? .96f : hour == 2 ? .2f : 0;
    dusk = hour == 2 ? 1.f : .05f;
}
void drawPanorama(Raster& r, const Evercoil& world, int region, float t, bool cover, int hour, int film)
{
    auto center = groundAt(wonderAt(region)) + Up * 46;
    // Approach each silhouette from a different bearing. A slow arc reveals
    // its depth without sweeping the sun across the same spot in every view.
    constexpr float bearings[] { -.16f, -.42f, .48f, .08f, .69f, -.23f, .45f, -.37f, .32f, -.17f, .55f,
        -.25f };
    constexpr float elevations[] { 15, -6, 24, 6, 37, -4, 2, -13, 9, -7, 19, 11 };
    float pan = (cover ? .18f : bearings[region]) + .23f * std::sin(t * .23f);
    float rise = (cover ? 8.f : elevations[region]) + 6 * std::sin(t * .36f);
    auto eye = center - forward(pan) * (cover ? 171.f : 142.f) + Up * rise;
    auto look = center;
    if (cover) look += Up * (-13.f) - right(pan) * 76;
    float night = region == 5 || region == 7 || region == 10 ? .93f
        : region == 4                                        ? .69f
        : region == 3                                        ? .34f
                                                             : .045f;
    float dusk = region == 6 || region == 11 || region == 4 ? .91f : region == 3 ? .64f : .22f;
    lightPreset(hour, night, dusk);
    r.beginRange(eye, look, cover ? 49 : 52, night, dusk, t);
    r.grade(film);
    wildSkies(r, eye, t, night, dusk, t != 0);
    drawRangeLand(r, t, eye);
    drawRangeTowns(r, eye, t, world);
    drawWonders(r, world, eye, t);
}
} // namespace snakecraft::wild
