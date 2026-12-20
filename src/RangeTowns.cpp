#include "RangeTowns.hpp"

#include "Evercoil.hpp"
#include "RangeLand.hpp"
#include "StarBeasts.hpp"
#include "Starfall.hpp"

#include <array>
#include <cmath>

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };
constexpr Color Timber = 0x612c42, Stone = 0x35305e, Cream = 0xfff5ca;

struct Paint {
    Color wall, roof, ridge, base, lantern;
};
constexpr Paint paints[] {
    { 0xffecd2, 0xe53967, 0x20cdc3, 0x633452, 0xffda5c }, // Bloomhaven
    { 0xffc633, 0xe36c10, 0x512055, 0x50294b, 0xfff69b }, // Amberkeep
    { 0xc6efff, 0x3769cd, 0x74e8eb, 0x282f74, 0xff9566 }, // Frostgate
    { 0xe6dcff, 0x8b48d9, 0x15c6d2, 0x223672, 0x67ffff }, // Opal Quay
    { 0xae626b, 0x3e2b50, 0xfc5c1a, 0x221737, 0xffbc39 }, // Cinderwall
    { 0xe2b6ff, 0x621458, 0xff6dc5, 0x331b61, 0xe2eeff }, // Lunacrest
    { 0xffd291, 0x128da7, 0xe05539, 0x7e3e48, 0xffed75 }, // Sunwatch
    { 0x88ead0, 0x116773, 0xfc8779, 0x291b48, 0xffe05c }, // Wickwater
    { 0xe59a60, 0x1f6e67, 0xffb323, 0x542f49, 0x9cffee }, // Brassport
    { 0xfffef9, 0x646ae2, 0xff88a3, 0x41446f, 0xffeb74 }, // Cirrus
    { 0x534c96, 0x22154f, 0x13dbe4, 0x181439, 0x67f4ff }, // Thunderhead
    { 0xfff9c6, 0xf3304e, 0x1dab9d, 0x4e214d, 0xffd75c }  // Firstlight
};
static_assert(std::size(paints) == RegionCount);

Vec3 onLand(Vec3 point, Vec3 eye)
{
    point = nearRange(point, eye);
    point.y = landHeight(point.x, point.z);
    return point;
}

struct Scene {
    Raster& r;
    Vec3 player;
    float t;

    // A player can glide through town, even directly over rooftops. Lower
    // only the buildings intersecting this camera's line to its snake.
    float clearance(Vec3 p, float radius, float height) const
    {
        Vec3 d = player - r.eye, flat { d.x, 0, d.z };
        float s = clamp01(dot(flat, p - r.eye) / std::max(.0001f, dot(flat, flat)));
        Vec3 delta = r.eye + d * s - p;
        float gap = std::max(std::hypot(delta.x, delta.z) - radius, delta.y - height);
        float u = clamp01((gap - 1.f) / std::max(2.f, radius * .6f));
        return u * u * (3 - 2 * u);
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow = .22f) const
    {
        r.face(a, b, c, color, glow);
        r.face(c, d, a, color, glow);
    }
    void panel(Vec3 center, Vec3 x, Vec3 y, Color color, float glow = .22f) const
    {
        quad(center - x - y, center + x - y, center + x + y, center - x + y, color, glow);
    }
    void tier(Vec3 p, float y, float h, float bottom, float top, Color c, int sides = 8, float glow = .2f) const
    {
        r.pole(p + Up * y, p + Up * (y + h), bottom, top, c, sides, glow);
    }
    void ring(Vec3 center, Vec3 x, Vec3 y, float width, Color c, int n, float glow = .86f) const
    {
        auto a = center + x;
        for (int i = 1; i <= n; ++i) {
            float angle = 2 * Pi * i / n;
            auto b = center + x * std::cos(angle) + y * std::sin(angle);
            r.pole(a, b, width, width, c, 5, glow);
            a = b;
        }
    }
    void jewel(Vec3 p, float size, Color c) const
    {
        tier(p, -size, size, 0, .63f * size, c, 6, .68f);
        tier(p, 0, size, .63f * size, 0, mix(c, Ivory, .44f), 6, .79f);
        r.sparkle(p, c, size * 1.85f, 140);
    }
    void flag(Vec3 p, float h, Color cloth) const
    {
        tier(p, 0, h, .039f * h, .02f * h, Timber, 5);
        auto a = p + Up * h;
        auto b = a + (East * .57f + South * (.17f * std::sin(t * 2.7f + p.x))) * h;
        auto c = a + (East * 1.09f + South * (.24f * std::sin(t * 2.7f + p.x - 1.2f)) - Up * .26f) * h;
        quad(a, b, b - Up * (.43f * h), a - Up * (.5f * h), cloth, .51f);
        r.face(b, c, b - Up * (.43f * h), cloth, .41f);
        tier(p, h, h * .09f, h * .055f, 0, Gold, 5, .8f);
    }
    void balloon(Vec3 p, float k, Color color) const
    {
        tier(p, 0, k * .45f, .32f * k, .46f * k, Timber, 6);
        tier(p, k * .4f, k * .12f, .47f * k, .47f * k, Gold, 6, .66f);
        for (float s : { -1.f, 1.f })
            r.pole(p + (East * (.32f * s) + Up * .46f) * k, p + (East * (.64f * s) + Up * 1.72f) * k,
                k * .022f, k * .018f, Stone, 4);
        auto side = [&](int i, float y, float radius) {
            return p + (forward(Pi * i / 6) * radius + Up * y) * k;
        };
        for (int i = 0; i < 12; ++i) {
            Color fabric = i % 2 ? Cream : color;
            auto left = side(i, 2.52f, 1.35f), right = side(i + 1, 2.52f, 1.35f);
            quad(left, right, side(i + 1, 1.05f, .42f), side(i, 1.05f, .42f), fabric, .39f);
            quad(left, right, side(i + 1, 3.34f, 1), side(i, 3.34f, 1), fabric, .3f);
            r.face(side(i, 3.34f, 1), side(i + 1, 3.34f, 1), p + Up * (3.8f * k), fabric, .34f);
        }
        tier(p, k, .15f * k, .46f * k, .52f * k, Gold, 12);
        tier(p, 2.41f * k, .2f * k, 1.36f * k, 1.37f * k, Gold, 12, .47f);
        r.sparkle(p + Up * k * .77f, Gold, k, 192);
    }

    void tree(const Evercoil& game) const;
    void nest(int world, int slot, bool saved) const;
    void beacon(int world, unsigned rescued, bool lit) const;
};

struct City {
    const Scene& s;
    int world;
    Vec3 center;
    bool visited;
    Raster& r = s.r;
    float t = s.t;
    const Paint& paint = paints[world];

    void roof(Vec3 p, float w, Color c, bool detail) const
    {
        auto layer = [&](float y, float h, float bottom, float tip, Color color, int n = 8) {
            s.tier(p, w * y, w * h, bottom * w, tip * w, color, n, .28f);
        };
        layer(-.09f, .1f, .88f, 1, paint.base);
        if (detail) layer(0, .066f, 1.02f, 1.02f, Gold);
        switch (world) {
        case 1: // Six-sided apiary cells
            layer(.05f, .34f, 1, .82f, c, 6);
            layer(.39f, .18f, .84f, .77f, Gold, 6);
            layer(.57f, .26f, .78f, .4f, c, 6);
            layer(.83f, .07f, .39f, .32f, paint.base, 6);
            break;
        case 2:
        case 10: // Facets of ice or black glass
            layer(.05f, 1.6f, .94f, .03f, c, 6);
            layer(.81f, 1.f, .52f, 0, world == 2 ? Cream : Aqua, 6);
            break;
        case 3:
        case 6: // Onion domes over the reef and desert
            layer(.03f, .38f, .8f, .94f, c);
            layer(.41f, .34f, .94f, .66f, c);
            layer(.75f, .6f, .66f, 0, c);
            if (detail) s.jewel(p + Up * (1.32f * w), .19f * w, Gold);
            break;
        case 4: // Wide cooling chimneys
            layer(.03f, .41f, .94f, .55f, c);
            layer(.44f, .45f, .55f, .67f, paint.base);
            layer(.89f, .12f, .73f, .73f, paint.ridge);
            layer(1.01f, .06f, .54f, .54f, paint.lantern);
            if (detail) r.sparkle(p + Up * (1.09f * w), Coral, w, 165);
            break;
        case 5:
        case 7: // Spotted caps, with luminous rings underneath
            layer(0, .12f, 1, 1.05f, paint.lantern);
            layer(.12f, .58f, 1.06f, .66f, c);
            layer(.7f, .23f, .66f, .21f, mix(c, Ivory, .17f));
            if (detail)
                for (int j = 0; j < 5; ++j)
                    r.orb(p + (Up * .41f + forward(j * 2 * Pi / 5) * .81f) * w,
                        Vec3 { .14f, .11f, .14f } * w, Cream, 5, 3, .71f);
            break;
        default: // Tall stitched tile roofs
            layer(.03f, .51f, 1, .49f, c);
            layer(.54f, .57f, .57f, 0, c);
            layer(.5f, .05f, .59f, .61f, paint.base);
            if (detail) s.jewel(p + Up * (1.11f * w), .105f * w, Gold);
            break;
        }
    }

    // Timber-framed homes turn their front steps toward the nearest road.
    void cottage(Vec3 p, float w, float h, int style, bool close) const
    {
        Vec3 front = center - p;
        if (std::abs(front.z) < std::abs(front.x))
            front.x = 0;
        else
            front.z = 0;
        front = normalized(front);
        auto x = cross(Up, front);
        auto at = [&](float u, float y, float z) { return p + x * (u * w) + Up * y + front * (z * w); };
        auto roof = style % 3 == 1 ? paint.ridge : paint.roof;
        float pitch = w * (world == 2 ? 1.54f : .87f);
        for (float side : { -1.f, 1.f }) {
            s.quad(at(side, 0, -1), at(side, h, -1), at(side, h, 1), at(side, 0, 1), paint.wall);
            s.quad(at(-1, 0, side), at(-1, h, side), at(1, h, side), at(1, 0, side), paint.wall);
            r.face(at(-1, h, side), at(0, h + pitch, side), at(1, h, side), paint.wall, .32f);
            auto ridge = at(0, h + pitch, 0);
            auto eave = at(1.24f * side, h - .24f * pitch, 0);
            auto z = front * (1.22f * w);
            s.quad(ridge - z, ridge + z, eave + z, eave - z, roof, .31f);
            r.pole(eave + z, eave - z, .15f, .15f, paint.base, 4);
            r.pole(eave + z, ridge + z, .15f, .15f, Gold, 4, .54f);
            r.pole(eave - z, ridge - z, .15f, .15f, paint.base, 4);
            if (!close) continue;
            for (float end : { -1.f, 1.f }) {
                auto corner = at(end, 0, side);
                r.pole(corner, corner + Up * h, .15f, .15f, paint.base, 4);
                auto pane = at(side * .67f, 1.82f, end * 1.02f);
                s.panel(pane, x * .68f, Up * .79f, paint.base);
                s.panel(pane + front * (.04f * end), x * .55f, Up * .66f, paint.lantern, .89f);
                s.panel(pane + front * (.06f * end), x * .046f, Up * .73f, paint.base);
            }
            auto gable = at(0, h + pitch * .25f, side * 1.015f);
            r.pole(gable, gable + front * (side * .12f), .71f, .62f, paint.base, 8);
            r.pole(gable, gable + front * (side * .15f), .46f, .46f, paint.lantern, 8, .94f);
            r.pole(at(-1, h, side), at(1, h, side), .14f, .14f, paint.base, 4);
            auto window = at(1.02f * side, 1.89f, 0);
            s.panel(window, front * 1.06f, Up * .88f, paint.base);
            s.panel(window + x * (.04f * side), front * .88f, Up * .68f, paint.lantern, .87f);
            s.panel(window + x * (.07f * side), front * .09f, Up * .77f, paint.base);
        }
        auto chimney = at(.61f, h + pitch * .26f, -.4f);
        s.tier(chimney, 0, .85f * pitch, .53f, .5f, paint.base, 5);
        s.tier(chimney, .85f * pitch, .31f, .62f, .62f, roof, 5);
        if (!close) return;
        auto entry = at(0, 1.42f, 1.035f);
        s.panel(entry, x * 1.04f, Up * 1.45f, paint.base);
        s.panel(entry + front * .03f, x * .85f, Up * 1.32f, roof);
        r.orb(entry + x * .59f + front * .14f, { .11f, .11f, .11f }, Gold, 6, 4, .84f);
        for (int i = 0; i < 7; ++i) {
            float left = (i - 3.5f) * .29f;
            auto a = at(left, 3.3f, 1.02f), b = at(left, 2.82f, 1.33f);
            auto strip = x * (.29f * w);
            s.quad(a, b, b + strip, a + strip, i % 2 ? Cream : roof, .54f);
        }
        r.disc(p + Up * .07f, w * 1.82f, w * 1.82f, Ink, 109);
    }

    void house(Vec3 p, float w, float h, int style) const
    {
        if (!r.visible(p + Up * h * .5f, h * .62f + 2 * w)) return;
        float d = distance(r.eye, p);
        float scale = s.clearance(p, w * 1.3f, h + w * 2);
        if (scale <= .04f) return;
        bool gabled = (style % 2 || world == 0) && h < 9.5f && world != 1 && world != 6 && world != 10;
        if (gabled && d <= 258) {
            cottage(p, w * scale, std::min(h, 4.25f + .3f * (style % 5)) * scale,
                style, d < 91 && scale > .87f);
            return;
        }
        h *= scale;
        w *= scale;
        bool detail = d < 78 && scale > .87f;
        int sides = world == 1 ? 6 : 8;
        Color tiles = style % 3 ? paint.roof : paint.ridge;
        Color plaster = style % 2 ? paint.wall : mix(paint.wall, Ivory, .32f);
        if (d > 258) {
            s.tier(p, -.1f, h + .1f, w, w, plaster, 6);
            s.tier(p, h, w, w * 1.25f, .14f, tiles, 6);
            return;
        }
        s.tier(p, -.12f, h + .12f, w, w, plaster, sides);
        s.tier(p, 0, .62f, 1.09f * w, w, paint.base, sides);
        roof(p + Up * h, w * 1.27f, tiles, detail);
        if (d > 140 || scale < .6f) return;
        if (h > 6.f) s.tier(p, h * .47f, .22f, w * 1.06f, w * 1.06f, paint.base, sides);
        for (int i = 0; i < sides; ++i) {
            float a = (2 * i + 1) * Pi / sides;
            auto dir = Vec3 { std::cos(a), 0, -std::sin(a) };
            if (dot(dir, r.eye - p) < w * .8f) continue;
            auto x = cross(Up, dir);
            Vec3 q = p + dir * (w * std::cos(Pi / sides) + .025f);
            bool door = i == (style * 3) % sides;
            for (int j = h > 6 ? 1 : 0; j >= 0; --j) {
                float wy = door && !j ? 1.36f : h * (j ? .71f : .31f);
                float size = door && !j ? 1.38f : std::min(.78f, h * .153f);
                auto ledge = q + Up * wy;
                s.panel(ledge, x * (size * .78f), Up * size, paint.base);
                s.panel(ledge + dir * .025f, x * (size * .61f), Up * (size * .81f),
                    door && !j ? tiles : paint.lantern, door && !j ? .28f : .93f);
                if (detail) {
                    if (!door || j)
                        s.panel(ledge + dir * .055f, x * .052f, Up * size, paint.base);
                    else
                        r.orb(ledge + dir * .05f + x * .44f, { .13f, .13f, .13f }, Gold, 6, 3, .77f);
                    s.panel(ledge - Up * size, x * size, Up * .088f, Timber);
                }
            }
            if (detail) {
                auto corner = p + Vec3 { std::cos(a + Pi / sides), 0, -std::sin(a + Pi / sides) } * w;
                s.tier(corner, 0, h, .088f, .088f, paint.base, 4);
            }
        }
        if (detail) r.disc(p + Up * .12f, w * 1.97f, w * 1.97f, Ink, 98);
    }

    // Each skyline has its own moving landmark, tall enough to identify the
    // settlement before the roofs of the individual houses become visible.
    void landmark() const
    {
        auto p = center + Vec3 { -20, 0, -22 };
        if (!r.visible(p + Up * 29, 37)) return;
        float k = s.clearance(p, 9, 65);
        if (k < .04f) return;
        bool near = distance(r.eye, p) < 236;
        auto layer = [&](float y, float h, float bottom, float top, Color c, int n = 10, float glow = .25f) {
            s.tier(p, k * y, k * h, k * bottom, k * top, c, n, glow);
        };
        auto at = [&](float y) { return p + Up * (k * y); };
        auto disc = [&](float y, float w, Color rim) {
            auto q = at(y);
            s.ring(q, East * (w * k), Up * (w * k), .56f * k, rim, 24);
            for (int i = 0; i < 12; ++i) {
                float a = i * Pi / 6 + .15f * t;
                auto v = (East * std::sin(a) + Up * std::cos(a)) * k;
                r.pole(q + v * w, q + v * (w + 2.65f), .78f * k, .08f * k, Gold, 5, .82f);
            }
            s.jewel(q, w * .65f * k, paint.lantern);
        };
        layer(-.14f, 2.4f, 10, 9, paint.base);
        layer(2, 1, 9.5f, 8.8f, Gold);
        if (world == 6) {
            for (int i = 0; i < 7; ++i) {
                float width = 13.f - 1.45f * i;
                layer(2 + i * 3.65f, 3.75f, width, width - 1.57f, i % 2 ? paint.wall : 0xf9a153, 4);
                layer(5 + i * 3.65f, .56f, width - .92f, width - .92f, paint.roof, 4);
            }
            disc(37, 7.5f, Gold);
            return;
        }
        float h = world == 11 ? 46.f : world == 0 ? 29.f : 33.f;
        layer(2, h - 2, 7.8f, 4.9f, paint.wall);
        for (int i = 1; i < 5; ++i) {
            float w = 8.2f - .57f * i;
            layer(h * i / 5, world == 11 ? 4 : 1.6f, w, w, i % 2 || world == 11 ? paint.roof : paint.ridge);
        }
        layer(h - 1, 1.4f, 6.4f, 7.2f, paint.base);
        layer(h + .4f, .7f, 7.35f, 7.35f, Gold, 10, .56f);
        if (near) {
            for (int i = 0; i < 10; ++i) {
                Vec3 v = forward(i * Pi / 5) * k;
                auto a = at(2.9f) + v * 7.73f;
                auto b = at(h) + v * 4.9f;
                r.pole(a, b, .26f * k, .21f * k, paint.base, 6);
                for (int j = 0; j < 4; ++j) {
                    float f = .13f + j * .22f;
                    auto mid = p + Up * (f * k * h) + forward((i + .5f) * Pi / 5) * (k * (7.67f - 2.91f * f));
                    r.pole(mid, mid + Up * (2.17f * k), .62f * k, .59f * k, paint.lantern, 5, .92f);
                }
            }
        }
        auto hub = at(h + 1);
        switch (world) {
        case 0: { // Blossom mill
            roof(hub, 8.2f * k, paint.roof, near);
            auto axle = at(h - 4) + South * (8.65f * k);
            r.pole(axle - South * (5 * k), axle, k, k, Timber);
            for (int i = 0; i < 6; ++i) {
                float a = t * .51f + i * Pi / 3;
                auto v = (East * std::cos(a) + Up * std::sin(a)) * k;
                auto x = cross(South, v);
                auto reach = axle + v * 14;
                r.pole(axle, reach, .31f * k, .24f * k, Timber);
                s.quad(axle + v * 3, reach, reach - x * 3.8f, axle + v * 5 - x * 2.4f,
                    i % 2 ? Cream : 0xff9bb2, .61f);
                s.quad(reach, reach - x * 3.8f, reach - x * 3.64f - v * 1.4f, reach - v * 1.4f,
                    paint.roof, .58f);
            }
            r.orb(axle, Vec3 { 2.3f, 2.3f, 1.27f } * k, Gold, 10, 5, .79f);
            break;
        }
        case 1: // A hanging hive
            for (int i = 0; i < 6; ++i) {
                float w = 10 - .72f * (i - 2) * (i - 2);
                layer(h + i * 2.83f, 3.05f, w, w * .85f, i % 2 ? Gold : paint.roof, 6);
            }
            if (near)
                for (int i = 0; i < 7; ++i) {
                    auto q = at(39 + 3 * std::sin(3 * t + i)) + forward(t + 2.13f * i) * (k * 14);
                    r.orb(q, Vec3 { .8f, .6f, .65f } * k, Timber);
                    r.orb(q + Up * (.7f * k), Vec3 { .9f, .33f, .44f } * k, Ivory, 6, 3, .9f);
                    r.sparkle(q, Gold, 1.3f, 170);
                }
            break;
        case 2: // Suspended bronze bell
        case 11: { // Turning lantern
            for (int j = 0; j < 4; ++j) {
                auto v = forward(Pi * .5f * j + Pi * .25f) * (k * 5.7f);
                r.pole(hub + v, at(h + 10) + v, .7f * k, .64f * k, paint.base);
            }
            roof(at(h + 10), 7.61f * k, paint.roof, near);
            if (world == 2) {
                layer(36, 6.7f, 4, 1, 0xffac24);
                layer(35.5f, 1.4f, 4.62f, 4.18f, Gold);
                r.orb(at(34.7f), Vec3 { 1, 1, 1 } * k, Gold);
            } else {
                auto v = forward(.8f * t);
                s.jewel(at(51), 4 * k, Cream);
                for (float side : { -1.f, 1.f }) {
                    auto q = at(51) + v * (k * side * 26);
                    r.pole(at(51), q, .81f * k, .08f * k, Cream, 5, .96f);
                    r.sparkle(q, Gold, 5, 216, true);
                }
            }
            break;
        }
        case 3:
            for (int i = 0; i < 7; ++i) {
                float x = (i - 3.f) * 2.4f;
                auto tip = at(54 - std::abs(4 * x / 3)) + East * (x * 1.6f * k);
                r.pole(hub, tip, 2.6f * k, 1.4f * k, i % 2 ? paint.ridge : paint.roof, 6);
                s.jewel(tip, 2.3f * k, i % 2 ? Aqua : 0xff97fc);
            }
            break;
        case 4:
            for (int i = -1; i <= 1; ++i) {
                auto base = hub + East * (i * 4.4f * k);
                float rise = i ? 8 : 13;
                s.tier(base, 0, rise * k, 2.35f * k, 1.85f * k, Stone);
                s.tier(base, rise * k, k, 2.3f * k, 2.3f * k, Coral, 8, .97f);
                for (int j = 0; j < 5; ++j) {
                    float f = std::fmod(t * .46f + j * .2f, 1.f);
                    Vec3 q = base + (Up * (rise + f * 18) + East * (f * 5)) * k;
                    r.sparkle(q, 0xff5c26, 7 * k, int((1 - f) * 218), j % 3 == 0);
                }
            }
            break;
        case 5:
            roof(hub, 7.8f * k, paint.roof, near);
            for (int i = 0; i < 20; ++i) {
                auto arc = [&](int j) {
                    float a = .55f + 5.18f * j / 20;
                    return at(50) + (East * std::cos(a) + Up * std::sin(a)) * (k * 7.6f);
                };
                auto width = [&](int j) { return k * (.2f + 2.1f * std::sin(Pi * j / 20)); };
                r.pole(arc(i), arc(i + 1), width(i), width(i + 1), Cream, 6, .97f);
            }
            break;
        case 7:
            layer(34, 16, 4.35f, 4.35f, paint.lantern, 8, .95f);
            for (int i = 0; i < 8; ++i) {
                auto x = forward(i * Pi / 4) * (4.41f * k);
                r.pole(hub + x, at(50) + x, .18f * k, .18f * k, Timber);
            }
            roof(at(50), 7.35f * k, paint.roof, near);
            for (int i = 0; i < 16; ++i) {
                float rise = std::fmod(t * .078f + .371f * i, 1.f);
                auto q = at(23 + rise * 43) + forward(i * 2.47f + t * .12f) * k * (13 + i % 7);
                s.tier(q, 0, 2 * k, .83f * k, .74f * k, i % 2 ? Gold : Coral, 4, .95f);
                r.sparkle(q + Up, Gold, 4 * k, 155);
            }
            break;
        case 8:
            for (int i = 0; i < 4; ++i) {
                auto v = forward(i * Pi / 2), x = cross(Up, v);
                auto q = at(36) + v * (5 * k);
                r.pole(q - v * k, q, 6.9f * k, 7.1f * k, Gold, 16);
                r.pole(q, q + v * (.15f * k), 6.36f * k, 6.36f * k, Stone, 16);
                for (int j = 0; j < 12; ++j) {
                    float a = j * Pi / 6;
                    auto mark = q + v * (.24f * k) + (x * std::sin(a) + Up * std::cos(a)) * (5.3f * k);
                    s.panel(mark, x * (.31f * k), Up * (.35f * k), Cream, .94f);
                }
                for (int j : { 0, 1 }) {
                    float a = j ? t * .044f + 2 : t * .528f;
                    auto hand = q + v * (.48f * k);
                    r.pole(hand, hand + (x * std::sin(a) + Up * std::cos(a)) * (k * (j ? 3.5f : 5.6f)),
                        .42f * k, .16f * k, j ? Gold : Aqua, 5, .93f);
                }
            }
            roof(at(42), 7.72f * k, paint.roof, near);
            break;
        case 9:
            s.balloon(at(39 + 1.7f * std::sin(t)), 7.9f * k, paint.roof);
            for (int i = 0; i < 4; ++i) {
                auto q = hub + forward(Pi * .5f * i) * (k * 5);
                r.pole(q, q + Up * (k * 7), .17f * k, .17f * k, Timber, 4);
            }
            break;
        case 10:
            for (int i = 0; i < 3; ++i) {
                auto q = hub + forward(i * 2 * Pi / 3) * (k * 5);
                r.pole(q, q + Up * (21 * k), 2 * k, 0, paint.base, 6);
            }
            s.jewel(at(48), k * 5, Aqua);
            for (int i = 0; i < 3; ++i) {
                auto x = forward(i * Pi / 3 + t);
                s.ring(at(48), x * (k * 10), Up * (k * 9), k * .22f, Aqua, 16);
            }
            break;
        }
    }

    void citizen(Vec3 foot, Vec3 dir, int role) const
    {
        if (distance(foot, r.eye) > 72 || !r.visible(foot + Up, 1.85f)) return;
        if (s.clearance(foot, .72f, 2) < .14f) return;
        bool near = distance(foot, r.eye) < 22;
        float age = t + role * 1.828f;
        float look = clamp01(1 - distance(foot, s.player) / 10);
        auto toward = s.player - foot;
        toward.y = 0;
        dir = normalized(dir + normalized(toward) * (.87f * look));
        auto x = cross(Up, dir);
        Color scales = role % 3 == 0 ? 0x64cb5b : role % 3 == 1 ? 0xff898f : paint.ridge;
        Vec3 base = foot + Up * .23f;
        auto head = foot + Up * (1.24f + .09f * std::sin(age * 2.91f)) + dir * .16f;
        r.disc(foot + Up * .13f, .71f, .74f, Ink, 111);
        r.pole(base, head, .28f, .21f, scales, 7, .44f);
        auto prev = base;
        for (int j = 1; j <= 8; ++j) {
            float f = j / 8.f;
            auto at = base - dir * (f * 2.2f) + x * (.26f * std::sin(age * 4 - f * 6)) - Up * (.1f * f);
            r.pole(prev, at, .27f - .21f * f, .24f - .21f * f, j % 4 ? scales : Ivory, 6, .4f);
            prev = at;
        }
        auto local = [&](float w, float h, float z) { return head + x * w + Up * h + dir * z; };
        float yaw = std::atan2(dir.x, -dir.z);
        r.orb(head, { .57f, .5f, .53f }, scales, near ? 14 : 7, near ? 8 : 4, .44f, yaw);
        r.orb(local(0, -.165f, .22f), { .49f, .22f, .45f }, Cream, 9, 4, .5f, yaw);
        r.orb(local(0, -.054f, .28f), { .48f, .22f, .47f }, scales, 9, 4, .49f, yaw);
        for (float sign : { -1.f, 1.f }) {
            auto p = local(sign * .268f, .14f, .411f);
            float blink = std::abs(std::fmod(age, 3.4f) - .35f) < .051f ? .12f : 1.f;
            r.orb(p, { .183f, .203f * blink, .16f }, Ivory, 9, 5, .62f);
            r.orb(p + dir * .066f, { .158f, .186f * blink, .152f }, Ink, 8, 4, .43f);
            if (near) {
                if (blink > .5f)
                    r.orb(p + dir * .19f + Up * .077f, { .051f, .05f, .05f }, Ivory, 6, 3, 1);
                r.orb(local(.38f * sign, -.085f, .534f), { .09f, .041f, .065f }, Coral, 6, 3, .73f);
                r.orb(local(.113f * sign, -.022f, .73f), { .024f, .034f, .023f }, Timber, 6, 3, .4f);
            }
        }
        s.tier(head, -.51f, .15f, .32f, .36f, paint.roof, 8);
        if (role % 2) {
            s.tier(head, .38f, .09f, .57f, .54f, Gold);
            s.tier(head, .46f, .31f, .4f, .23f, paint.roof);
        } else {
            s.jewel(local(0, .49f, 0), .17f, Gold);
        }
    }

    void market(Vec3 p, Vec3 front, int i) const
    {
        auto side = cross(Up, front);
        if (s.clearance(p, 2.2f, 4.5f) < .22f) return;
        auto at = [&](float x, float y, float z) { return p + side * x + Up * y + front * z; };
        for (float sign : { -1.f, 1.f }) {
            r.pole(at(sign * 2, 0, 0), at(sign * 2, 4.43f, 0), .125f, .112f, Timber, 6);
            r.pole(at(sign * 2, 0, 1.08f), at(sign * 2, 3.61f, 1.08f), .125f, .112f, Timber, 6);
            s.panel(at(sign * 1.93f, .39f, .92f), front * .65f, Up * .39f, Timber);
        }
        for (int j = -3; j <= 3; ++j) {
            auto tone = j % 2 ? Cream : i % 2 ? paint.ridge : paint.roof;
            float left = (j - .5f) * .74f, right = left + .74f;
            s.quad(at(left, 3.31f, 1.64f), at(left, 4.54f, 0), at(right, 4.54f, 0), at(right, 3.31f, 1.64f), tone);
            s.quad(at(left, 3.31f, -1.64f), at(left, 4.54f, 0), at(right, 4.54f, 0), at(right, 3.31f, -1.64f), tone);
            r.face(at(left, 3.31f, 1.64f), at(right, 3.31f, 1.64f), at(j * .74f, 2.77f, 1.64f), tone, .46f);
            if (distance(r.eye, p) < 36)
                r.orb(at(j * .53f, 1.04f, .92f), { .235f, .25f, .235f }, j % 2 ? Gold : Coral, 7, 4, .62f);
        }
        s.panel(at(0, .83f, .92f), side * 2, front * .65f, Gold);
        s.panel(at(0, .41f, 1.57f), side * 2, Up * .41f, paint.base);
        citizen(p, front, i);
    }

    void draw() const
    {
        float d = distance(center, r.eye);
        if (!r.visible(center + Up * 23, 87)) return;
        landmark();
        if (d > 600) return;
        // Two districts in every quadrant flank a processional avenue. The
        // middle court and the four 10m-wide approaches are always open.
        for (int i = 0; i < 4; ++i) {
            float a = i * Pi / 2;
            Vec3 v = forward(a), x = right(a);
            auto at = [&](float along, float across) { return center + v * along + x * across; };
            for (float sign : { -1.f, 1.f }) {
                auto gate = at(49, 8.75f * sign);
                house(gate, 3.1f, 10.1f + (world % 3), i * 2 + 1);
                if (d < 230 && s.clearance(gate, 4, 19) > .96f)
                    s.flag(gate + Up * (15.4f + (world % 3)), 3.45f, paint.ridge);
                for (int j = 0; j < 3; ++j) {
                    // The landmark occupies an entire block.
                    if (!j && ((i == 3 && sign > 0) || (i == 0 && sign < 0))) continue;
                    int style = (j * 17 + i * 13 + world + (sign > 0 ? 4 : 0));
                    house(at(19 + j * 10.f, sign * (10.f + style % 2)), 3.21f + .19f * (style % 3),
                        4.25f + 1.14f * (style % 5), style);
                }
            }
            // Keep a large plot clear for the landmark in the northwest.
            if (i != 3) house(at(22, 22), 5.5f, 10.21f + 2.1f * ((i + world) % 4), i + 1);
            house(at(36, 36), 5.1f, 12.5f + 2.2f * ((i * 5 + world) % 5), i + 2);
            house(at(44, 23), 4.17f, 6.4f + 1.5f * ((i + world) % 5), i + 5);
            house(at(23, 43), 4.31f, 8.25f + 1.65f * ((i + world) % 5), i + 8);
            if (d > 245) continue;
            if (s.clearance(at(49, 0), 6, 13) > .75f) {
                r.pole(at(49, 7) + Up * 9.7f, at(49, -7) + Up * 9.7f, .68f, .68f, paint.base, 6);
                r.pole(at(49, 7) + Up * 10.45f, at(49, -7) + Up * 10.45f, .38f, .38f, Gold, 6, .59f);
                s.jewel(at(49, 0) + Up * 10.57f, 1.85f, visited ? Aqua : paint.lantern);
                for (int n = -5; n <= 5; ++n) {
                    auto q = at(49, n * 1.15f) + Up * 9.3f;
                    auto tip = q - Up * 1.51f + v * (.38f * std::sin(2.7f * t + n));
                    r.face(q - x * .59f, q + x * .59f, tip, n % 2 ? paint.roof : paint.ridge, .58f);
                }
            }
            if (d < 148) {
                // Lantern garlands strung across the streets.
                auto wire = [&](int j) {
                    float u = (j - 5) * .2f;
                    return at(29, 7.8f * u) + Up * (6.2f + u * u * 1.68f);
                };
                if (s.clearance(at(29, 0), 6, 9) > .8f && r.visible(at(29, 0) + Up * 7, 9)) {
                    for (int j = 0; j < 10; ++j) {
                        auto a = wire(j), b = wire(j + 1);
                        r.pole(a, b, .049f, .049f, Timber, 4);
                        auto lantern = (a + b) * .5f - Up * .44f + v * (.14f * std::sin(2 * t + j));
                        s.tier(lantern, -.39f, .82f, .25f, .31f, j % 2 ? paint.ridge : paint.lantern, 6, .84f);
                        r.sparkle(lantern, j % 2 ? paint.ridge : paint.lantern, 1.36f, int(77 + 104 * r.darkness));
                    }
                }
            }
            if (d <= 117) {
                for (float sign : { -1.f, 1.f })
                    for (float along : { 15.f, 32.f, 54.f }) {
                        auto foot = at(along, sign * 5.45f);
                        if (!r.visible(foot, 5.25f) || s.clearance(foot, .52f, 4.5f) < .3f) continue;
                        s.tier(foot, 0, 3.85f, .137f, .115f, Timber, 5);
                        s.tier(foot, 3.51f, .88f, .4f, .32f, paint.lantern, 6, .89f);
                        s.tier(foot, 4.39f, .4f, .53f, .038f, paint.base, 6);
                        r.sparkle(foot + Up * 4, paint.lantern, 1.64f, 141);
                    }
                market(at(9.8f, 9.8f), normalized(-v - x), i);
                float phase = (t * .144f + i * 2.84f);
                citizen(at(31 + 15 * std::sin(phase), 3 * std::cos(phase)),
                    normalized(v * std::cos(phase) - x * (.21f * std::sin(phase))), i + 4);
                auto dir = forward(t * .19f + a);
                citizen(center + dir * 7, cross(dir, Up), i + 8);
            }
        }
        if (d < 113) {
            s.tier(center, 0, .04f, 13, 13, paint.base, 24);
            s.tier(center, .04f, .03f, 12.55f, 12.55f, mix(paint.wall, Stone, .22f), 24, .35f);
            for (int i = 0; i < 16; ++i) {
                auto p = center + Up * .08f, x = forward(i * Pi / 8), z = right(i * Pi / 8);
                auto tip = p + x * (i % 2 ? 7.8f : 11.3f);
                r.face(p, tip, p + x * 3 + z * 1.34f, paint.roof, .4f);
                r.face(p, tip, p + x * 3 - z * 1.34f, paint.ridge, .42f);
            }
            s.tier(center, .085f, .023f, 2.3f, 2.3f, visited ? Aqua : Gold, 12, .7f);
        }
        for (int i = 0; i < 3; ++i) {
            auto q = center + forward(i * 2.25f + .04f * t) * 37.f + Up * (31 + 6 * std::sin(i * 1.2f + .3f * t));
            if (s.clearance(q, 5, 14) > .4f && r.visible(q, 14)) s.balloon(q, 2.87f, i ? paint.roof : paint.ridge);
        }
    }
};

void Scene::nest(int world, int slot, bool saved) const
{
    auto site = nestAt(world, slot);
    float d = rangeDistance(site, r.eye);
    if (d > (saved ? 140 : 360)) return;
    auto p = onLand(site, r.eye);
    if (!r.visible(p + Up * 3, 9)) return;
    const auto& ink = paints[world];
    tier(p, .015f, .18f, 2.9f, 2.77f, ink.base, 12);
    tier(p, .195f, .13f, 2.79f, 2.79f, saved ? Aqua : Gold, 12, .8f);
    tier(p, .325f, .1f, 2.66f, 2.6f, ink.wall, 12);
    if (saved) {
        tier(p, .425f, .06f, 2.28f, 2.28f, ink.ridge, 12);
        for (int j = 0; j < 8; ++j)
            jewel(p + forward(j * Pi / 4) * 2.45f + Up * .68f, .35f, Aqua);
        return;
    }
    // The open petals mark the 6m rescue radius without hiding the cub.
    if (d < 154) {
        for (int i = 0; i < 12; ++i) {
            float a = i * Pi / 6;
            auto root = p + Up * .08f + forward(a) * 2.7f;
            auto tip = root + forward(a) * 3.3f + Up * (.33f + .14f * std::sin(i + t * 2));
            auto center = (root + tip) * .5f + Up * .23f;
            quad(root, center + right(a) * .86f, tip, center - right(a) * .86f, i % 2 ? ink.ridge : Cream, .64f);
            r.sparkle(tip, Gold, .54f, 190, true);
        }
        auto dir = r.eye - p;
        dir.y = 0;
        if (length(dir) < .1f) dir = South;
        starCub(r, p + Up * (.72f + .1f * std::sin(t * 2)), Up, normalized(dir), world, 1.53f, t, 1);
    }
    if (d > 6) {
        for (int sign : { -1, 1 }) {
            auto foot = p + East * (sign * 5.17f);
            if (clearance(foot, .57f, 5.74f) < .25f) continue;
            tier(foot, 0, 4.5f, .43f, .21f, ink.base);
            tier(foot, 4.5f, .31f, .47f, .5f, Gold);
            jewel(foot + Up * 5.66f, 1.04f, ink.ridge);
        }
        starGem(r, p + Up * (5.33f + .24f * std::sin(t * 2.12f)), .77f, t);
    }
}

void Scene::beacon(int world, unsigned rescued, bool lit) const
{
    auto location = beaconAt(world);
    if (rangeDistance(location, r.eye) > 680) return;
    auto p = onLand(location, r.eye);
    if (!r.visible(p + Up * 18, 31)) return;
    auto& ink = paints[world];
    Color core = lit ? Aqua : rescued == 7 ? Gold : ink.ridge;
    tier(p, 0, .14f, 11, 11, ink.base, 24);
    tier(p, .14f, .08f, 10.6f, 10.6f, core, 24, .71f);
    tier(p, .22f, .06f, 10.2f, 10.2f, ink.wall, 24);
    for (int i = 0; i < 3; ++i) {
        float angle = i * 2 * Pi / 3;
        auto dir = forward(angle);
        auto foot = p + dir * 8;
        float k = clearance(foot, 2.43f, 17);
        if (k <= .06f) continue;
        auto top = foot + (Up * 12 - dir * 4) * k;
        r.pole(foot, top, 1.43f * k, .62f * k, ink.base, 6);
        r.pole(top, top + Up * .74f, k, k, Gold, 6, .61f);
        jewel(top + Up * (2.8f * k), k * 2.1f, rescued & (1u << i) ? Aqua : Stone);
    }
    Vec3 orb = p + Up * (20 + std::sin(t * 1.87f));
    if (clearance(p, 6, 31) > .23f || r.eye.y - p.y < 13) {
        jewel(orb, 6.3f, core);
        for (int i : { -1, 1 }) {
            auto axis = forward(t * .6f + i * .83f);
            ring(orb, axis * 8, (Up + right(t * .6f + i * .83f) * i) * 5, .27f, i < 0 ? Gold : core, 24);
        }
        if (lit) {
            tier(p, 24, 96, .83f, .05f, Aqua, 8, 1);
            for (int j = 0; j < 18; ++j) {
                float angle = j * 2.4f + t;
                auto q = orb + Up * std::fmod(j * 5.7f + t * 13, 89.f) + forward(angle) * 3;
                r.sparkle(q, Aqua, 2.1f, 214, true);
            }
        }
    }
}

void Scene::tree(const Evercoil& g) const
{
    auto site = HeartTree - South * 39;
    float d = rangeDistance(site, r.eye);
    if (d > 1370) return;
    auto p = onLand(site, r.eye);
    if (!r.visible(p + Up * 94, 143)) return;
    bool near = d < 471;
    Color bark = g.won ? 0x8b4d45 : 0x44345d, vein = g.won ? Gold : 0x8cf7ff;
    // The canopy can be seen from over a kilometre away. Only retract the base
    // when the chase camera passes directly through the roots.
    float trunk = clearance(p, 18, 68);
    tier(p, 0, 34, 21 * trunk, 12 * trunk, bark, 12);
    tier(p, 34, 52, 12 * trunk, 8, bark, 12);
    tier(p, 86, 74, 11, 4, bark, 10);
    for (int i = 0; i < 12; ++i) {
        auto dir = forward(i * Pi / 6 + .31f);
        auto elbow = p + dir * (12.23f * trunk) + Up * 35;
        if (trunk > .15f) {
            auto foot = p + dir * (29 * trunk);
            if (near && clearance(foot, 6, 9) > .6f)
                r.pole(foot, elbow, 5.13f * trunk, 1.75f * trunk, bark, 7);
            r.pole(elbow, p + dir * 8 + Up * 85, trunk, .5f, vein, 5, .8f);
        }
        auto joint = p + Up * (60 + (i % 3) * 23.f);
        auto fork = joint + dir * (36 + i % 3 * 8.f) + Up * 16;
        auto crown = fork + dir * 28 + Up * 34;
        r.pole(joint, fork, 6.7f, 4.78f, bark, 8);
        r.pole(fork, crown, 4.9f, 2, bark, 7);
        bool lit = g.beacons & (1u << i);
        Color leaf = lit ? RegionColor[i] : i % 2 ? 0x5556a7 : 0x2a7ca1;
        r.orb(crown, { 37, 24, 39 }, leaf, 9, 5, .29f);
        if (near) {
            for (int j = 0; j < 7; ++j) {
                auto v = forward(j * .8976f + i * .7f);
                auto pad = crown + v * 27 + Up * (7 * std::sin(j * 13.f + i));
                r.orb(pad, { 21, 17, 20 }, mix(leaf, Cream, .08f + j * .062f), 7, 4, .28f);
                auto tassel = pad + v * 12 - Up * 7;
                auto q = tassel - Up * (23 + 12 * std::sin(j * 8.16f + i)) + East * (2 * std::sin(t + i + j));
                r.pole(tassel, q, 1, .11f, leaf, 5);
                r.sparkle(q, lit ? Gold : Aqua, 3, 195, true);
            }
        }
        if (lit) jewel(fork - Up * 6, 6, Gold);
    }
    for (int i = 0; i < 7; ++i) {
        auto v = forward(i * 2.4f);
        auto crown = p + v * (25 * std::sin(i * 1.41f)) + Up * (158 + i * 4.f);
        r.orb(crown, { 51, 29, 51 }, mix(g.won ? 0xf68299 : 0x4598c6, Ivory, .081f * i), 10, 5, .47f);
    }
    ring(p + Up * 141, East * 126, (South + Up * .22f) * 126, .69f, vein, 64);
    for (int i = 0; i < 12; ++i) {
        auto dir = forward(i * Pi / 6 + .06f * t);
        auto q = p + Up * 141 + (dir + Up * (.22f * dir.z)) * 126;
        jewel(q, 4, g.beacons & (1u << i) ? Gold : vein);
    }
    if (near) {
        for (int i = 0; i < 54; ++i) {
            float fall = std::fmod(.064f * t + i * .731f, 1.f);
            auto q = p + forward(1.73f * i + fall * .25f) * (33 + i % 12 * 5.f) + Up * (81 - fall * 80);
            r.sparkle(q, i % 2 ? Gold : vein, 1.14f, 180, i % 3 == 0);
        }
    }
}
} // namespace

void drawRangeTowns(Raster& r, Vec3 player, float t, const Evercoil& game)
{
    Scene view { r, nearRange(player, r.eye), t };
    view.tree(game);
    for (int world = 0; world < RegionCount; ++world) {
        if (rangeDistance(cityAt(world), r.eye) > 1150) continue;
        auto center = onLand(cityAt(world), r.eye);
        City { view, world, center, bool(game.visited & (1u << world)) }.draw();
        for (int j = 0; j < 3; ++j)
            view.nest(world, j, game.rescued[world] & (1u << j));
        view.beacon(world, game.rescued[world], game.beacons & (1u << world));
    }
}
} // namespace snakecraft::wild
