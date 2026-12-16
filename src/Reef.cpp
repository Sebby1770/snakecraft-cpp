#include "Reef.hpp"

#include <algorithm>
#include <cmath>

namespace snakecraft::wild {
namespace {

constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };

// The ripples, coral beds and starfish stay put as the camera pans or dives.
float sand(float x, float z)
{
    return -.09f + .18f * std::sin(x * .38f + z * .16f) + .12f * std::sin(.48f * z - .19f * x)
        + .054f * std::cos(.72f * x + 1.04f * z);
}

struct Dunes {
    static constexpr int Count = 43;
    struct Vertex {
        Vec3 p;
        float sun;
    };
    Vertex grid[Count][Count];
    Dunes()
    {
        for (int i = 0; i < Count; ++i)
            for (int j = 0; j < Count; ++j) {
                float x = (j - Count / 2) * 2.2f + .42f * std::sin(37 * i + j * 15.f);
                float z = (i - Count / 2) * 2.2f + .42f * std::cos(71 * j + i * 2.f);
                float y = sand(x, z);
                grid[i][j] = { { x, y, z }, clamp01(.58f + y - .25f * std::cos(.38f * x + .17f * z)) };
            }
    }
};

// The coral beds fringe the open sand. Repeated shapes share a palette within
// each bed, with progressively more luminous varieties in the darker water.
struct Reef {
    Raster& r;
    int zone;
    float time;
    Vec3 player;

    // Camera and player can swim through scenery. Pull only the obstructing
    // silhouettes away from the sightline, easing them back as we pass by.
    float clearance(Vec3 p, float radius) const
    {
        Vec3 ray = player - r.eye;
        float t = clamp01(dot(p - r.eye, ray) / std::max(dot(ray, ray), .001f));
        float f = clamp01((distance(r.eye + ray * t, p) - radius - .4f) / 1.55f);
        return f * f * (3 - 2 * f);
    }

    void floor() const
    {
        static const Dunes dunes;
        Color low = zone == 0 ? 0x319ea4 : zone == 1 ? 0x28517b : 0x26355f;
        Color high = zone == 0 ? 0xffdf98 : zone == 1 ? 0xb6c6a7 : 0x659fc6;
        for (int i = 1; i < Dunes::Count; ++i)
            for (int j = 1; j < Dunes::Count; ++j) {
                const auto& a = dunes.grid[i][j];
                const auto& d = dunes.grid[i - 1][j - 1];
                if (!r.visible((a.p + d.p) * .5f, 2.5f)) continue;
                Vec3 b = dunes.grid[i - 1][j].p, c = dunes.grid[i][j - 1].p;
                r.face(a.p, b, c, mix(low, high, a.sun));
                r.face(b, c, d.p, mix(low, high, d.sun));
            }
        for (int i = 0; i < 195; ++i) {
            Vec3 p = forward(i * 2.4f) * std::sqrt(5.8f * i);
            if (!r.visible(p, .6f) || distance(p, r.eye) > 17) continue;
            p.y = sand(p.x, p.z) + .073f;
            if (i % 4) {
                r.orb(p - Up * .08f, { .16f, .12f, .29f }, i % 3 ? 0x8dc7b2 : 0xffcd99, 5, 3, .05f, i);
            } else {
                for (int j = 0; j < 5; ++j) {
                    float a = i + j * (2 * Pi / 5);
                    Vec3 v = p + forward(a) * .4f;
                    Vec3 w = p + Up * .1f;
                    r.face(w, v, p + forward(a - Pi / 5) * .145f, 0xff642e, .46f);
                    r.face(w, v, p + forward(a + Pi / 5) * .145f, 0xffbd57, .53f);
                }
            }
        }
    }

    // Sway each blade from a fixed root. The ribs curve towards the current
    // with a delay that increases towards the tips.
    void kelp(Vec3 p, float height, float angle, int blades) const
    {
        Vec3 flow = forward(.8f);
        for (int i = 0; i < blades; ++i) {
            float a = angle + 2.4f * i;
            float h = height * (1.f - .16f * (i % 4));
            Vec3 u = forward(a), w = right(a) * (.087f * h);
            Vec3 prev = p + u * (.05f * h), width = w * .22f;
            for (int k = 1; k <= 4; ++k) {
                float t = k * .25f;
                float wave = .18f * std::sin(time * 1.34f + angle - t * 4 + .24f * i);
                Vec3 tip = prev + (Up * (.25f - t * .089f) + u * (.025f + .11f * t) + flow * (wave * t)) * h;
                Vec3 span = w * std::sin(Pi * t);
                Color leaf = mix(
                    zone == 2 ? 0x432190 : 0x007272, zone ? 0x18fad0 : 0xbcea36, t * (.8f + .2f * (i % 2)));
                r.face(prev - width, prev + width, tip - span, leaf, t * .33f);
                if (k < 4) r.face(tip - span, prev + width, tip + span, leaf, t * .39f);
                prev = tip;
                width = span;
            }
        }
    }

    void fan(Vec3 p, float h, float angle, Color base) const
    {
        Color tip = mix(base, zone == 2 ? 0x97faff : 0xffeb8c, .66f);
        Vec3 d = right(angle);
        Vec3 sway = forward(angle) * (.06f * std::sin(time * 1.6f + p.x));
        Vec3 root = p + Up * (.26f * h);
        r.pole(p, root, .11f * h, .071f * h, base, 5, .28f);
        for (int i = -2; i <= 2; ++i) {
            Vec3 elbow = root + (d * (i * .2f) + Up * (.37f - .052f * i * i) + sway) * h;
            r.pole(root, elbow, .066f * h, .046f * h, base, 4, .48f);
            for (int sign : { -1, 1 }) {
                Vec3 fork = elbow
                    + (Up * (.24f + .052f * sign + .08f * std::sin(3.5f * angle + i * 1.6f))
                          + d * (.093f * sign + .039f * i) + sway)
                        * h;
                r.pole(elbow, fork, .05f * h, .033f * h, mix(base, tip, .24f), 4, .62f);
                r.pole(fork, fork + Up * ((.12f + .053f * std::cos(i * 12.8f + p.z)) * h), .034f * h,
                    .019f * h, tip, 4, .92f);
            }
        }
    }

    void sponge(Vec3 p, float h, Color base) const
    {
        for (int i = 0; i < 5; ++i) {
            Vec3 u = forward(i * 2.4f);
            Vec3 foot = p + u * (.12f * h);
            Vec3 mouth = foot + (Up * (1.f - .14f * i) + u * .21f) * h;
            float width = h * (.145f - .009f * i);
            r.pole(foot, mouth, width * .62f, width, base, 6, .32f);
            r.pole(
                mouth, mouth + Up * (.21f * width), width * 1.07f, width, mix(base, 0xffddad, .55f), 6, .63f);
            r.pole(mouth, mouth + Up * (.24f * width), width * .7f, width * .72f, 0x3d1354, 6);
        }
    }

    void shelves(Vec3 p, float h, Color base) const
    {
        for (int i = 0; i < 4; ++i) {
            Vec3 a = p + (forward(i * 2.4f) * .21f + Up * (.06f + .155f * i)) * h;
            float size = h * (.56f - .073f * i);
            r.pole(a - Up * (.27f * h), a, size * .22f, size, base, 8, .32f);
            r.pole(a, a + Up * (.046f * h), size, size * .93f, mix(base, Ivory, .48f), 8, .52f);
        }
    }

    void garden(Vec3 p, float scale, int id) const
    {
        if (!r.visible(p + Up * scale, 2.9f * scale)) return;
        p.y = sand(p.x, p.z);
        float depth = distance(r.eye, p);
        if (depth > 44) return;
        float s = scale * (.13f + .87f * clearance(p + Up * scale, 1.42f * scale));
        Vec3 top = p + Up * (.56f * s);
        Color rock = id % 3 ? 0x327b80 : 0x514884;
        r.orb(p, { 1.58f * s, .86f * s, 1.4f * s }, rock, 7, 4);
        constexpr Color hues[] { 0xff235c, 0xff7217, 0xff386b, 0xb040e5, 0xf39e14, 0xff467b };
        Color hue = zone == 2 ? (id % 3 == 1 ? 0xf645c1 : 0x1ecaff) : hues[id % 6];
        float a = id * 2.4f;
        if (depth > 32) {
            kelp(p, 2.2f * s, a, 4);
            return;
        }
        if (id % 3 == 0)
            sponge(top, 1.37f * s, zone ? 0x2e9fbe : 0xc22ec9);
        else if (id % 4 == 1)
            kelp(top, 2.32f * s, a, 8);
        else
            fan(top, 1.68f * s, .85f * std::sin(a), hue);
        kelp(p - East * s, (2.75f + std::sin(a)) * s, a, 5);
        if (depth < 24)
            shelves(p + East * (.94f * s) + Up * (.24f * s), 1.09f * s, id % 2 ? 0xff6647 : 0xe79523);
        if (depth > 20) return;
        for (int j = 0; j < 4; ++j) {
            Vec3 v = p + forward(a + j * 1.61f) * (1.56f * s);
            v.y = sand(v.x, v.z) - .08f;
            r.orb(v, { .59f * s, .37f * s, .67f * s }, rock, 6, 3);
            if (j == 0)
                sponge(v + Up * (.28f * s), s, id % 2 ? 0xff8c0d : 0xca54e3);
            else
                kelp(v, s * (j == 2 ? 1.84f : 1.13f), a + j, 6);
        }
    }

    // Long kelp stalks in the wreck's colder water carry paired fronds.
    void fronds(Vec3 foot, float h, float angle) const
    {
        h *= clearance(foot + Up * (h * .5f), .38f * h);
        if (h < .12f || !r.visible(foot, 1.18f * h) || distance(r.eye, foot) > 35) return;
        Vec3 prev = foot;
        for (int i = 1; i <= 9; ++i) {
            float t = i / 9.f;
            float wave = std::sin(time * 1.42f + angle + t * 3);
            Vec3 p = foot + (Up + East * (.13f * wave)) * (h * t);
            r.pole(prev, p, .04f, .04f, 0x106450, 4);
            Vec3 u = right(angle + i * .22f);
            for (int s : { -1, 1 }) {
                Vec3 tip = p + (u * (.14f * s) + Up * (.11f + s * wave * .047f)) * h;
                Vec3 side = (p + tip) * .5f + Up * (.052f * h);
                r.face(p, side, tip, mix(0x006964, 0x2ff5b9, t), .31f);
                r.face(p, side - Up * (.083f * h), tip, mix(0x04414f, 0x61fea1, t), .26f);
            }
            prev = p;
        }
    }

    void beds() const
    {
        for (int i = 0; i < 51; ++i) {
            float a = i * (2 * Pi / 51);
            float h = 6.f + 3.7f * std::sin(a * 7) + 2.2f * std::sin(a * 18);
            Vec3 b = forward(a) * (39.f + 2 * std::cos(a * 19));
            if (zone == 2) h *= .54f;
            if (!r.visible(b, h + 5)) continue;
            float clear = clearance(b + Up * (.5f * h), .5f * h + 2);
            r.orb(b, { 4.7f, h * clear + .35f, 5.4f }, 0x265573, 7, 5, 0, a);
            if (distance(b, r.eye) < 32 && clear > .5f) kelp(b - forward(a) * 4.7f, 5.6f, a, 6);
        }
        for (int i = 0; i < 70; ++i) {
            Vec3 v = forward(i * 2.4f + zone) * std::sqrt(16.f * (i + 1));
            if (std::abs(v.x) < 10 && v.z > -10) continue;
            if (distance(v, { -12, 0, 10 }) < 3 || distance(v, { 1, 0, -13 }) < 3) continue;
            if (zone == 1 && v.x < -8 && v.x > -21 && v.z > -14 && v.z < 5) continue;
            garden(v, .62f + .39f * (i % 4), i);
        }
        if (zone == 1) {
            for (int i = 0; i < 17; ++i) {
                float a = i * .71f;
                fronds({ 11 + 3 * std::sin(a), -.3f, 18.f - i * 2.5f }, 6.5f + 2.2f * std::cos(i * 3.6f), a);
            }
        }
        for (int sign : { -1, 1 }) {
            for (int i = 0; i < 6; ++i) {
                float z = 23.f - i * 4.45f + sign;
                int id = 17 + i * 7 + sign * 5 + 11 * zone;
                float x = 7.2f + 1.65f * std::cos(id);
                if (zone == 2) x += 2.9f;
                if (sign < 0 && (i == 2 || i == 5)) x = i == 2 ? 9.3f : 5.4f;
                if (sign > 0 && i == 4) x = 9;
                garden({ sign * x, 0, z }, 1.17f + .36f * (id % 3), id);
            }
        }
        // Small tufts of seagrass soften transitions between the outcrops.
        for (int i = 0; i < 380; ++i) {
            Vec3 p = forward(i * 2.4f + zone) * std::sqrt(3.f * i);
            if (std::abs(p.x) < 3 || !r.visible(p, 1.8f) || distance(p, r.eye) > 20) continue;
            p.y = sand(p.x, p.z) - .15f;
            kelp(p, .72f + (i % 5) * .25f, i, 5);
        }
    }

    void foreground() const
    {
        // In the cover portrait, frame the swimming pair with a close-up of
        // the same branching corals found beneath the limestone bridge.
        const Vec3 base { 4.28f, 1.82f, 11.14f };
        r.orb(base, { 1.84f, .94f, 1.56f }, 0x20717a, 9, 5);
        fan(base + Up * .41f, 2.67f, .29f, 0xff5715);
        fan(base - East * 1.18f + South * .56f, 2.08f, .63f, 0xff334f);
        kelp(base + East * .66f + South * .82f, 2.44f, .64f, 6);
        sponge(base + South * .92f, 1.53f, 0xef4ac5);
        shelves(base - East * 1.52f, 1.43f, 0xff9d18);
        kelp(base - East * 2.1f, 1.54f, 2.8f, 5);
    }

    void arch() const
    {
        // Limestone arch with a fringe of hanging luminous pearl vines.
        for (int i = 0; i <= 14; ++i) {
            float a = Pi * i / 14;
            Vec3 p { 8.3f * std::cos(a), 1.42f + 7.3f * std::sin(a), -6 + .59f * std::sin(5 * a) };
            if (!r.visible(p, 5.3f)) continue;
            float s = clearance(p, 2.66f);
            if (s < .01f) continue;
            float size = s * (2.4f - 1.1f * std::sin(a) + .32f * std::sin(9 * a));
            r.orb(p, { 2.34f * s, 1.34f * size, 1.68f * size }, i % 3 ? 0x267782 : 0x386082, 8, 5, 0, a);
            Vec3 lip = p + Up * size;
            r.orb(lip, { 2.2f * s, .59f * s, 1.43f * size }, 0x27b896, 7, 4);
            if (i % 2)
                fan(lip, s * (1.72f + .58f * std::cos(a * 4)), .37f, 0xff3662);
            else
                kelp(lip, 2.2f * s, a, 7);
            if (i < 5 || i > 9) {
                shelves(p + South * (1.35f * size), 1.89f * s, i % 2 ? 0xe8489d : 0xfc7924);
                continue;
            }
            for (int j = 0; j < 3; ++j) {
                Vec3 v = p + (East * (.45f * j) + South * 1.98f) * s;
                for (int k = 0; k < 3 + (i + j) % 4; ++k) {
                    Vec3 tip = v + (East * (.09f * std::cos(time * 1.5f + k)) - Up * .42f) * s;
                    r.pole(v, tip, .041f * s, .032f * s, 0x4de7c3, 4, .5f);
                    r.orb(tip, Vec3 { .095f, .14f, .085f } * s, 0xffe991, 5, 3, .92f);
                    v = tip;
                }
                r.sparkle(v, 0xffd44c, .67f * s, 116);
            }
        }
    }

    void wreck() const
    {
        // The hull lists to port. Local axes keep the carved gunwales, rigging
        // and ragged sails attached to the same tilted deck.
        Vec3 origin { -14.8f, 0, -5 };
        if (!r.visible(origin + Up * 5, 14)) return;
        Vec3 bow = normalized({ .4f, 0, -.92f });
        Vec3 mast = normalized(Up + cross(bow, Up) * .14f);
        Vec3 beam = cross(bow, mast);
        float gap = 1;
        for (int i = -2; i <= 2; ++i)
            gap = std::min(gap, clearance(origin + bow * (3.2f * i) + Up * 1.86f, 3.05f));
        // Above the gunwales, only the narrow mast and sail need to give way.
        for (int i = -1; i <= 1; ++i)
            gap = std::min(gap, clearance(origin + bow * (3.f * i) + mast * 8.4f + beam, 2.03f));
        origin.y -= 13.f * (1 - gap);
        if (gap == 0) return;
        auto at = [&](float x, float y, float z) { return origin + beam * x + mast * y + bow * z; };
        auto hull = [&](int side, int j, int row) {
            float z = j * 1.6f, t = z / 8;
            float y = -.85f + .73f * row + 1.27f * t * t;
            float w = (1.41f + .21f * row) * (1 - (j < 0 ? .29f : .97f) * t * t);
            return at(side * w, y, z);
        };
        constexpr Color brass = 0xf59829, dark = 0x411e33, wood = 0x994928;
        for (int side : { -1, 1 }) {
            for (int j = -5; j < 5; ++j) {
                for (int row = 0; row < 6; ++row) {
                    if (std::abs(j - 2) <= 1 && row < 3) continue;
                    Vec3 a = hull(side, j, row), b = hull(side, j + 1, row);
                    Vec3 c = hull(side, j, row + 1), d = hull(side, j + 1, row + 1);
                    Color paint = row == 5 ? 0x9b2532 : row % 2 ? 0x703234 : wood;
                    r.face(a, b, c, paint, .14f);
                    r.face(b, d, c, paint, .14f);
                    if (row > 3) r.pole(c, d, .073f, .073f, brass, 5, .47f);
                    if (row == 3) {
                        Vec3 window = (a + b + c + d) * .25f;
                        r.pole(window, window + beam * (.16f * side), .31f, .3f, brass, 8, .48f);
                        r.pole(window, window + beam * (.18f * side), .235f, .23f, 0xffc260, 8, .96f);
                        r.sparkle(window + beam * (.2f * side), 0xff8536, 1.06f, 136);
                    }
                }
                r.pole(hull(side, j, 0), hull(side, j, 6), .112f, .091f, dark, 5);
                r.face(hull(side, j, 5), hull(side, j + 1, 5), at(0, 2.64f, 0), 0x753630, .16f);
            }
            r.pole(at(0, 10.6f, 0), at(0, 4.78f, 8.f * side), .066f, .044f, 0xbb8638, 4, .52f);
            for (int j = 0; j < 4; ++j)
                r.pole(at(0, 10.61f, 0), hull(side, j - 2, 6), .034f, .039f, 0xa67545, 4);
        }
        for (int j : { -5, 5 }) {
            Vec3 a = hull(-1, j, 0), b = hull(1, j, 0), c = hull(-1, j, 6), d = hull(1, j, 6);
            r.face(a, b, c, dark);
            r.face(c, b, d, dark);
            r.pole(c, d, .11f, .11f, brass, 5, .42f);
        }
        r.pole(at(0, 2.3f, 5), at(0, 5.81f, 11.7f), .24f, .09f, wood);
        r.pole(at(0, 2.4f, -5), at(-.83f, 7.54f, -7.5f), .22f, .16f, wood);
        // Splintered mizzen, with one last scrap of cloth on the yard.
        r.pole(at(-.83f, 7.54f, -7.5f), at(-.42f, 7.45f, -4.74f), .14f, .08f, wood);
        r.face(at(-.83f, 7.54f, -7.5f), at(-.42f, 7.45f, -4.74f), at(-.35f, 5.17f, -6.3f), 0xcb1b42, .67f);
        r.pole(at(0, 2.4f, 0), at(0, 12.5f, 0), .26f, .12f, wood);
        r.pole(at(0, 12.26f, 0), at(0, 12.73f, 0), .21f, .12f, brass, 7, .63f);
        r.pole(at(0, 10.61f, -4.92f), at(0, 10.61f, 4.92f), .122f, .122f, wood);
        for (int i = 0; i < 19; ++i) {
            auto cloth = [&](int j, int k) {
                float v = k / 4.f;
                float h = 5.37f - .37f * (j % 5) - .46f * std::sin(j * 1.8f);
                float billow = (1.17f + .22f * std::sin(j + time)) * std::sin(v * 2.73f);
                return at(.14f + billow, 10.58f - v * h, (j - 9.5f) * (.45f - .045f * v));
            };
            for (int k = 0; k < 4; ++k) {
                if ((i == 4 || i == 13 || i == 16) && k >= 2) continue;
                Color fabric = (i == 1 || i == 17) ? brass : i < 5 || i > 13 ? 0xb91748 : 0xffd9a2;
                r.face(cloth(i, k), cloth(i + 1, k), cloth(i, k + 1), fabric, .34f);
                r.face(cloth(i + 1, k), cloth(i + 1, k + 1), cloth(i, k + 1), fabric, .34f);
            }
        }
        for (int i = 0; i < 9; ++i) {
            auto flag = [&](int j) {
                return at(.35f * std::sin(time * 1.8f + .74f * j), 12.44f - .058f * j, -.43f * j);
            };
            auto tail = [&](int j) { return flag(j) - mast * (.14f * (9 - j)); };
            r.face(flag(i), tail(i), flag(i + 1), 0xff1744, .69f);
            r.face(tail(i), tail(i + 1), flag(i + 1), 0xff3b62, .62f);
        }
        moon(at(1.56f, 8.38f, -.18f), bow, mast, 1.35f, 0x8a1947);
        fan(at(1.9f, 3.38f, -4.9f), 1.8f, .72f, 0xf24771);
        kelp(at(1.73f, 3.22f, 3.6f), 1.95f, 2.f, 6);
    }

    // A shared maker's mark links the Wren's sail to the Bellhaven gate.
    void moon(Vec3 center, Vec3 x, Vec3 y, float size, Color tint) const
    {
        auto edge = [&](int i, bool inner) {
            float a = (i - 10) * .221f;
            float bulge = inner ? .48f * (std::cos(a) - std::cos(2.21f)) : 0;
            return center + (x * (bulge - std::cos(a)) + y * std::sin(a)) * size;
        };
        for (int i = 0; i < 20; ++i) {
            Vec3 a = edge(i, false), b = edge(i + 1, false), c = edge(i, true), d = edge(i + 1, true);
            r.face(a, b, c, tint, 1);
            r.face(b, c, d, tint, 1);
        }
    }

    void pillar(Vec3 p, float height, float size) const
    {
        if (!r.visible(p + Up * (.5f * height), .64f * height)) return;
        float gap = 1;
        for (int i = 1; i <= 4; ++i)
            gap = std::min(gap, clearance(p + Up * (.25f * height * i), 1.7f * size));
        if (gap < .001f) return;
        Vec3 top = p + Up * (height * gap);
        r.pole(p - Up * .3f, top, 1.13f * size, .81f * size, 0x36517f, 8);
        for (int i = 0; i < 8; ++i) {
            Vec3 offset = forward((i + .5f) * Pi / 4) * size;
            r.pole(p + offset, top + offset * .74f, .132f * size, .092f * size, 0x4be6e7, 4, .71f);
        }
        for (int s : { -1, 1 }) {
            Vec3 rim = s < 0 ? p : top;
            r.pole(rim - Up * (s * .97f * size), rim, size * 1.13f, size * 1.59f, 0x6c6aad, 8);
            r.pole(rim - Up * (s * .31f * size), rim, size * 1.57f, size * 1.57f, 0xffb738, 8, .67f);
            r.pole(rim - Up * (s * 1.12f * size), rim - Up * (s * .95f * size), size * 1.24f, size * 1.24f,
                0xff9b45, 8, .58f);
            r.pole(rim, rim + Up * (s * .36f * size), size * 1.72f, size * 1.72f, 0x463b81, 4);
        }
        r.pole(top, top + Up * (1.45f * size), size * 1.11f, size * .44f, 0x3fd5f3, 8, .64f);
        r.pole(top + Up * (1.44f * size), top + Up * (2.06f * size), size * .51f, 0, 0xffdf76, 8, .92f);
        r.sparkle(top + Up * (1.94f * size), 0x76eaff, size * 2.7f, 161);
    }

    void tower(Vec3 p, float angle, float h) const
    {
        // Warm windows in the facet centers distinguish the occupied homes
        // from the cool ceremonial lights of the avenue.
        Vec3 top = p + Up * h;
        r.pole(p - Up * .4f, top, 2.48f, 2.48f, 0x29406a, 12);
        r.pole(top - Up * .38f, top, 2.78f, 2.78f, 0xfc9135, 12, .67f);
        r.orb(top, { 2.54f, 2.73f, 2.54f }, 0x5b3cd4, 9, 6, .37f, angle);
        r.pole(top + Up * 2.4f, top + Up * 3.75f, .55f, 0, 0xffc15a, 7, .78f);
        for (int i = 0; i < 12; ++i) {
            float a = (i + .5f) * (Pi / 6);
            Vec3 n = forward(a);
            if (dot(n, r.eye - p) < 2.4f) continue;
            Vec3 w = right(a) * .32f;
            for (float y = 1.f; y < h - 2; y += 2.46f) {
                Vec3 q = p + n * 2.46f + Up * y;
                Color light = std::sin(a * 8 + y + angle) > -.63f ? 0xffb459 : 0x162849;
                r.face(q - w, q + w, q - w + Up, light, .99f);
                r.face(q + w, q + w + Up, q - w + Up, light, .99f);
                r.face(q + w + Up, q - w + Up, q + Up * 1.43f, light, .99f);
            }
        }
    }

    void avenue() const
    {
        // A sand-buried processional road leads underneath the moon seal.
        for (int sign : { -1, 1 }) {
            for (int i = 0; i < 18; ++i) {
                float z = -16.f + 2.32f * i;
                float y = .11f + .044f * std::cos(i * 1.3f);
                Vec3 p { 5.7f * sign, y, z };
                if (!r.visible(p, 4.3f)) continue;
                Vec3 out = East * sign;
                Vec3 a = p - out * 1.48f, b = p + out * 1.9f, step = South * 2.28f;
                Color stone = i % 2 ? 0x49568f : 0x383e7f;
                r.face(a, b, a + step, stone, .19f);
                r.face(a + step, b, b + step, stone, .19f);
                r.pole(a, a + step, .045f, .045f, 0xffac48, 4, .7f);
                r.pole(a + out * .24f, a + step + out * .24f, .02f, .02f, 0x67eaf8, 4, .84f);
                Vec3 v = p + step * .5f + Up * .014f;
                Vec3 u = South * .7f, w = out * .51f;
                r.face(v - u, v - w, v + w, 0x38cec7, .67f);
                r.face(v + u, v - w, v + w, 0x1e859f, .78f);
            }
        }
    }

    void city() const
    {
        avenue();
        // Beyond the gate, a crescent of domed towers repeats the silhouettes
        // and glowing bands of the ceremonial avenue.
        for (int i = -13; i <= 13; ++i) {
            float a = i * .161f;
            Vec3 p = forward(a) * (35.4f + std::cos(9 * a));
            if (!r.visible(p, 13) || distance(r.eye, p) > 54) continue;
            float h = 7.25f + std::cos(a * 5) * 2.45f;
            Vec3 closest = p;
            closest.y = std::min(r.eye.y, h + 2);
            if (clearance(closest, 3.2f) < .1f) continue;
            if (std::abs(i) % 3 == 1)
                pillar(p, h, 1.44f);
            else
                tower(p, a, h);
        }
        for (int s : { -1, 1 }) {
            for (int i = 1; i <= 5; ++i)
                pillar({ 7.f * s, 0, -12.f + i * 7 }, i % 2 ? 5.9f : 3.5f, .68f);
            pillar({ 6.5f * s, 0, -12 }, 9.35f, 1.21f);
        }
        Vec3 seal { 0, 10.6f, -12 };
        float f = std::min(
            { clearance(seal, 2.46f), clearance(seal - East * 4, 2.58f), clearance(seal + East * 4, 2.58f) });
        if (f < .01f) return;
        seal += Up * (4.1f * (1 - f));
        for (int i = -6; i < 6; ++i) {
            auto curve = [&](int k) { return seal + East * (k * 1.09f) - Up * (1.f + .043f * k * k); };
            Vec3 a = curve(i), b = curve(i + 1);
            r.pole(a, b, 1.14f * f, 1.14f * f, 0x374887, 8, .21f);
            for (int s : { -1, 1 }) {
                Vec3 trim = South * (.82f * f) + Up * (.66f * s * f);
                r.pole(a + trim, b + trim, .104f * f, .104f * f, 0xffc449, 6, .8f);
            }
            Vec3 jewel = a + South * (1.17f * f);
            r.pole(jewel - Up * (.41f * f), jewel, 0, .26f * f, 0x58fdff, 4, .98f);
            r.pole(jewel + Up * (.41f * f), jewel, 0, .26f * f, 0x99fff5, 4, .97f);
        }
        r.pole(seal - South, seal + South * 1.36f, 2.38f * f, 2.38f * f, 0xffbd47, 20, .84f);
        r.pole(seal + South * 1.27f, seal + South * 1.43f, 2.09f * f, 2.09f * f, 0x301975, 20, .79f);
        moon(seal + South * 1.45f, East, Up, 1.66f * f, 0xfff7a4);
        r.sparkle(seal + South * 1.49f + East * (.91f * f), 0x68ffff, f * 1.5f, 214, true);
    }
};
}

void drawReef(Raster& r, int zone, float time, Vec3 player, bool portrait)
{
    Reef reef { r, zone, time, player };
    reef.floor();
    reef.beds();
    if (zone == 0) {
        reef.arch();
        if (portrait) reef.foreground();
    } else if (zone == 1)
        reef.wreck();
    else
        reef.city();
}

} // namespace snakecraft::wild
