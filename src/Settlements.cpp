#include "Settlements.hpp"
#include "Kingdom.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {

struct Palette {
    Color wall, stone, timber, roof, tiles, trim, banner, glass, scales, belly;
};
constexpr Palette Paints[] {
    { 0xffe4a3, 0xbc765b, 0x632544, 0x123555, 0x00ac9d, 0xffbd38, 0xc5054d, 0xffed8f, 0xffaa0f, 0xffe8af },
    { 0xffebd4, 0xbd6174, 0x84253f, 0x771048, 0xfe4d81, 0xffb459, 0xd61857, 0xff9c4e, 0xff85b0, 0xffedda },
    { 0xc3e6ff, 0x697ebc, 0x382863, 0x142875, 0x349eff, 0xacfaff, 0x6034c8, 0x6effff, 0x34b6f1, 0xcdffff }
};

// Most buildings face the square, rather than one of the compass axes.
struct Frame {
    Vec3 base, front;
    Vec3 at(float x, float y, float z = 0) const { return base + cross(Up, front) * x + Up * y + front * z; }
};

struct TownView {
    Raster& r;
    int id;
    float time;
    Vec3 player;
    bool showcase, completed;
    const Town& town;
    const Palette& paint;

    Vec3 lot(int n) const { return town.at(Lots[n].x, Lots[n].z); }
    bool near(Vec3 pos) const { return !showcase && distance(r.eye, pos) < 26; }
    // Intersect the chase camera sightline with the footprint and height of
    // each structure. A market close-up uses the camera itself as the target.
    bool obstructs(Vec3 p, float width, float height) const
    {
        if (showcase) return false;
        Vec3 line = player - r.eye;
        float d = line.x * line.x + line.z * line.z;
        if (d < .01f) return false;
        Vec3 v = p - r.eye;
        float t = (v.x * line.x + v.z * line.z) / d;
        if (t > 1.f || t * std::sqrt(d) < -width) return false;
        Vec3 delta = v - line * clamp01(t);
        return -delta.y < height + .55f && std::hypot(delta.x, delta.z) < width + .65f;
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color tint, float glow = .15f) const
    {
        r.face(a, b, c, tint, glow);
        r.face(c, d, a, tint, glow);
    }
    void panel(Frame f, float w, float h, Color color, float glow = .22f) const
    {
        quad(f.at(-w * .5f, 0), f.at(w * .5f, 0), f.at(w * .5f, h), f.at(-w * .5f, h), color, glow);
    }
    void box(Frame f, float w, float h, float d, Color tint, float glow = .14f) const
    {
        Vec3 a = f.at(-w * .5f, 0, d * .5f), b = f.at(w * .5f, 0, d * .5f);
        Vec3 c = f.at(w * .5f, 0, -d * .5f), e = f.at(-w * .5f, 0, -d * .5f);
        auto up = Up * h;
        // These are closed solids. Skip the three or more concealed faces
        // before rasterizing the building or counter in front of the lens.
        Vec3 eye = r.eye - f.base;
        float x = dot(eye, cross(Up, f.front)), z = dot(eye, f.front);
        if (z > d * .5f) quad(a, b, b + up, a + up, tint, glow);
        if (x > w * .5f) quad(b, c, c + up, b + up, tint, glow);
        if (z < -d * .5f) quad(c, e, e + up, c + up, tint, glow);
        if (x < -w * .5f) quad(e, a, a + up, e + up, tint, glow);
        if (eye.y > h) quad(a + up, b + up, c + up, e + up, tint, glow);
        if (eye.y < 0) quad(a, b, c, e, tint, glow);
    }
    void column(Vec3 a, float h, float radius, Color color, float glow = .18f, int sides = 8) const
    {
        r.pole(a, a + Up * h, radius, radius, color, sides, glow);
    }
    void flag(Vec3 p, float size) const
    {
        column(p, 1.25f * size, .045f * size, paint.timber);
        Vec3 start = p + Up * (1.25f * size);
        r.orb(start, { .085f, .085f, .085f }, paint.trim, 6, 3, .65f);
        auto hem = [&](float t, float y) {
            return start
                + Vec3 { 1.37f * t, y * (1 - .76f * t) - .09f - .14f * t,
                      .19f * std::sin(8 * t - time * 4 + p.z) }
                * size;
        };
        for (int i = 0; i < 5; ++i) {
            float a = i * .2f, b = a + .2f;
            quad(
                hem(a, 0), hem(b, 0), hem(b, -.56f), hem(a, -.56f), i == 1 ? paint.trim : paint.banner, .42f);
        }
    }
    // A painted fluke, blossom or snow crystal. The same coat of arms is
    // stitched into each town's banners, merchant's sign and civic buildings.
    void emblem(Frame f, float size) const
    {
        auto at = [&](float x, float y) { return f.at(size * x, size * y); };
        if (id == 0) {
            for (float s : { -1.f, 1.f }) {
                Vec3 end = at(.98f * s, .74f), base = at(.38f * s, -.14f);
                quad(at(0, -.38f), base, end, at(.36f * s, .56f), Gold, .93f);
                r.face(at(0, -.38f), at(.36f * s, .56f), at(0, .27f), Gold, .93f);
                r.face(base, end, at(.84f * s, .08f), Ivory, .9f);
            }
            quad(at(-.24f, 0), at(.24f, 0), at(.11f, -.78f), at(-.16f, -.66f), Gold, .93f);
        } else {
            int n = id == 1 ? 5 : 6;
            for (int i = 0; i < n; ++i) {
                float a = i * 2 * Pi / n;
                auto ray = [&](float t, float offset = 0) {
                    return at(t * std::sin(a) + offset * std::cos(a), t * std::cos(a) - offset * std::sin(a));
                };
                float w = id == 1 ? .33f : .16f;
                quad(ray(0), ray(.64f, w), ray(1), ray(.64f, -w), id == 1 ? 0xffdadd : paint.glass, .96f);
                if (id == 2)
                    for (float s : { -1.f, 1.f })
                        r.face(ray(.22f), ray(.46f), ray(.69f, .31f * s), Ivory, .93f);
            }
        }
    }

    // The bell swings from its crown. Lean all the rings and the clapper
    // about the same pivot, keeping the rim level with the mouth.
    void bell(Vec3 p, float size) const
    {
        float swing = completed ? .18f * std::sin(2.6f * time + p.x) : 0;
        Vec3 down = normalized({ swing, -1, 0 }) * size;
        auto turn = [&](float top, float bottom, float a, float b, Color color) {
            r.pole(p + down * top, p + down * bottom, a * size, b * size, color, 10, .45f);
        };
        turn(0, .25f, .12f, .34f, 0xcf6818);
        turn(.24f, .72f, .34f, .42f, 0xffb11a);
        turn(.69f, .88f, .42f, .58f, 0xdb7016);
        turn(.87f, .96f, .59f, .59f, Gold);
        turn(.95f, .97f, .5f, .48f, paint.timber);
        auto clapper = p + down * .99f + Vec3 { swing * .74f * size, 0, 0 };
        r.orb(clapper, Vec3 { .14f, .17f, .14f } * size, Gold, 6, 4, .68f);
    }

    void lantern(Vec3 p, float size) const
    {
        auto glow = mix(paint.glass, Ivory, .22f + .18f * std::sin(time * 3 + p.z));
        column(p - Up * (.29f * size), .58f * size, .128f * size, paint.timber, .25f, 6);
        if (id == 2) {
            r.pole(p - Up * (.38f * size), p, 0, .22f * size, 0x24aaff, 6, .86f);
            r.pole(p, p + Up * (.27f * size), .22f * size, .1f * size, glow, 6, 1);
        } else {
            r.orb(p, Vec3 { .205f, .263f, .205f } * size, glow, 8, 5, 1);
            if (id == 1) {
                for (float s : { -1.f, 1.f })
                    column(p + Up * (.14f * s * size), .029f * size, .187f * size, 0xff4537, .98f);
                r.pole(p - Up * (.25f * size), p + Vec3 { .06f * std::sin(time + p.z), -.54f, 0 } * size,
                    .017f * size, .064f * size, paint.banner, 5, .65f);
            }
        }
        r.sparkle(p, glow, .93f * size, int(50 + 128 * r.darkness));
    }
    void banner(Frame f, float height) const
    {
        panel(f, .76f, height, paint.banner, .42f);
        r.face(f.at(-.38f, 0), f.at(.38f, 0), f.at(0, -.29f), paint.banner, .42f);
        panel({ f.at(0, height - .055f, .009f), f.front }, .85f, .065f, paint.trim, .65f);
        for (float s : { -1.f, 1.f })
            panel({ f.at(s * .335f, 0, .01f), f.front }, .026f, height, paint.trim, .66f);
        emblem({ f.at(0, height * .52f, .02f), f.front }, std::min(.3f, height * .45f));
    }
    void window(Frame f, float w, float h, bool door = false) const
    {
        auto pane = [&](float width, float rise, float offset, Color color, float glow) {
            Vec3 a = f.at(-width / 2, 0, offset), b = f.at(width / 2, 0, offset);
            quad(a, b, b + Up * rise, a + Up * rise, color, glow);
            r.face(a + Up * rise, b + Up * rise, f.at(0, rise + width * .37f, offset), color, glow);
        };
        pane(w + .16f, h + .05f, 0, paint.timber, .27f);
        pane(w, h, .012f, door ? 0x724231 : paint.glass, door ? .25f : .92f);
        panel({ f.at(0, 0, .021f), f.front }, .058f, h + w * .36f, paint.timber);
        panel({ f.at(0, h * .57f, .023f), f.front }, w, .06f, door ? paint.trim : paint.timber);
        panel({ f.at(0, -.06f, .026f), f.front }, w + .22f, .096f, paint.trim, .44f);
        if (door)
            r.orb(f.at(w * .2f, h * .42f, .04f), { .067f, .067f, .067f }, paint.trim, 6, 3, .6f);
        else if (r.darkness > .1f)
            r.sparkle(f.at(0, h * .6f, .1f), paint.glass, w * 1.25f, int(95 * r.darkness));
    }

    // Overlapping courses taper toward the ridge. Petalwick has turned-up
    // eaves, whereas Frostcoil roofs have a layer of snow and hanging icicles.
    void roof(Vec3 base, float radius, float h, int n, float angle) const
    {
        if (!r.visible(base + Up * (h * .5f), std::hypot(radius * 1.04f, h * .5f + .12f))) return;
        bool detail = near(base);
        int courses = detail ? 4 : 2;
        float slope = id == 1 ? .28f : .08f;
        for (int i = 0; i < n; ++i) {
            auto corner = [&](float j, float t, float extra) {
                float width = (1 - t) * (1 - slope * t) + extra;
                float turn = id == 1 && n == 4 ? .18f * std::abs(std::cos(j * Pi)) * (1 - t) * (1 - t) : 0;
                return base + forward(angle + 2 * Pi * j / n) * (radius * width) + Up * (h * t + turn);
            };
            auto edge = [&](float j, float t, float extra) {
                Vec3 a = corner(i, t, extra), b = corner(i + 1, t, extra);
                return a + (b - a) * j - Up * (id == 1 && j == .5f ? .18f * (1 - t) * (1 - t) : 0.f);
            };
            int halves = id == 1 ? 2 : 1;
            for (int k = 0; k < halves; ++k) {
                float a = float(k) / halves, b = float(k + 1) / halves;
                Vec3 l = edge(a, 0, 0), m = edge(b, 0, 0);
                r.face(l, m, base, paint.timber);
                quad(l, m, m - Up * .106f, l - Up * .106f, paint.trim, .42f);
                for (int j = 0; j < courses; ++j) {
                    float t = float(j) / courses, u = float(j + 1) / courses;
                    Vec3 v = edge(a, t, j ? .032f : 0), w = edge(b, t, j ? .032f : 0);
                    Color tone = mix(paint.roof, paint.tiles, .50f + .36f * u);
                    if (id == 2 && j == courses - 1) tone = 0xdafaff;
                    quad(v, w, edge(b, u, 0), edge(a, u, 0), tone, .27f);
                    if (detail && n == 4 && j < 3) {
                        // Glazed tiles catch the light on alternating shingles.
                        int count = (7 - 2 * j) / halves;
                        for (int l = (i + j) % 2; l < count; l += 2) {
                            float m = a + (b - a) * l / count, d = (b - a) * .72f / count;
                            Vec3 rise = Up * .012f;
                            Vec3 left = edge(m, t, j ? .032f : 0), right = edge(m + d, t, j ? .032f : 0);
                            quad(left + rise, right + rise, right * .55f + edge(m + d, u, 0) * .45f + rise,
                                left * .55f + edge(m, u, 0) * .45f + rise, mix(tone, paint.trim, .11f), .26f);
                        }
                    }
                    if (j)
                        quad(v, w, edge(b, t - .044f, 0), edge(a, t - .044f, 0),
                            id == 2 ? paint.trim : paint.roof, .32f);
                }
                if (id == 2 && detail)
                    r.pole(l, l - Up * (.22f + .1f * (i % 3)), .095f, 0, 0x99faff, 5, .67f);
            }
            if (detail && (n == 4 || i % 2 == 0))
                r.pole(corner(i, 0, .01f), base + Up * h, .034f, .015f, paint.trim, 5, .47f);
        }
    }

    void beacon(Vec3 p, float size) const
    {
        Vec3 core = p + Up * (size * (.71f + .08f * std::sin(time * 2)));
        r.pole(core - Up * (.59f * size), core, 0, .35f * size, 0x279dff, 6, .74f);
        r.pole(core, core + Up * (.65f * size), .35f * size, 0, 0x74ffff, 6, .94f);
        r.sparkle(core, 0x62faff, 1.69f * size, 218, true);
        for (int i = 0; i < 8; ++i) {
            float a = time + i * Pi / 4;
            auto p = core + (forward(a) * .66f + Up * (.28f * std::cos(a))) * size;
            r.orb(p, Vec3 { .055f, .055f, .055f } * size, Ivory, 5, 3, 1);
            r.sparkle(p, Aqua, .27f * size, 176);
        }
    }

    // The restored gate and the host's stall share a local festival emblem.
    void festival(Frame f, float size) const
    {
        auto at = [&](float x, float y, float z = 0) { return f.at(x * size, y * size, z * size); };
        if (id == 0) {
            box({ f.base, f.front }, 1.65f * size, .39f * size, .35f * size, Gold, .63f);
            for (int i = -1; i <= 1; ++i) {
                auto point = at(.83f * i, i ? 1.03f : 1.39f);
                r.face(at(.55f * i - .28f, .38f), at(.55f * i + .28f, .38f), point, Gold, .76f);
                r.orb(point, Vec3 { .115f, .115f, .115f } * size, Ivory, 7, 4, 1);
                r.sparkle(point, Gold, .49f * size, 181, true);
            }
            r.orb(at(0, .28f), Vec3 { .24f, .25f, .27f } * size, 0x09d9a1, 6, 4, .83f);
        } else if (id == 1) {
            for (int i = 0; i < 5; ++i) {
                float a = i * 2 * Pi / 5;
                auto p = at(.43f * std::sin(a), .69f + .43f * std::cos(a));
                r.orb(p, Vec3 { .34f, .34f, .19f } * size, 0xff6798, 7, 4, .56f);
            }
            r.orb(at(0, .69f), Vec3 { .31f, .31f, .28f } * size, Gold, 8, 5, .92f);
            r.sparkle(at(0, .69f, .29f), Gold, .48f * size, 172, true);
        } else {
            beacon(f.base, size);
        }
    }

    // Fluted gold dome and open lantern floor above Crownspire's main keep.
    void belfry(Vec3 base, float radius) const
    {
        if (!r.visible(base + Up * 3.3f, 4.4f)) return;
        r.pole(base, base + Up * .24f, radius * 1.23f, radius, paint.roof, 12, .3f);
        column(base + Up * .11f, .13f, radius * 1.17f, paint.trim, .61f, 12);
        const Vec3 top = base + Up * 2.26f;
        for (int i = 0; i < 6; ++i) {
            auto normal = forward(i * Pi / 3 + Pi / 6);
            Vec3 p = base + normal * (radius * .85f);
            column(p, 2.26f, .19f, paint.wall);
            column(p + Up * .26f, .26f, .28f, paint.stone);
            r.pole(p + Up * 1.88f, p + Up * 2.26f, .21f, .44f, paint.trim, 7, .52f);
        }
        bell(top, 1.58f);
        column(top, .23f, radius * 1.18f, paint.timber, .34f, 12);
        column(top + Up * .11f, .12f, radius * 1.24f, paint.trim, .74f, 12);
        const float profile[] = { 1.06f, .96f, .78f, .42f, .077f };
        for (int i = 0; i < 12; ++i) {
            auto arc = [&](int j, int h) {
                return top + forward(j * Pi / 6) * (radius * profile[h]) + Up * (.21f + .63f * h);
            };
            for (int h = 0; h < 4; ++h) {
                quad(arc(i, h), arc(i + 1, h), arc(i + 1, h + 1), arc(i, h + 1),
                    i % 2 ? 0xf99e21 : 0xffcf42, .37f);
                if (near(base))
                    r.pole(arc(i, h), arc(i, h + 1), .066f, .058f, Ivory, 4, .68f);
            }
        }
        Vec3 peak = top + Up * 2.94f;
        r.orb(peak, { .29f, .39f, .29f }, Gold, 7, 4, .75f);
        flag(peak, 1.54f);
    }

    void blossomBranch(Frame f, float size) const
    {
        Vec3 base = f.base;
        if (!r.visible(base, 2.6f * size)) return;
        bool detail = near(base);
        for (int j = 0; j < 3; ++j) {
            Vec3 tip = f.at((j - 1.f) * .74f * size, (j == 1 ? 1.16f : .68f) * size, .32f * size);
            r.pole(base, tip, .13f * size, .05f * size, paint.timber, 6);
            r.orb(tip, Vec3 { .83f, .49f, .59f } * size, j == 0 ? 0xcf2364 : 0xf54990, 7, 4, .4f);
            if (!detail || !r.visible(tip, 1.06f * size)) continue;
            for (int k = 0; k < 4; ++k) {
                float a = k * Pi / 2;
                auto pos = tip + (forward(a) * .49f + Up * (.17f + .21f * std::sin(k * 5.1f + j))) * size;
                r.orb(pos, Vec3 { .41f, .32f, .34f } * size, (k + j) % 3 ? 0xff74a7 : 0xffb6cb, 6, 3, .47f);
            }
        }
        if (!detail) return;
        for (int k = 0; k < 6; ++k) {
            float t = std::fmod(time * .29f + k * .17f + 1.f, 1.f);
            auto p = f.at(size * (std::sin(15.f * k + t) + .4f * t), size * (.65f - 3.f * t), .84f * size);
            float w = .055f * size;
            Vec3 line = forward(k + 9.f * t) * w;
            quad(p - line, p - Up * w, p + line, p + Up * w, k % 2 ? 0xffadcf : 0xff507d, .73f);
        }
    }

    void iceSpire(Vec3 p, float size) const
    {
        if (!r.visible(p + Up * (size * 1.6f), size * 1.99f)) return;
        // Slender crystal blades support the beacon high above the ice.
        for (int i = 0; i < 6; ++i) {
            auto axis = forward(i * Pi / 3);
            Vec3 root = p + axis * (.53f * size);
            Vec3 edge = root + (axis * .23f + Up * .28f) * size;
            Vec3 tip = edge + (axis * .24f + Up * (i % 2 ? .81f : .58f)) * size;
            r.pole(root, edge, .33f * size, .21f * size, 0x3767d8, 5, .44f);
            r.pole(edge, tip, .21f * size, 0, i % 2 ? 0x82f5ff : 0x43cffb, 5, .67f);
            r.sparkle(tip, paint.glass, size * .23f, 141);
        }
        r.pole(p, p + Up * (.6f * size), size * .81f, size * .43f, paint.roof, 8, .4f);
        column(p + Up * (.56f * size), .13f * size, size * .47f, paint.glass, .98f);
        Vec3 center = p + Up * (1.56f * size);
        auto orbit = [&](float a) {
            return center + (forward(a) + Up * (.48f * std::sin(a + time * .81f))) * (.79f * size);
        };
        Vec3 last = orbit(0);
        for (int j = 1; j <= 20; ++j) {
            auto v = orbit(j * Pi * .1f);
            r.pole(last, v, .024f * size, .024f * size, Ivory, 4, .85f);
            last = v;
        }
        if (completed) {
            beacon(p + Up * (.69f * size), 1.66f * size);
        } else {
            // Keep the beacon unlit until the keeper has been given ore.
            Vec3 root = p + Up * (.69f * size);
            r.pole(root, center, 0, .41f * size, 0x392667, 6, .18f);
            r.pole(center, center + Up * (.77f * size), .41f * size, 0, 0x526eb8, 6, .28f);
        }
    }

    void tower(Vec3 base, float w, float h, bool main) const
    {
        const bool detail = near(base);
        column(base - Up * .65f, h + .65f, w, paint.wall);
        column(base - Up * .67f, 1.07f, w * 1.05f, paint.stone);
        column(base + Up * (h - .22f), .24f, w * 1.09f, paint.timber);
        column(base + Up * (h - .12f), .08f, w * 1.13f, paint.trim, .56f);
        int floors = std::max(1, int(h / 2));
        float pitch = h / floors;
        for (int j = 0; j < floors; ++j) {
            if (j) column(base + Up * (pitch * j), .12f, w * 1.03f, paint.stone);
            for (int i = 0; i < 8; ++i) {
                auto normal = forward((i + .5f) * Pi / 4);
                if (dot(normal, r.eye - base) < 0 || (!detail && i % 2)) continue;
                Frame wall { base + Up * (pitch * j) + normal * (w * .926f), normal };
                if (detail && w > 1) {
                    // Square-cut stones follow each face of the octagonal keep.
                    for (int k = 0; k < 4; ++k) {
                        float dx = ((i * 7 + k * 3) % 5 - 2) * w * .09f;
                        panel({ wall.at(dx, k * .47f + .08f), normal }, w * .22f, .15f,
                            mix(paint.wall, paint.stone, k % 2 ? .3f : .48f));
                    }
                    wall.base += normal * .009f;
                }
                if (main && i % 2 == 0 && j == floors - 1)
                    banner({ wall.at(0, .58f), normal }, pitch - .76f);
                else if (detail)
                    window({ wall.at(0, .58f), normal }, std::min(.5f, w * .4f), .74f);
                else
                    panel({ wall.at(0, .55f), normal }, .46f, .81f, paint.glass, .92f);
            }
        }
        Vec3 tip = base + Up * h;
        float cap = w * (id == 2 ? 2.18f : 1.7f);
        if (id == 0 && main) {
            belfry(tip, w);
            return;
        }
        if (id == 2 && main) {
            iceSpire(tip, w * 1.19f);
            return;
        }
        if (id == 1) {
            for (int k = 0; k < (main ? 3 : 2); ++k) {
                float d = 1.f - .19f * k;
                roof(tip, w * 1.67f * d, 1.64f * d, 4, Pi / 4);
                if (detail && main) {
                    for (float s : { -1.f, 1.f }) {
                        auto pos = tip + Vec3 { s, 0.f, 1.f } * (w * 1.03f * d);
                        column(pos - Up * .38f, .46f, .023f, paint.timber);
                        lantern(pos - Up * .57f, .96f);
                    }
                }
                if (k < (main ? 2 : 1)) {
                    column(tip, .98f, w * .79f * d, paint.timber);
                    column(tip + Up * .62f, .26f, w * .81f * d, paint.glass, .88f);
                }
                tip += Up * (1.12f * d);
            }
            tip += Up * .31f;
            if (main) {
                blossomBranch({ tip - Up * .18f, { 0, 0, 1 } }, 1.67f);
                return;
            }
        } else {
            roof(tip, w * 1.31f, cap, 8, 0);
            tip += Up * cap;
        }
        r.orb(tip, { .145f, .21f, .145f }, paint.trim, 6, 4, .79f);
        if (completed && id == 2 && w > 1)
            beacon(tip, .84f);
        else if (id == 0)
            flag(tip, .83f);
        else
            r.sparkle(tip, paint.glass, .47f, 158, true);
    }

    void house(int index) const
    {
        auto p = lot(index);
        float w = Lots[index].radius;
        float height = index == 6 ? 13.f : index >= 4 ? 9.f : 6.f;
        if (!r.visible(p + Up * (height * .5f), height * .5f + 1.4f)
            || obstructs(p, w + .24f, height))
            return;
        r.disc(p, w * 1.38f, w * 1.38f, Ink, 87);
        if (index == 6) {
            tower(p, w, id == 0 ? 4.71f : id == 1 ? 4.25f : 6.75f, true);
            for (int s : { -1, 1 }) {
                Vec3 q = p + Vec3 { s * 1.54f, 0, .91f };
                tower(q, .79f, id == 1 ? 3.4f : 4.5f, false);
            }
            Frame doorway { p + Vec3 { 0, 0, w - .1f }, { 0, 0, 1 } };
            box(doorway, 1.9f, 2.19f, .38f, paint.stone);
            window({ doorway.at(0, .01f, .21f), doorway.front }, 1.17f, 1.54f, true);
            return;
        }
        if (index >= 4) {
            tower(p, w, index == 4 ? 4.75f : 5.32f, false);
            return;
        }
        float angle = std::atan2(-Lots[index].x, Lots[index].z);
        float half = w * .84f;
        Frame f { p, forward(angle) };
        float h = index < 2 ? 2.47f : 3.58f;
        box({ p - Up * .55f, f.front }, half * 2, h + .55f, half * 2, paint.wall);
        box({ p - Up * .7f, f.front }, half * 2 + .12f, 1.12f, half * 2 + .12f, paint.stone);
        box({ p + Up * (h - .21f), f.front }, half * 2 + .12f, .21f, half * 2 + .12f, paint.timber);
        roof(p + Up * h, w * 1.55f, id == 1 ? 1.46f : 2.08f, 4, angle + Pi * .25f);
        if (id == 1)
            blossomBranch({ f.at(.27f, h + .96f, 0), f.front }, .95f);
        if (!near(p) && !showcase) return;
        for (int i = 0; i < 4; ++i) {
            Vec3 norm = forward(angle + i * Pi * .5f);
            Frame wall { p + norm * (half + .01f), norm };
            auto q = wall.at(half, .29f);
            column(q, h - .28f, .107f, paint.timber, .21f, 6);
            if (dot(norm, r.eye - p) < 0) continue;
            if (showcase) {
                window({ wall.at(0, .74f), norm }, .64f, .81f);
                continue;
            }
            for (int k = 0; k < 6; ++k) {
                float dx = (k - 2.5f) * half * .32f;
                panel({ wall.at(dx, .19f, .062f), norm }, half * .29f, .18f,
                    mix(paint.stone, paint.wall, k % 2 ? .19f : .08f));
            }
            if (i == 0) {
                window({ wall.at(0, 0, .074f), norm }, .82f, 1.29f, true);
                for (int s : { -1, 1 })
                    lantern(wall.at(.95f * s, 1.32f, .24f), .78f);
            } else {
                for (int s : { -1, 1 })
                    window({ wall.at(.58f * s, .73f), norm }, .52f, .74f);
                if (id == 1) {
                    box({ wall.at(0, .51f, .112f), norm }, 1.85f, .16f, .26f, paint.timber);
                    for (int blossom = 0; blossom < 8; ++blossom) {
                        auto q = wall.at((blossom - 3.5f) * .213f, .72f, .182f);
                        r.orb(q, { .165f, .117f, .116f }, 0x5b993a, 6, 3, .34f);
                        r.orb(q + Up * (.102f + .057f * std::sin(float(blossom * 5))) + norm * .079f,
                            { .127f, .117f, .116f }, blossom % 3 ? 0xff71ad : 0xffc2cc, 6, 3, .59f);
                    }
                }
            }
            panel({ wall.at(0, 1.85f), norm }, half * 2, .13f, paint.timber);
            if (index >= 2) {
                if (i == 0)
                    banner({ wall.at(0, 2.34f), norm }, .92f);
                else
                    window({ wall.at(0, 2.26f), norm }, .52f, .65f);
            }
        }
        if (showcase) return;
        Vec3 chimney = f.at(-.82f, h + .29f, -.59f);
        box({ chimney, f.front }, .39f, 1.81f, .42f, paint.stone);
        box({ chimney + Up * 1.74f, f.front }, .53f, .21f, .54f, paint.timber);
        for (int i = 0; i < 3; ++i) {
            auto t = std::fmod(time * .54f + i / 3.f + index * .7f, 1.f);
            float size = .18f * (1 - t) + .04f;
            r.orb(
                chimney + Vec3 { .5f * t, 2.13f + t * 1.27f, 0 }, { size, size, size }, 0xdacdcc, 5, 3, .3f);
        }
    }

    void gate() const
    {
        Vec3 a = lot(7), b = lot(8);
        Vec3 start = (a + b) * .5f;
        Vec3 front { 0, 0, 1 };
        for (auto p : { a, b }) {
            if (obstructs(p, .52f, 5)) continue;
            Vec3 top { p.x, start.y + 3.92f, p.z };
            float h = top.y - p.y;
            column(p - Up * .5f, h + .5f, .46f, id == 1 ? paint.timber : paint.wall);
            column(p - Up * .5f, 1, .58f, paint.stone);
            column(top - Up * .55f, .62f, .59f, paint.timber);
            column(top - Up * .52f, .14f, .61f, paint.trim, .44f);
            r.disc(p, .83f, .83f, Ink, 100);
            if (id == 1) {
                roof(top, 1.36f, 1.19f, 4, Pi / 4);
                blossomBranch({ top + Up * .77f, front }, .97f);
            } else if (id == 2) {
                roof(top, 1.12f, 1.15f, 8, 0);
                for (int i = -1; i <= 1; ++i) {
                    auto base = top + Vec3 { i * .37f, .31f, 0 };
                    auto edge = base + Vec3 { i * .13f, i ? .53f : .88f, 0 };
                    r.pole(base, edge, .14f, .26f, 0x4877ff, 5, .48f);
                    r.pole(edge, edge + Vec3 { i * .18f, i ? .53f : 1.18f, 0 }, .26f, 0, paint.glass, 5, .92f);
                    r.sparkle(edge, Aqua, .56f, 169);
                }
            } else {
                roof(top, 1.f, 1.22f, 8, 0);
                column(top + Up * 1.06f, .24f, .19f, paint.trim, .67f);
                flag(top + Up * 1.24f, .78f);
            }
            for (float sign : { -1.f, 1.f }) {
                banner({ p + front * sign * .48f + Up * 1.22f, front * sign }, 1.68f);
            }
        }
        if (obstructs(start + Up * 3.32f, 1.3f, 1.57f) && r.eye.y > start.y + 3) return;
        // Leave the central lane and the view through the gate open.
        if (!showcase && (r.eye.z - start.z) * (player.z - start.z) <= 0) return;
        box({ start + Up * 3.63f, front }, 6.6f, .37f, .62f, paint.timber);
        box({ start + Up * 3.96f, front }, 6.86f, .11f, .71f, paint.trim);
        for (float s : { -1.f, 1.f }) {
            Vec3 q = start + Vec3 { s * 2.25f, 2.76f, 0 };
            r.pole(q + Vec3 { .54f * s, -.19f, 0 }, q + Vec3 { -1.1f, 1, 0 }, .19f, .26f, paint.timber, 6);
            if (id == 0) {
                bell(q + Vec3 { .12f * s, .93f, .39f }, .84f);
            } else {
                column(q + Up * .29f, .67f, .025f, paint.timber);
                lantern(q, 1.16f);
            }
        }
        if (completed) {
            Vec3 crest = start + Up * 4.07f;
            festival({ crest, front }, 1.16f);
            for (float s : { -1.f, 1.f }) {
                for (int i = 0; i < 3; ++i) {
                    auto p = crest + Vec3 { s * (1.17f + .37f * i), .20f, 0 };
                    if (id == 1) {
                        r.orb(p, { .23f, .23f, .23f }, i % 2 ? 0x75cf45 : 0xf2264d, 7, 4, .46f);
                        column(p + Up * .19f, .13f, .028f, paint.timber);
                    } else {
                        r.orb(p, { .113f, .156f, .113f }, paint.glass, 6, 4, .96f);
                    }
                    r.sparkle(p, paint.glass, .54f, int(133 + 77 * std::sin(4 * time + i)), true);
                }
            }
        }
        // Bunting on a sagging cord.
        auto cord = [&](float i) {
            return start + Vec3 { i, 3.44f + .064f * i * i, .09f * std::sin(i + 2 * time) };
        };
        for (int i = -4; i <= 4; ++i) {
            Vec3 left = cord(.44f * i - .22f), right = cord(.44f * i + .22f);
            r.pole(left, right, .024f, .024f, paint.timber, 4);
            auto mid = (left + right) * .5f;
            if (id == 1 && i % 2 == 0) {
                lantern(mid - Up * .17f, .86f);
            } else if (id == 2) {
                r.pole(mid, mid - Up * (i % 2 ? .31f : .56f), .126f, 0, paint.trim, 5, .8f);
            } else {
                r.face(left, right, mid - Up * .43f, (i % 2) ? paint.banner : paint.trim, .51f);
            }
        }
    }

    void fountain() const
    {
        auto p = lot(10);
        if (!r.visible(p, 3) || obstructs(p, .86f, 1.8f)) return;
        column(p - Up * .26f, .65f, 1.05f, paint.stone, .18f, 12);
        column(p + Up * .36f, .12f, 1.09f, paint.trim, .34f, 12);
        column(p + Up * .46f, .029f, .93f, 0x53e5ff, .72f, 12);
        column(p, .99f, .26f, paint.wall);
        r.pole(p + Up * .91f, p + Up * 1.18f, .25f, .55f, paint.trim);
        column(p + Up * 1.16f, .085f, .54f, 0x65ddff, .75f);
        for (int i = 0; i < 7; ++i) {
            auto point = [&](float t) {
                return p + Up * (1.19f + .38f * t - 1.12f * t * t) + forward(i * .898f) * (.44f + .36f * t);
            };
            for (int j = 0; j < 4; ++j)
                r.pole(point(j * .25f), point((j + 1) * .25f), .039f, .032f, 0x54ccff, 4, .71f);
            r.sparkle(point(std::fmod(time * 1.53f + i * .28f, 1.f)), Ivory, .13f, 180, true);
        }
        auto jewel = p + Up * (1.75f + .07f * std::sin(time * 3));
        for (int i = 0; i < 6; ++i) {
            auto a = jewel + forward(i * Pi / 3 + time) * .234f,
                 b = jewel + forward((i + 1) * Pi / 3 + time) * .234f;
            r.face(a, b, jewel + Up * .31f, i % 2 ? paint.trim : Ivory, .86f);
            r.face(a, b, jewel - Up * .34f, paint.banner, .82f);
        }
        r.sparkle(jewel, paint.trim, .62f, 146);
    }

    void headwear(Frame f, float size, int role) const
    {
        auto at = [&](float x, float y, float z = 0) { return f.at(size * x, size * y, size * z); };
        float yaw = std::atan2(f.front.x, -f.front.z);
        bool detail = distance(f.base, r.eye) <= 13.f;
        auto oval = [&](Vec3 p, Vec3 shape, Color color, int n = 10, float glow = .43f) {
            if (!detail) n = 6;
            r.orb(p, shape * size, color, n, n / 2, glow, yaw);
        };
        if (role == 0 && id == 0) {
            // Saffron's enamel crown has alternating tall and short points.
            oval(at(0, .12f), { .332f, .22f, .31f }, 0xb50d49, 14);
            column(f.base, .134f, .398f, 0xec8b0d, .58f, 14);
            column(at(0, .018f), .032f, .413f, Gold, .87f, 14);
            for (int j = 0; j < 8; ++j) {
                auto radial = forward(yaw + j * Pi * .25f);
                auto root = f.base + radial * .287f + Up * .115f;
                auto tip = root + radial * .072f + Up * (j % 2 ? .162f : .285f);
                r.pole(root, tip, .13f, .028f, Gold, 5, .64f);
                oval(tip, { .048f, .055f, .048f }, Ivory, 6, .92f);
            }
            oval(at(0, .15f, .38f), { .137f, .154f, .052f }, Gold, 10, .69f);
            oval(at(0, .15f, .41f), { .105f, .127f, .066f }, 0xd5033e, 8, .56f);
            r.sparkle(at(-.03f, .202f, .48f), Ivory, .117f, 205, true);
            for (float s : { -1.f, 1.f }) {
                auto drop = at(s * .555f, -.433f, .059f + .057f * std::sin(time * 2 + s));
                oval(drop, { .067f, .082f, .067f }, Gold, 6, .75f);
                oval(drop - Up * .122f, { .074f, .109f, .074f }, 0x0befbf, 7, .74f);
            }
        } else if (role == 1 || (role == 0 && id == 1)) {
            oval(f.base, { .71f, .055f, .67f }, 0xf9b83e, 16);
            oval(at(0, .084f), { .414f, .236f, .402f }, 0xffd36d, 14);
            column(at(0, .033f), .107f * size, .411f * size, role ? paint.banner : 0x008967);
            for (int j = 0; j < (role ? 1 : 3); ++j) {
                Frame flower { at(.23f - .25f * j, .151f - .019f * j, j == 1 ? .41f : .36f), f.front };
                float scale = (j ? .665f : 1.f) * size;
                for (int k = 0; k < 5; ++k) {
                    float a = k * 2 * Pi / 5 + j;
                    auto petal = flower.at(.105f * std::sin(a) * scale, .105f * std::cos(a) * scale);
                    r.orb(petal, Vec3 { .095f, .095f, .076f } * scale,
                        j == 1 ? Ivory : j == 2 ? 0xe96798 : 0xff4571, 7, 4, .52f, yaw);
                }
                r.orb(flower.at(0, 0, .073f * scale), Vec3 { .078f, .078f, .073f } * scale, Gold, 7, 4, .83f);
            }
            if (role == 0) {
                auto stem = at(-.22f, .25f);
                auto leaf = at(-.4f + .035f * std::sin(time * 3), .496f, -.09f);
                r.pole(stem, leaf, .021f, .011f, 0x1d7958, 5);
                quad(stem, at(-.52f, .33f), leaf, at(-.27f, .406f), 0x4ea90c, .57f);
                r.face(at(-.31f, .338f), at(-.19f, .45f), at(-.07f, .38f), Lime, .43f);
            }
        } else if (role == 0) {
            // Skadi's hood and ear warmers are trimmed with glacial plumage.
            oval(at(0, .023f, -.12f), { .535f, .303f, .442f }, 0x3c247e, 14);
            oval(at(0, -.053f, -.025f), { .553f, .122f, .467f }, 0xede9ff, 14);
            for (float s : { -1.f, 1.f }) {
                auto ear = at(s * .54f, -.335f, -.011f);
                oval(ear, { .163f, .228f, .208f }, 0x613fb5, 12);
                oval(ear + f.front * .066f, { .138f, .186f, .183f }, Ivory, 10);
                for (int k = 0; k < 3; ++k) {
                    auto root = at(s * (.335f + .071f * k), .05f - .054f * k, .054f);
                    auto tip = at(s * (.47f + .141f * k), .425f - .153f * k, -.15f);
                    r.pole(root, tip, .102f, 0, k % 2 ? Aqua : 0xb9faff, 5, .76f);
                }
            }
            oval(at(0, .031f, .431f), { .152f, .151f, .064f }, paint.timber, 12);
            emblem({ at(0, .031f, .5f), f.front }, .122f);
        } else {
            oval(f.base, { .437f, .228f, .391f }, paint.banner, 12);
            oval(at(0, -.046f, .197f), { .464f, .063f, .43f }, paint.roof);
            column(at(0, .159f), .16f * size, .033f * size, paint.trim, .43f, 5);
            auto center = at(0, .296f);
            auto dir = forward(time * 7.f);
            for (float s : { -1.f, 1.f })
                r.pole(center, center + dir * (.37f * size * s), .024f, .061f, paint.trim, 4, .61f);
        }
    }

    void citizen(Frame f, int role) const
    {
        if (!r.visible(f.base + Up, 1.55f)) return;
        bool host = role == 0, detailed = distance(f.base, r.eye) < 15;
        float t = time + role * 1.79f;
        float size = host ? 1.f : .79f;
        float attention = clamp01(1.f - distance(f.base, player) * .13f);
        // Turn toward a nearby visitor without swivelling through the stall.
        if (role != 2) {
            auto offset = player - f.base;
            offset.y = 0;
            float turn = dot(cross(Up, f.front), normalized(offset));
            float angle = (host ? .47f : 1.f) * attention * turn + .067f * std::sin(t * 1.6f);
            f.front = normalized(f.front + cross(Up, f.front) * angle);
        }
        float yaw = std::atan2(f.front.x, -f.front.z);
        Vec3 side = cross(Up, f.front) * size;
        auto scales = role == 2 ? 0xb383ff : role == 1 ? 0x5ad397 : paint.scales;
        auto belly = host ? paint.belly : 0xffedb9;
        float greet = attention * clamp01((std::sin(t * 1.31f) - .72f) * 3.6f);
        Vec3 head = f.at(.065f * std::sin(t * 2), size * (1.6f + .041f * std::sin(t * 2.45f) - .1f * greet),
            .15f + greet * .066f);
        auto oval = [&](Vec3 p, Vec3 shape, Color color, int n = 10, float emission = .39f) {
            if (!detailed) n = 6;
            r.orb(p, shape * size, color, n, n / 2, emission, yaw);
        };
        r.disc(f.base, .81f, .69f, Ink, 102);
        Vec3 anchor = f.at(0, .25f);
        if (role == 2) {
            // The roaming snake's wake follows the curve of its patrol.
            auto last = anchor;
            for (int i = 1; i <= 12; ++i) {
                Vec3 q = f.at(.18f * (std::sin(4 * t - i * .63f) - std::sin(4 * t)), 0, -.14f * i);
                float d = .237f - i * .018f;
                q.y = ground(q.x, q.z) + d;
                r.pole(last, q, d + .018f, d, i % 4 ? scales : paint.banner, 7, .34f);
                r.orb(q, { d, d, d }, scales, 7, 4, .34f);
                last = q;
            }
        } else {
            oval(anchor, { .72f, .34f, .59f }, scales, 14);
            oval(anchor + Up * .19f, { .54f, .306f, .48f }, belly, 14);
            oval(anchor + Up * .246f, { .57f, .294f, .49f }, scales, 14);
        }
        r.pole(anchor, head, .325f * size, .28f * size, scales, 10, .34f);
        r.pole(anchor + f.front * .12f, head + f.front * .12f, .242f * size, .216f * size, belly, 9, .42f);
        auto neck = head - Up * (.49f * size);
        oval(neck, { .379f, .14f, .352f }, paint.banner);
        auto clasp = neck + f.front * (.34f * size) - Up * .043f;
        oval(clasp, { .12f, .128f, .07f }, paint.trim, 8, .7f);
        if (host) {
            Color gem = id == 0 ? 0x07dbb4 : id == 1 ? 0xf62d51 : 0x517aff;
            oval(clasp + f.front * .044f, { .079f, .096f, .064f }, gem, 7, .68f);
            for (float s : { -1.f, 1.f }) {
                auto collar = neck + side * (.225f * s);
                auto hem = f.at(.46f * s, .55f, -.22f);
                quad(collar + f.front * .077f, hem + f.front * .215f, hem - f.front * .33f,
                    collar - f.front * .21f, paint.banner, .58f);
                r.pole(collar + f.front * .077f, hem + f.front * .215f, .029f, .021f, paint.trim, 5, .57f);
            }
        } else if (role == 2 && detailed) {
            // A postal satchel, with one letter poking out.
            Frame bag { f.at(.253f, .578f, .23f), f.front };
            r.pole(neck - side * .21f, bag.at(0, .18f), .042f, .051f, 0x8a4526, 6);
            box(bag, .41f, .291f, .24f, 0x954626);
            box({ bag.at(0, .25f), bag.front }, .318f, .14f, .037f, Ivory, .48f);
            r.face(bag.at(-.205f, .29f, .13f), bag.at(.205f, .29f, .13f),
                bag.at(0, .115f, .15f), Gold, .59f);
        }
        auto local = [&](float x, float y, float z) {
            return head + side * x + (Up * y + f.front * z) * size;
        };
        oval(head, { .57f, .481f, .54f }, scales, 18);
        oval(local(0, -.17f, .244f), { .494f, .265f, .464f }, belly, 16);
        oval(local(0, -.06f, .35f), { .474f, .24f, .41f }, scales, 16);
        float blink = .09f + .91f * clamp01(std::abs(std::fmod(t, 4.1f) - 1.86f) * 10);
        for (float s : { -1.f, 1.f }) {
            // Keep the pupils together as they follow the visitor.
            Color iris = id == 0 ? 0x187877 : id == 1 ? 0x863572 : 0x3247b7;
            auto eye = local(s * .302f, .12f, .387f);
            float look = .013f * std::sin(t * 1.9f);
            auto pupil = local(s * .289f + look, .119f, .469f);
            oval(eye, { .174f, .204f * blink, .155f }, Ivory, 14, .63f);
            oval(pupil, { .143f, .179f * blink, .132f }, iris, 12, .42f);
            oval(pupil + (Up * (.017f * blink) + f.front * .024f) * size,
                { .126f, .154f * blink, .125f }, 0x100921, 14, .31f);
            if (blink > .53f) {
                oval(pupil + (f.front * .143f + Up * .071f) * size - side * .036f,
                    { .045f, .049f, .039f }, Ivory, 8, 1);
                if (detailed)
                    oval(pupil + (f.front * .141f - Up * .021f) * size + side * .06f,
                        { .024f, .024f, .026f }, 0xe2f8ff, 7, 1);
            }
            if (detailed) {
                oval(local(.404f * s, -.107f, .464f), { .093f, .049f, .091f }, 0xff8190);
                oval(local(.14f * s, .023f, .704f), { .027f, .033f, .034f }, 0x50203c, 8);
            }
        }
        float smile = .072f + .018f * std::sin(5 * t) + .021f * greet;
        oval(local(0, -.194f, .67f), { .167f, smile, .069f }, 0x40152f);
        oval(local(0, -.203f - smile * .36f, .703f), { .093f, smile * .54f, .042f }, 0xff6179);
        headwear({ local(0, .396f, -.06f), f.front }, size, role);
    }

    void shopSign(Frame f) const
    {
        // Painted timber cartouche on the valance with a gilt wing on either side.
        auto center = f.at(0, 2.707f, 1.065f);
        for (float s : { -1.f, 1.f }) {
            r.pole(f.at(0, 2.72f, 1.071f), f.at(s * .87f, 2.72f, 1.071f), .026f, .026f, paint.trim, 6, .61f);
            for (int j = 0; j < 3; ++j) {
                float rise = 2.545f + j * .085f;
                float w = .41f + .123f * j;
                quad(f.at(.16f * s, rise, 1.12f), f.at(w * s, rise, 1.12f),
                    f.at((w + .073f) * s, rise + .069f, 1.12f), f.at(.16f * s, rise + .069f, 1.12f),
                    j % 2 ? Ivory : Gold, .72f);
            }
        }
        r.pole(center, center + f.front * .074f, .299f, .277f, paint.trim, 12, .65f);
        r.pole(center + f.front * .073f, center + f.front * .092f, .248f, .233f, paint.roof, 12, .62f);
        emblem({ center + f.front * .103f, f.front }, .201f);
    }

    void provisions(Frame f, float s) const
    {
        // Decanters of healing tonic and the local trade goods.
        Vec3 bottle = f.at(s * 1.01f, .997f, .505f);
        auto elixir = s < 0 ? 0x27d8af : 0xf3347c;
        bool detail = distance(f.base, r.eye) < 13.f;
        if (!detail) {
            r.orb(bottle, { .136f, .158f, .136f }, elixir, 6, 4, .62f);
            column(bottle + Up * .11f, .16f, .068f, Gold, .66f, 5);
            Color goods = s > 0 ? 0xe62f45 : id == 0 ? Gold : id == 1 ? Lime : Aqua;
            for (float x : { .56f, .81f })
                r.orb(f.at(s * x, .97f, .73f), { .14f, .16f, .15f }, goods, 6, 4, .69f);
            return;
        }
        r.orb(bottle, { .136f, .158f, .136f }, elixir, 14, 7, .62f);
        column(bottle + Up * .105f, .129f, .068f, elixir, .49f);
        column(bottle + Up * .203f, .044f, .083f, Gold, .69f);
        column(bottle + Up * .246f, .059f, .054f, 0x914927);
        r.orb(bottle + f.front * .124f - Up * .019f, { .051f, .054f, .038f }, Ivory, 7, 4, .85f);
        r.sparkle(bottle + Up * .072f + f.front * .128f, Ivory, .106f, 183, true);
        Vec3 dish = f.at(s * .682f, .826f, .771f);
        r.pole(dish, dish + Up * .079f, .216f, .299f, paint.timber, 10, .32f);
        column(dish + Up * .064f, .035f, .298f, paint.trim, .58f, 10);
        for (int j = 0; j < 4; ++j) {
            Vec3 q = f.at(s * (.57f + (j % 2) * .218f), 1.016f, .653f + (j / 2) * .215f);
            if (s < 0 && id == 2) {
                auto tip = q + Up * (.17f + .145f * std::sin(float(j * 2)));
                r.pole(q - Up * .109f, tip, .109f, .081f, 0x397ec8, 5, .46f);
                r.pole(tip, tip + Up * .155f, .081f, 0, 0x5dffff, 5, .75f);
                r.sparkle(tip, Aqua, .22f, 160, true);
            } else if (s < 0 && id == 0) {
                for (int k = 0; k < 2 + ((j + 2) % 4); ++k)
                    column(q + Up * (k * .047f - .097f), .043f, .104f, Gold, .57f, 10);
            } else {
                Color tint = s > 0 ? 0xef183e : 0x7aca3c;
                r.orb(q, { .127f, .121f, .122f }, j % 2 ? tint : mix(tint, Gold, .25f), 12, 6, .53f);
                r.pole(q + Up * .096f, q + Up * .167f, .017f, .012f, 0x453021);
                r.face(q + Up * .126f, q + Up * .184f + f.front * .07f,
                    q + Up * .163f + Vec3 { .109f, 0, 0 }, 0x6dd148, .54f);
            }
        }
    }

    void letter(Frame f) const
    {
        // Lantern Post envelopes are fastened with a drop of violet wax.
        box(f, .31f, .203f, .026f, 0xffce83, .64f);
        r.face(f.at(-.154f, .202f, .015f), f.at(.154f, .202f, .015f),
            f.at(0, .071f, .027f), Ivory, .95f);
        r.orb(f.at(0, .084f, .031f), { .044f, .046f, .034f }, 0x833bc2, 8, 5, .59f);
    }

    void market() const
    {
        Vec3 p = lot(9);
        if (!r.visible(p + Up, 2.6f) || obstructs(p, 1.07f, 2.82f)) return;
        Frame f { p, { .6f, 0, .8f } };
        r.disc(p, 1.52f, 1.24f, Ink, 93);
        box({ f.at(0, -.18f, .68f), f.front }, 2.28f, .908f, .56f, paint.timber);
        box({ f.at(0, .72f, .68f), f.front }, 2.41f, .105f, .69f, paint.trim, .32f);
        box({ f.at(0, .821f, .69f), f.front }, .81f, .016f, .707f, paint.banner, .51f);
        for (float s : { -1.f, 1.f })
            box({ f.at(.333f * s, .837f, .69f), f.front }, .036f, .007f, .707f, Gold, .71f);
        for (int k = -4; k <= 4; ++k) {
            panel({ f.at(.251f * k, -.24f, .974f), f.front }, .239f, .94f,
                mix(paint.timber, paint.wall, k % 2 ? .11f : .22f));
        }
        // Brass studs, woven apron and local produce.
        for (float s : { -1.f, 1.f }) {
            panel({ f.at(.94f * s, -.21f, .984f), f.front }, .09f, .94f, paint.timber);
            r.orb(f.at(.94f * s, .58f, 1), { .042f, .042f, .042f }, paint.trim, 6, 4, .72f);
            column(f.at(s * 1.07f, -.38f), 3.42f, .086f, paint.timber);
            auto lamp = f.at(s * 1.09f + .062f * std::sin(2.7f * time + s), 2.089f, .65f);
            lantern(lamp, .79f);
            r.pole(lamp + Up * .202f, f.at(s * 1.09f, 2.81f, .65f), .019f, .019f, paint.timber, 6);
            if (id == 1 && s < 0 && near(p)) {
                auto note = lamp - Up * .648f + f.front * .022f;
                r.pole(lamp - Up * .267f, note + Up * .195f, .012f, .012f, Gold, 5, .62f);
                letter({ note, f.front });
            }
            provisions(f, s);
        }
        for (int i = 0; i < 9; ++i) {
            float a = (i - 4.5f) * .309f, b = a + .31f;
            auto tint = i % 2 == 0 ? paint.banner : Ivory;
            for (float s : { -1.f, 1.f })
                quad(f.at(a, 3.16f), f.at(b, 3.16f), f.at(b, 2.72f, 1.02f * s), f.at(a, 2.72f, 1.02f * s),
                    tint, .39f);
            float hem = 2.518f + .016f * std::sin(i + time * 2);
            panel({ f.at((a + b) * .5f, hem, 1.02f), f.front }, .31f, 2.723f - hem, tint, .45f);
            auto point = f.at((a + b) * .5f, hem - .098f, 1.032f);
            auto left = f.at(a, hem, 1.02f), right = f.at(b, hem, 1.02f);
            r.face(left, right, point, tint, .45f);
            for (auto corner : { left, right })
                r.pole(corner, point, .013f, .014f, paint.trim, 4, .59f);
        }
        if (distance(p, r.eye) < 13.f) {
            if (id == 0) {
                auto grip = f.at(.189f, 1.155f, .813f);
                column(grip - Up * .132f, .141f, .028f, paint.timber, .47f);
                r.orb(grip, { .044f, .047f, .044f }, Gold, 6, 4, .64f);
                auto rim = grip - Up * .294f;
                r.pole(rim, grip - Up * .108f, .128f, .051f, 0xffb11a, 8, .55f);
                column(rim - Up * .022f, .047f, .143f, Gold, .72f);
            } else if (id == 1) {
                letter({ f.at(.149f, .838f, .839f), f.front });
            } else {
                auto gem = f.at(.193f, .836f, .763f);
                column(gem, .039f, .148f, paint.roof);
                r.pole(gem + Up * .034f, gem + Up * .176f, .068f, .128f, 0x3587eb, 6, .61f);
                r.pole(gem + Up * .176f, gem + Up * .322f, .128f, 0, 0x92f5ff, 6, .77f);
                r.sparkle(gem + Up * .285f, Aqua, .22f, 171, true);
            }
        }
        shopSign(f);
        banner({ f.at(0, .27f, .996f), f.front }, .44f);
        if (completed) {
            for (float s : { -1.f, 1.f })
                festival({ f.at(s * .99f, 2.36f, 1.14f), f.front }, .35f);
        }
        citizen(f, 0);
    }

    void draw() const
    {
        if (!r.visible(town.at() + Up * 3, 14)) return;
        for (int i = 0; i < 7; ++i)
            house(i);
        gate();
        if (showcase || distance(r.eye, town.at()) > 33) return;
        market();
        fountain();
        if (std::hypot(r.eye.x - player.x, r.eye.z - player.z) < .01f) return;
        auto resident = town.at(3.21f, 2.83f);
        if (!obstructs(resident, .59f, 1.76f)) citizen({ resident, { -.78f, 0, .626f } }, 1);
        float phase = .52f * time + id;
        auto rover = town.at(2.12f * std::sin(phase), 2.04f + 1.37f * std::cos(phase));
        if (!obstructs(rover, .48f, 1.68f))
            citizen({ rover, normalized({ 2.12f * std::cos(phase), 0, -1.37f * std::sin(phase) }) }, 2);
    }
};
} // namespace

void drawSettlement(Raster& r, int index, float time, Vec3 player, bool showcase, bool completed)
{
    Town town = Towns.at(index);
    if (showcase) {
        town.x = .6f;
        town.z = -4;
    }
    TownView { r, index, time, player, showcase, completed, town, Paints[index] }.draw();
}
} // namespace snakecraft::wild
