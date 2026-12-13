#include "Settlements.hpp"
#include "Kingdom.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {

struct Palette {
    Color wall, stone, timber, roof, tiles, trim, banner, glass, scales, belly;
};
constexpr Palette Paints[] { { 0xffe09e, 0xaf8874, 0x702f37, 0x075757, 0x09b692, 0xffc646, 0xd11d48, 0xffeb84,
                                 0xffac1c, 0xfff0aa },
    { 0xffebce, 0xab5860, 0x9e293c, 0x87284e, 0xff653c, 0xffae49, 0xf32a6a, 0xffbf6e, 0xff86bc, 0xffe3de },
    { 0xb2dbf8, 0x788bad, 0x423d89, 0x333b96, 0x458bf5, 0xe2ffff, 0x9e46dc, 0x78fcff, 0x3bc8fa, 0xdbfcff } };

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
        quad(a, b, b + up, a + up, tint, glow);
        quad(b, c, c + up, b + up, tint, glow);
        quad(c, e, e + up, c + up, tint, glow);
        quad(e, a, a + up, e + up, tint, glow);
        quad(a + up, b + up, c + up, e + up, tint, glow);
        quad(a, b, c, e, tint, glow);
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
    void lantern(Vec3 p, float size) const
    {
        column(p - Up * (.29f * size), .58f * size, .126f * size, paint.timber, .25f, 6);
        r.orb(p, Vec3 { .196f, .244f, .196f } * size, paint.glass, 6, 4, 1);
        r.sparkle(p, paint.glass, .85f * size, int(65 + 132 * r.darkness));
    }
    void banner(Frame f, float height) const
    {
        panel(f, .67f, height, paint.banner, .45f);
        r.face(f.at(-.335f, 0), f.at(.335f, 0), f.at(0, -.29f), paint.banner, .45f);
        panel({ f.at(0, height - .082f, .009f), f.front }, .76f, .082f, paint.trim, .65f);
        float y = height * .46f;
        float size = std::min(1.f, height);
        quad(f.at(0, y + .34f * size, .02f), f.at(.213f, y, .02f), f.at(0, y - .34f * size, .02f),
            f.at(-.213f, y, .02f), paint.trim, .75f);
        panel({ f.at(0, y - .13f * size, .026f), f.front }, .09f, .26f * size, paint.banner);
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
        if (id == 1) {
            for (int k = 0; k < (main ? 3 : 2); ++k) {
                float d = 1.f - .19f * k;
                roof(tip, w * 1.67f * d, 1.64f * d, 4, Pi / 4);
                if (k < (main ? 2 : 1)) {
                    column(tip, .98f, w * .79f * d, paint.timber);
                    column(tip + Up * .62f, .26f, w * .81f * d, paint.glass, .88f);
                }
                tip += Up * (1.12f * d);
            }
            tip += Up * .31f;
        } else {
            roof(tip, w * 1.31f, cap, 8, 0);
            tip += Up * cap;
        }
        r.orb(tip, { .145f, .21f, .145f }, paint.trim, 6, 4, .79f);
        if (completed && id == 2 && w > 1)
            beacon(tip, main ? 2.1f : .84f);
        else if (main || id == 0)
            flag(tip, main ? 1.26f : .83f);
        else
            r.sparkle(tip, paint.glass, .47f, 158, true);
    }

    void house(int index) const
    {
        auto p = lot(index);
        float w = Lots[index].radius;
        if (!r.visible(p + Up * 3, 5) || obstructs(p, w + .24f, 6)) return;
        r.disc(p, w * 1.38f, w * 1.38f, Ink, 87);
        if (index == 6) {
            tower(p, w, id == 1 ? 4.25f : 6.75f, true);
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
        if (!near(p)) return;
        for (int i = 0; i < 4; ++i) {
            Vec3 norm = forward(angle + i * Pi * .5f);
            Frame wall { p + norm * (half + .01f), norm };
            auto q = wall.at(half, .29f);
            column(q, h - .28f, .107f, paint.timber, .21f, 6);
            if (dot(norm, r.eye - p) < 0) continue;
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
            roof(top, .96f, 1.3f, 8, 0);
            flag(top + Up * 1.24f, .78f);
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
            column(q + Up * .29f, .67f, .025f, paint.timber);
            lantern(q, 1.16f);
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
            r.face(left, right, (left + right) * .5f - Up * .43f, (i % 2) ? paint.banner : paint.trim, .51f);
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

    void citizen(Frame f, int role) const
    {
        if (!r.visible(f.base + Up, 1.55f)) return;
        bool host = role == 0, detailed = distance(f.base, r.eye) < 15;
        float t = time + role * 1.79f;
        float size = host ? 1.f : .79f;
        float yaw = std::atan2(f.front.x, -f.front.z);
        Vec3 side = cross(Up, f.front) * size;
        auto scales = role == 2 ? 0xb383ff : role == 1 ? 0x5ad397 : paint.scales;
        auto belly = host ? paint.belly : 0xffedb9;
        Vec3 head = f.at(.089f * std::sin(t * 2), size * (1.6f + .051f * std::sin(t * 2.45f)), .15f);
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
        oval(neck + f.front * (.34f * size), { .091f, .122f, .07f }, paint.trim, 8, .7f);
        auto local = [&](float x, float y, float z) {
            return head + side * x + (Up * y + f.front * z) * size;
        };
        oval(head, { .57f, .481f, .54f }, scales, 18);
        oval(local(0, -.17f, .244f), { .494f, .265f, .464f }, belly, 16);
        oval(local(0, -.06f, .35f), { .474f, .24f, .41f }, scales, 16);
        float blink = .09f + .91f * clamp01(std::abs(std::fmod(t, 4.1f) - 1.86f) * 10);
        for (float s : { -1.f, 1.f }) {
            oval(local(s * .302f, .12f, .382f), { .167f, .197f * blink, .146f }, Ivory, 14, .62f);
            oval(local(s * .303f, .119f, .441f), { .128f, .163f * blink, .129f }, 0x291431, 14);
            if (blink > .54f)
                oval(local(s * .303f + .029f, .18f, .555f), { .047f, .049f, .041f }, Ivory, 8, 1);
            if (detailed) {
                oval(local(.404f * s, -.107f, .464f), { .093f, .049f, .091f }, 0xff8190);
                oval(local(.14f * s, .023f, .704f), { .027f, .033f, .034f }, 0x50203c, 8);
            }
        }
        oval(local(0, -.194f, .674f), { .15f, .083f, .063f }, 0x4b1a34);
        oval(local(0, -.233f, .701f), { .091f, .045f, .037f }, 0xff7484);
        Vec3 hat = local(0, .396f, -.06f);
        if (host && id == 0) {
            column(hat, .16f, .36f, Gold, .66f, 12);
            for (int j = 0; j < 7; ++j) {
                Vec3 point = hat + forward(yaw + j * 2 * Pi / 7) * .27f;
                r.pole(point + Up * .129f, point + Up * .37f, .13f, 0, Gold, 5, .62f);
                oval(point + Up * .365f, { .053f, .068f, .053f }, Ivory, 6, .82f);
            }
            oval(hat + f.front * .361f + Up * .12f, { .097f, .118f, .052f }, 0xff2649, 8, .71f);
        } else if ((host && id == 1) || role == 1) {
            oval(hat, { .68f, .06f, .57f }, 0xfed365, 16);
            oval(hat + Up * .064f, { .367f, .232f, .357f }, 0xd18b33, 14);
            column(hat + Up * .039f, .094f, .357f * size, paint.banner);
            for (int k = 0; k < 5; ++k) {
                auto flower = hat + f.front * .334f + side * (.132f + .079f * std::sin(k * 1.257f))
                    + Up * (.109f + .079f * std::cos(k * 1.257f));
                oval(flower, { .065f, .065f, .06f }, 0xff829d, 7, .52f);
            }
        } else {
            oval(hat, { .429f, .247f, .374f }, paint.banner, 14);
            oval(hat - Up * .031f, { .491f, .12f, .426f }, Ivory, 14);
            oval(hat + Up * (.271f * size), { .123f, .123f, .123f }, Ivory, 10);
        }
    }

    void market() const
    {
        Vec3 p = lot(9);
        if (!r.visible(p + Up, 2.6f) || obstructs(p, 1.07f, 2.82f)) return;
        Frame f { p, { .6f, 0, .8f } };
        r.disc(p, 1.52f, 1.24f, Ink, 93);
        box({ f.at(0, -.18f, .68f), f.front }, 2.28f, .908f, .56f, paint.timber);
        box({ f.at(0, .72f, .68f), f.front }, 2.41f, .105f, .69f, paint.trim, .32f);
        for (int k = -4; k <= 4; ++k) {
            panel({ f.at(.251f * k, -.24f, .974f), f.front }, .239f, .94f,
                mix(paint.timber, paint.wall, k % 2 ? .11f : .22f));
        }
        // Brass studs, woven apron and local produce.
        for (float s : { -1.f, 1.f }) {
            panel({ f.at(.94f * s, -.21f, .984f), f.front }, .09f, .94f, paint.timber);
            r.orb(f.at(.94f * s, .58f, 1), { .042f, .042f, .042f }, paint.trim, 6, 4, .72f);
            column(f.at(s * 1.07f, -.38f), 3.42f, .086f, paint.timber);
            lantern(f.at(s * 1.09f, 2.09f, .65f), .79f);
            column(f.at(s * 1.09f, 2.27f, .65f), .54f, .019f, paint.timber);
            for (int j = 0; j < 4; ++j) {
                Vec3 q = f.at(s * (.63f + (j % 2) * .206f), .924f, .61f + (j / 2) * .195f);
                if (s < 0 && id == 2) {
                    auto tip = q + Up * (.25f + .15f * std::sin(float(j)));
                    r.pole(q - Up * .109f, tip, .11f, .081f, 0x397ec8, 5, .46f);
                    r.pole(tip, tip + Up * .16f, .081f, 0, 0x5dffff, 5, .75f);
                    r.sparkle(tip, Aqua, .22f, 160, true);
                } else if (s < 0 && id == 0) {
                    for (int k = 0; k <= j; ++k)
                        column(q + Up * (k * .047f - .1f), .043f, .103f, Gold, .59f, 10);
                } else {
                    r.orb(q, { .116f, .12f, .12f }, s > 0 ? 0xe7323a : 0x7aca3c, 8, 5, .54f);
                    r.pole(q + Up * .095f, q + Up * .163f, .018f, .012f, 0x453021);
                    r.face(q + Up * .13f, q + Up * .185f + f.front * .07f,
                        q + Up * .163f + Vec3 { .109f, 0, 0 }, 0x6dd148, .54f);
                }
            }
        }
        for (int i = 0; i < 9; ++i) {
            float a = (i - 4.5f) * .309f, b = a + .31f;
            auto tint = i % 2 == 0 ? paint.banner : Ivory;
            for (float s : { -1.f, 1.f })
                quad(f.at(a, 3.16f), f.at(b, 3.16f), f.at(b, 2.72f, 1.02f * s), f.at(a, 2.72f, 1.02f * s),
                    tint, .39f);
            panel({ f.at((a + b) * .5f, 2.53f, 1.02f), f.front }, .31f, .194f, tint, .45f);
            r.face(
                f.at(a, 2.53f, 1.02f), f.at(b, 2.53f, 1.02f), f.at((a + b) * .5f, 2.43f, 1.02f), tint, .45f);
        }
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
