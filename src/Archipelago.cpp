#include "Archipelago.hpp"
#include "SkyMap.hpp"

namespace snakecraft::wild {
namespace {
struct Biome {
    Color field, edge, stone, core, foliage, canopy;
};
constexpr Biome lands[] { { 0x9ad751, 0x4ba54f, 0x9d6856, 0x61ffe4, 0x2f8e67, 0x88de3f },
    { 0xb9e46a, 0x46ae81, 0x977079, 0xff97e4, 0xc84278, 0xffb5d4 },
    { 0xffb23f, 0xb76533, 0xa34931, 0xffd354, 0xce4619, 0xff9b21 },
    { 0xe2ffff, 0x67ccf9, 0x356cb0, 0x86ffff, 0x10467c, 0xe9ffff },
    { 0xffdc83, 0xd9a054, 0x936e5d, 0x49fcca, 0x02a476, 0xa7ea3c },
    { 0xffc968, 0xcb6339, 0xc15944, 0x6afff6, 0x028a72, 0x72d941 },
    { 0xb272e2, 0x7540af, 0x533184, 0xff76ea, 0x8917c7, 0xfd6edc },
    { 0x694054, 0x342844, 0x3e2545, 0xff6d14, 0x9b2c1b, 0xff5928 },
    { 0x598fcc, 0x3166ae, 0x2e3b8c, 0x5bffff, 0x224aa8, 0x78caff },
    { 0x634684, 0x403353, 0x282052, 0xec5dff, 0x492c91, 0xb342ec } };

float noise(unsigned i)
{
    i = (i ^ (i >> 16)) * 0x45d9f3bu;
    i = (i ^ (i >> 16)) * 0x45d9f3bu;
    return float(i & 0xffff) / 65536.f;
}

struct Garden {
    Raster& r;
    Vec3 player, center;
    float radius, time, angle;
    int id, detail;
    Biome b;

    // Clear the chase camera and its sightline without removing the entire forest.
    float clear(Vec3 base, float width, float height) const
    {
        Vec3 ray = player - r.eye;
        Vec3 flat { ray.x, 0, ray.z };
        float f = clamp01(dot(base - r.eye, flat) / std::max(.01f, dot(flat, flat)));
        auto d = r.eye + ray * f - base;
        float h = std::max(-d.y, d.y - height);
        float v = clamp01((std::max(h, std::hypot(d.x, d.z) - width) - .25f) / 1.6f);
        return v * v * (3 - 2 * v);
    }

    void shard(Vec3 p, Vec3 v, float width, Color color) const
    {
        auto m = p + v * .69f;
        r.pole(p, m, width * .81f, width, color, 5, .25f);
        r.pole(m, p + v, width, 0, mix(color, Ivory, .42f), 5, .48f);
        if (detail) r.sparkle(p + v, color, width * 1.14f, 124, true);
    }

    void strata() const
    {
        constexpr int n = 28;
        constexpr float arc = 2 * Pi / n;
        // Shared endpoints along the tilted, broken layers keep cracks out of the cliffs.
        std::array<Vec3, 6> prev;
        for (int i = 0; i <= n; ++i) {
            int j = i % n;
            float a = j * arc;
            auto axis = forward(a) * radius;
            float d = noise(j + id * 43), s = noise(j + 66);
            std::array<Vec3, 6> col { center + axis * 1.006f,
                center + axis * (1.018f + .014f * s) - Up * (.58f + .67f * d),
                center + axis * (.89f + .11f * s) - Up * (2.47f + 1.6f * d),
                center + axis * (.81f + .12f * s) - Up * (3.2f + 1.9f * d),
                center + axis * (.49f + .18f * d) - Up * (radius * (.35f + .22f * s)),
                center - Up * (radius * .93f) };
            if (i) {
                Color layers[] { mix(b.edge, b.field, d * .56f), mix(b.stone, 0x512544, d * .26f),
                    mix(b.stone, 0xffcd86, .24f), mix(b.stone, 0x352c5c, .2f + .45f * d), 0x302c58 };
                for (int k = 0; k < 5; ++k) {
                    auto colr = layers[k];
                    r.face(prev[k], col[k], prev[k + 1], colr, .08f);
                    if (k < 4) r.face(col[k], col[k + 1], prev[k + 1], mix(colr, 0x3c2c5e, .17f), .08f);
                }
                if (detail && j % 2 == 0) {
                    auto p = col[3] + axis * .014f;
                    r.pole(p, p - Up * (1 + 4 * d), .54f + .33f * s, .06f, mix(b.stone, 0x444069, .52f), 5);
                }
            }
            prev = col;
        }
        for (int j = 0; j < 9; ++j) {
            auto axis = forward(j * 2.4f + id);
            auto p = center + axis * (radius * .41f) - Up * (radius * .32f);
            float length = radius * (.34f + .31f * noise(j + 10 * id));
            r.pole(p, p - Up * length, radius * .23f, .08f, mix(b.stone, 0x262350, .74f), 5);
            if (detail && j % 3 == 0)
                shard(p - Up * (length * .35f) + axis * (radius * .13f), axis * 1.4f - Up * 3, .84f, b.core);
        }
        shard(center - Up * radius * .8f, -Up * radius * .41f, radius * .16f, b.core);
        r.sparkle(center - Up * radius * 1.14f, b.core, 3.7f, 124);
    }

    void meadow() const
    {
        constexpr int n = 28;
        // Four irregular annuli. All triangles stay exactly on the playable plane.
        std::array<Vec3, n> prev;
        prev.fill(center);
        for (int k = 1; k <= 4; ++k) {
            std::array<Vec3, n> ring;
            for (int j = 0; j < n; ++j) {
                float u = noise(j + id * 103 + k * 69);
                float d = k == 4 ? 1.006f : k * .25f + .13f * (u - .5f);
                ring[j] = center + forward(2 * Pi * j / n + ((k % 2) ? Pi / n : 0)) * radius * d;
            }
            for (int j = 0; j < n; ++j) {
                int v = (j + 1) % n;
                float f = .13f * noise(j + k * 131) + (k == 4 ? .23f : 0.f);
                r.face(prev[j], ring[j], ring[v], mix(b.field, b.edge, f), .16f);
                if (k > 1)
                    r.face(prev[j], ring[v], prev[v], mix(b.field, b.edge, .13f * noise(k + j * 67)), .16f);
            }
            prev = ring;
        }
        if (detail != 2) return;
        for (int i = 0; i < 345; ++i) {
            float a = i * 2.4f, u = noise(i + 88);
            Vec3 p = center + forward(a) * (std::sqrt((i + 4) / 360.f) * radius);
            if (id == 0 && distance(p, center) < 7.5f) continue; // Keep the compass plaza clear.
            if (!r.visible(p, .8f) || distance(r.eye, p) > 51) continue;
            if (id == 5 || id == 7 || id == 9 || i % 5 == 0) {
                r.orb(p, { .21f, .065f, .11f }, mix(b.stone, b.field, .54f), 4, 2, .11f, a);
                continue;
            }
            for (int j = -1; j <= 1; ++j) {
                auto v = right(a);
                auto t = p + v * (.23f * j);
                r.face(t - .085f * v, t + .085f * v,
                    t + Up * (.15f + .31f * u) - v * (.045f * std::sin(time * 2 + a) - .14f * j),
                    j == 0 ? b.edge : mix(b.edge, b.field, .4f), .17f);
            }
            if (i % 4 == 2) {
                Vec3 flower = p + Up * (.17f + .28f * u);
                Color hue = i % 3 ? Ivory : i % 8 == 2 ? 0xff508a : Gold;
                r.orb(flower, { .147f, .094f, .147f }, hue, 5, 3, .64f);
                r.orb(flower + Up * .065f, { .072f, .07f, .072f }, Gold, 4, 2, .65f);
            }
        }
    }

    void waterfall(float a) const
    {
        auto dir = forward(a), across = right(a);
        auto start = center + dir * (radius - .96f) + Up * .086f;
        if (!r.visible(start - Up * 10, 14)) return;
        bool lava = id == 7;
        Color liquid = lava ? 0xff4819 : 0x3be4fa;
        auto path = [&](float u) {
            float along = u < .12f ? u * 19 : 2.28f + (u - .12f) * 1.8f;
            return start + dir * along - Up * (18.f * u * u)
                + across * (.18f * u * std::sin(time * 1.5f + 9 * u));
        };
        r.orb(start, { 1.8f, .034f, 1.63f }, liquid, 9, 3, .74f);
        int count = detail ? 7 : 3;
        for (int j = 0; j < count; ++j) {
            auto point = [&](float u) {
                return path(u) + across * ((j + .5f - count * .5f) * 2.68f / count * (1 - .39f * u));
            };
            auto last = point(0);
            int steps = detail ? 10 : 5;
            Color c = mix(liquid, lava ? Gold : 0xe9ffff, noise(j + 55) * .57f);
            float h = .9f + .21f * noise(j + 2);
            for (int k = 1; k <= steps; ++k) {
                float u = h * k / steps;
                auto p = point(u);
                float w = 1.64f / count;
                r.pole(last, p, w * (1.12f - .73f * u), w * std::max(0.f, 1 - u), c, 4, .69f);
                last = p;
            }
            if (detail) {
                float t = std::fmod(.64f * time + j * .163f, 1.f);
                auto p = point(t) + dir * .24f;
                r.pole(p, point(t + .052f) + dir * .24f, .1f, .04f, Ivory, 3, .88f);
                r.sparkle(p, liquid, 1.15f, 142);
                auto spray = point(h - .06f) + Up * std::sin(time * 2 + j);
                r.sparkle(spray, liquid, 2.1f, 108);
            }
        }
    }

    void tree(Vec3 p, float height, int i) const
    {
        float shade = noise(i * 97);
        float k = height * clear(p, .27f * height, height);
        if (k < .12f || !r.visible(p + Up * k * .5f, k * .76f)) return;
        Color bark = id == 3 ? 0x35467a : 0x814337;
        auto leaf = mix(b.foliage, b.canopy, .35f + .56f * shade);
        auto tip = p + Up * k;
        if (detail == 2) r.disc(p + Up * .05f, k * .29f, k * .22f, 0x1f2754, 89);
        if (id == 3 || id == 8) {
            r.pole(p, tip, .088f * k, 0, bark, 5);
            for (int j = 0; j < 3; ++j) {
                auto base = p + Up * (k * (.19f + .22f * j));
                r.pole(base, base + Up * (k * .4f), (.27f - .05f * j) * k, 0, b.foliage, 6);
                r.pole(base + Up * (k * .068f), base + Up * (k * .42f), (.238f - .045f * j) * k, 0, b.canopy,
                    6, .23f);
            }
        } else if (id == 4 || id == 5) {
            auto stem = p + Up * (k * .56f) + forward(i) * (.075f * k);
            tip += forward(i) * (.23f * k);
            r.pole(p, stem, .082f * k, .046f * k, 0x9b6334, 6);
            r.pole(stem, tip, .048f * k, .033f * k, 0x9b6334, 6);
            for (int j = 0; j < 8; ++j) {
                auto d = forward(j * .7854f + i), side = right(j * .7854f + i) * (.093f * k);
                auto mid = tip + d * (k * .21f) + Up * ((.075f + .03f * std::sin(time * 2 + j)) * k);
                auto end = tip + d * (k * .47f) - Up * (k * (.12f + .09f * noise(j)));
                r.face(tip, mid + side, mid, leaf, .19f);
                r.face(mid, mid + side, end, leaf, .19f);
                r.face(tip, mid - side, mid, b.foliage, .19f);
                r.face(mid, mid - side, end, b.foliage, .19f);
            }
        } else if (id == 6) {
            r.pole(p, p + Up * (k * .74f), k * .108f, k * .057f, 0xffc5ff, 7, .32f);
            auto ridge = p + Up * (k * .67f);
            r.pole(ridge - Up * .03f * k, ridge, .35f * k, .42f * k, 0xffbd70, 10, .95f);
            r.pole(ridge, tip - Up * k * .098f, .43f * k, .27f * k, leaf, 10, .32f);
            r.pole(tip - Up * k * .098f, tip, .27f * k, .026f * k, b.canopy, 10, .24f);
            if (detail)
                for (int j = 0; j < 7; ++j)
                    r.orb(ridge + forward(j * .898f) * (.35f * k) + Up * (k * .11f),
                        Vec3 { .05f, .06f, .05f } * k, Ivory, 5, 3, .68f);
            r.sparkle(ridge - Up * k * .088f, 0xff98cc, .43f * k, 69);
        } else {
            auto joint = p + Up * (k * .49f);
            r.pole(p, joint, .093f * k, .041f * k, bark, 5);
            int branches = detail ? 5 : 3;
            for (int j = 0; j < branches; ++j) {
                auto d = forward(2 * Pi * j / (branches - 1) + i);
                bool top = j == branches - 1;
                auto v =
                    joint + (d * (top ? .04f : .238f) + Up * (top ? .41f : .16f + .088f * noise(j + i))) * k;
                r.pole(joint, v, .046f * k, .025f * k, bark, 4);
                Vec3 size = Vec3 { .247f, id == 1 ? .159f : .238f, .245f } * k;
                r.orb(v, size, top ? b.canopy : mix(leaf, b.foliage, j * .13f), detail ? 7 : 5,
                    detail ? 4 : 3, .13f, i * .81f);
                if (detail == 2 && id == 1) {
                    float u = std::fmod(time * .29f + j * .254f + i * .81f, 1.f);
                    auto petal = v + d * (k * .18f) + right(i) * std::sin(u * 6) - Up * (k * u * .64f);
                    r.orb(petal, { .07f, .024f, .09f }, 0xffaad6, 4, 2, .72f);
                }
            }
        }
    }

    void landmark() const
    {
        auto out = forward(angle), side = right(angle);
        auto p = center + out * (radius * .825f);
        float s = clear(p, 4, 16);
        if (s < .03f) return;
        auto point = [&](float x, float y, float z = 0.f) { return p + s * (side * x + Up * y + out * z); };
        auto tower = [&](float x, float h, float w) {
            auto a = point(x, 0), b = point(x, h);
            r.pole(a, b, s * w, s * w * .78f, 0x35244b, 6);
            r.pole(b - Up * s, b, s * w, s * w * 1.21f, 0x543798, 6);
            r.pole(b, b + Up * .22f * s, w * 1.22f * s, w * 1.2f * s, 0xffb93f, 6, .75f);
            auto peak = b + Up * w * 3.f * s;
            r.pole(b + Up * .22f * s, peak, w * 1.2f * s, 0, 0x812c9c, 6, .16f);
            r.sparkle(peak, 0xe8a1ff, 1.3f, 201, true);
            if (detail)
                for (int i = 0; i < 6; ++i) {
                    auto d = forward(i * Pi / 3) * w * .84f * s;
                    r.pole(
                        b + d - Up * 3.f * s, b + d - Up * 1.42f * s, .13f * s, .09f * s, 0xff7090, 4, .92f);
                }
        };
        if (id == 9) {
            tower(0, 11, 2.28f);
            for (int sign : { -1, 1 }) {
                tower(sign * 4.3f, 8, 1.5f);
                tower(sign * 7.5f, 6, 1.2f);
                auto a = point(sign * 4.3f, 7), tip = point(sign * 5.1f, 14.4f);
                shard(a, tip - a, .63f * s, b.core);
            }
        } else if (id == 3 || id == 7) {
            bool ice = id == 3;
            for (int i = -2; i <= 2; ++i) {
                float w = i == 0 ? 4.3f : 2.8f;
                auto base = point(3.6f * i, -.16f), peak = point(3.6f * i, 12 - std::abs(i) * 3.4f);
                auto mid = base * .32f + peak * .68f;
                r.pole(base, mid, w * s, w * .55f * s, ice ? 0x408fc1 : 0x532444, 8);
                r.pole(mid, peak, w * .56f * s, w * (ice ? .02f : .34f) * s, ice ? 0xeaffff : 0x402038, 8);
                if (ice) continue;
                r.pole(peak, peak + Up * .18f * s, w * .38f * s, w * .34f * s, 0xffb72a, 8, 1);
                r.sparkle(peak + Up * .34f * s, 0xff6611, 2.45f * s, 196);
                for (int j = -1; j <= 1; ++j) {
                    auto f = forward(angle + .85f * j);
                    r.pole(peak - f * s * w * .34f, base - f * s * w, .096f * s, .25f * s, b.core, 4, .96f);
                }
                for (int j = 0; j < 5; ++j) {
                    float u = std::fmod(j * .2f + time * .54f, 1.f);
                    auto v = peak + s * (Up * u * (5.f - .32f * j) + forward(2.4f * j) * u * 1.8f);
                    r.sparkle(v, Gold, .47f, 180);
                }
            }
        } else if (id == 5) {
            for (int i = -1; i <= 1; ++i) {
                float h = i ? 5.1f : 10.2f;
                float x = 5.21f * i;
                auto vertex = [&](int j, float u) {
                    return point(x, u * h)
                        + (side * (j & 1 ? 1.f : -1.f) + out * (j & 2 ? 1.f : -1.f)) * s * (h * .35f)
                        * (1 - u);
                };
                for (int j = 0; j < 4; ++j) {
                    int next = j ^ (j % 3 == 0 ? 1 : 2);
                    for (int k = 0; k < 6; ++k) {
                        float lo = k / 6.f, hi = (k + 1) / 6.f;
                        auto c = k == 5 ? 0xffdc44 : k % 2 ? 0xed884d : 0xff9c56;
                        auto a = vertex(j, lo), b = vertex(next, lo), d = vertex(j, hi);
                        r.face(a, b, d, c, .19f);
                        if (k != 5) r.face(d, b, vertex(next, hi), c, .17f);
                    }
                }
                r.sparkle(point(x, h), Gold, 1.2f, 155, true);
            }
        } else if (id == 8) {
            for (int sign : { -1, 1 }) {
                for (int j = 0; j < 3; ++j) {
                    auto a = point(sign * (3.4f + 2 * j), 0);
                    auto top = a + Up * (9 - 2 * j) * s;
                    r.pole(a, top, .82f * s, .56f * s, 0x8c76e7, 7);
                    r.pole(top - Up * s * .65f, top, .63f * s, .86f * s, 0x4549a2, 7);
                    r.pole(top, top + Up * .25f * s, .86f * s, .9f * s, Gold, 7, .64f);
                }
            }
            r.pole(point(-4, 9), point(4, 9), .72f * s, .72f * s, 0x624cae, 6);
            shard(point(0, 9), Up * 3.18f * s, .65f * s, b.core);
        } else if (id == 2) {
            for (int sign : { -1, 1 }) {
                r.pole(point(2.1f * sign, 0), point(2.1f * sign, 5), .47f * s, .41f * s, 0x702f22, 5);
                r.pole(point(sign * 5.f, 0), point(sign * 1.6f, 5), .24f * s, .27f * s, 0x753829, 5);
                shard(point(sign * 5.8f, 0), Up * 6.5f * s, .9f * s, Gold);
            }
            r.pole(point(-3, 5), point(3, 5), .42f * s, .42f * s, 0x4e2541, 5);
            auto gear = [&](float a) {
                return point(2.49f * std::cos(a), 7.6f + 2.49f * std::sin(a), -.62f);
            };
            for (int j = 0; j < 12; ++j) {
                float a = j * Pi / 6 + time * .36f;
                r.pole(gear(a), gear(a + Pi / 6), .25f * s, .25f * s, Gold, 5, .28f);
                if (!(j % 2)) r.pole(gear(a), point(0, 7.6f, -.62f), .11f * s, .16f * s, 0x874738, 4);
            }
            r.pole(point(0, 7.6f, -.15f), point(0, 7.6f, -.97f), .64f * s, .51f * s, 0xff9d36, 6, .2f);
        } else if (id == 4) {
            r.orb(p + Up * .075f, { 3.4f, .065f, 3 }, 0x1eabda, 12, 3, .65f);
            for (int i = 0; i < 6; ++i) {
                auto v = p + forward(i) * 2 + Up * .15f;
                r.pole(v, v + Up * .055f, .45f, .48f, 0x5bb02a, 6);
                r.orb(v + Up * .17f, { .17f, .17f, .17f }, 0xff7db3, 5, 3, .65f);
            }
        }
    }

    void draw() const
    {
        if (r.eye.y > center.y) meadow();
        strata();
        if (id == 0 || id == 1 || id == 4 || id == 7 || id == 8) waterfall(angle + 2.2f);
        if (id == 0 || id == 4) waterfall(angle - 2.31f);
        if (id >= 2) landmark();
        for (int i = 0; i < 19; ++i) {
            float offset = (i - 9) * (2 * Pi / 19);
            auto d = forward(angle + offset);
            float f = noise(i + 31 * id);
            auto p = center + d * (radius * (id == 0 ? .91f : .77f + .168f * f));
            if (detail && r.visible(p, 3) && !(id == 0 && p.x < -13 && std::abs(p.z - center.z) < 4)) {
                // Scatter low foliage along the rim without covering the drop.
                auto edge = center + forward(angle + offset + .151f) * (.941f * radius);
                for (int j = 0; j < 3; ++j) {
                    auto patch = edge + right(angle + offset) * (j - 1) * 1.15f;
                    float h = .46f + .45f * noise(3 * i + j + 19);
                    auto accent = id == 0 ? 0x398a67 : b.edge;
                    auto color = mix(accent, id == 0 ? 0x81cb2b : b.canopy, noise(i * 11 + j) * .72f);
                    r.orb(patch, Vec3 { 1.37f, .97f, 1.33f } * h, color, 5, 3, .12f, j);
                    if (j == 1 && detail == 2 && (id == 0 || id == 1 || id == 4 || id == 6))
                        for (int n = 0; n < 4; ++n) {
                            auto q = patch + (forward(n * 1.57f) * .73f + Up * .62f) * h;
                            r.orb(q, { .157f, .133f, .157f }, n % 2 ? Ivory : 0xff73af, 5, 3, .64f);
                        }
                }
            }
            if (id == 0 && ((p.z > center.z + 7 && std::abs(p.x) < 10) || std::abs(p.z - center.z) < 4))
                continue;
            if (id > 1 && std::abs(offset) < .73f) continue;
            if (std::abs(std::abs(offset) - 2.25f) < .16f
                && (id == 0 || id == 1 || id == 4 || id == 7 || id == 8))
                continue;
            if (id == 7 || id == 9 || ((id == 3 || id == 8 || id == 2) && i % 3 == 0)) {
                float height = (3 + 5 * f) * clear(p, 1.3f, 8);
                if (height > .15f)
                    shard(p, (Up + d * .22f) * height, height * .21f, i % 2 ? b.core : b.foliage);
            } else {
                float h = id == 0 ? 2.4f + f * 2.1f
                    : id == 1     ? 4.3f + f * 4.1f
                    : id == 6     ? 3.f + f * 6.9f
                                  : 3.7f + f * 3.4f;
                if (id == 1 && i == 9) h = 11;
                tree(p, h, i);
            }
            if (detail && r.visible(p, 2))
                r.orb(p, { 1.29f, .67f, 1.16f }, i % 2 ? b.foliage : b.edge, 6, 3, .12f, i);
        }
    }
};
}

void drawArchipelago(Raster& r, float time, Vec3 player)
{
    for (int i = 0; i < int(Isles.size()); ++i) {
        auto [p, radius, name] = Isles[i];
        float d = distance(p, r.eye);
        if (d > 242 || !r.visible(p, radius * 1.62f)) continue;
        auto away = p - Isles[0].pos;
        float angle = i ? std::atan2(away.x, -away.z) : 0.f;
        Garden { r, player, p, radius, time, angle, i, d < 40 ? 2 : d < 76 ? 1 : 0, lands[i] }.draw();
    }
}
}
