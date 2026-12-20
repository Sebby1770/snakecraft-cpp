#include "StarBeasts.hpp"
#include "Starcoil.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Color Midnight = 0x111435, Deep = 0x201a53, Pearl = 0xfff5da, Sun = 0xffb526;
constexpr Color Gleam = 0xffec89, Water = 0x39eeff, Ember = 0xff3644;
constexpr Vec3 Front { 0, 0, 1 }, Across { 1, 0, 0 };

struct Plumage {
    Color coat, highlight, trim;
};
constexpr Plumage colours[] {
    { 0xff8db6, 0xffc4d2, 0x1ddda8 }, // blossom hare
    { 0xfa9134, 0xffcb54, 0x9c421e }, // honey fox
    { 0x92d8ff, 0xeaffff, 0x315bd7 }, // snow bear
    { 0x21cdbf, 0x95fff1, 0xff6b98 }, // reef axolotl
    { 0xf85440, 0xff9f29, 0x432c70 }, // little wyvern
    { 0x985bff, 0xd59cff, 0x27fff2 }, // lunar moth
    { 0xffb455, 0xffe9ae, 0x09cdcb }, // Fenn, sand fox
    { 0x38c775, 0xa8ffa5, 0xffcf31 }, // Wick, lantern frog
    { 0xca7346, 0xffcf61, 0x2fe6fa }, // Cog, wind-up mouse
    { 0x87cafe, 0xecfffa, 0x7351df }, // Nimbus, winged lamb
    { 0x4145ac, 0x67ddff, 0xffd533 }, // Zip, lightning glider
    { 0xffadbf, 0xfff7cf, 0x3ed69d } // Halo, spring fawn
};
static_assert(std::size(colours) == PlanetCount);

// The animal's local +Z points forward. Ellipsoids turn with the creature as
// its feet follow the planet. Use fewer slices for features smaller than an eye.
struct Frame {
    Raster& r;
    Vec3 origin, vertical, nose;
    float scale;
    Vec3 x = cross(nose, vertical);
    float range = distance(origin, r.eye) / scale;
    bool close = range < 12;
    bool distant = range > 31;

    Vec3 vector(Vec3 p) const { return x * p.x + vertical * p.y + nose * p.z; }
    Vec3 point(Vec3 p) const { return origin + vector(p) * scale; }
    void glow(Vec3 p, Color tone, float size, int alpha = 170, bool star = false) const
    {
        r.sparkle(point(p), tone, scale * size, alpha, star);
    }
    void pipe(Vec3 a, Vec3 b, float start, float end, Color tone, float lit = .59f) const
    {
        r.pole(point(a), point(b), scale * start, scale * end, tone, distant ? 4 : close ? 8 : 6, lit);
    }
    void bead(Vec3 p, float size, Color tone, float lit = .64f) const
    {
        int n = distant ? 5 : close ? 10 : 7;
        r.orb(point(p), Vec3 { size, size, size } * scale, tone, n, std::max(n / 2, 3), lit);
    }

    void oval(Vec3 center, Vec3 size, Color tone, float lit = .43f, Vec3 axis = Up, bool eye = false) const
    {
        float radius = std::max({ size.x, size.y, size.z });
        Vec3 c = point(center);
        if (!r.visible(c, scale * radius)) return;
        Vec3 v = vector(normalized(axis));
        Vec3 h = normalized(cross(std::abs(dot(v, nose)) < .95f ? nose : vertical, v));
        Vec3 f = cross(v, h);
        int sides = radius > range * .055f ? 20 : radius > range * .022f ? 12 : radius > range * .01f ? 8 : 6;
        if (eye && range < 18) sides = 16;
        int rings = sides / 2;
        struct Corner {
            Vec3 p, n;
        };
        std::array<Corner, 21> row;
        auto tri = [&](Corner a, Corner b, Corner d) {
            if (dot(r.eye - a.p, a.n + b.n + d.n) <= 0) return;
            if (sides >= 12)
                r.smoothFace(a.p, b.p, d.p, a.n, b.n, d.n, tone, lit);
            else
                r.face(a.p, b.p, d.p, tone, lit);
        };
        for (int j = 0; j <= rings; ++j) {
            float a = Pi * (float(j) / rings - .5f);
            float y = std::sin(a), k = std::cos(a);
            Corner prev { }, old { };
            for (int i = 0; i <= sides; ++i) {
                float b = 2 * Pi * i / sides;
                float sx = k * std::cos(b), sz = k * std::sin(b);
                Corner here { c + (h * (size.x * sx) + v * (size.y * y) + f * (size.z * sz)) * scale,
                    normalized(h * (sx / size.x) + v * (y / size.y) + f * (sz / size.z)) };
                if (i && j) {
                    if (j > 1) tri(old, row[i], here);
                    if (j < rings) tri(old, prev, here);
                }
                if (j) old = row[i];
                row[i] = prev = here;
            }
        }
    }
};

// A curved, tapered leaf with contrasting faces for ears, fins and tail tips.
void plume(const Frame& g, Vec3 a, Vec3 b, Vec3 halfWidth, Vec3 bow, Color outer, Color inner)
{
    Vec3 p = g.point(a);
    for (int j = 1; j <= 5; ++j) {
        float u = j * .2f;
        Vec3 guide = a + (b - a) * u + bow * (4 * u * (1 - u));
        Vec3 q = g.point(guide);
        for (int side : { -1, 1 }) {
            auto edge = [&](float v) {
                return g.point(a + (b - a) * v + (halfWidth * side + bow * .45f) * std::sin(Pi * v));
            };
            auto x = edge(u - .2f), y = edge(u);
            auto shade = side > 0 ? outer : inner;
            g.r.face(p, q, y, shade, .66f);
            g.r.face(p, x, y, shade, .65f);
        }
        p = q;
    }
}

void eyes(const Frame& g, Vec3 center, float s, float blink, Color tint)
{
    auto at = [&](float x, float y, float z) { return center + Vec3 { x, y * blink, z } * s; };
    g.oval(center, Vec3 { .98f, 1.12f * blink, .73f } * s, Midnight, .34f, Up, true);
    if (blink < .28f) return;
    g.oval(at(0, -.10f, .25f), Vec3 { .87f, .95f * blink, .64f } * s, tint, .59f, Up, true);
    g.oval(at(.025f, .055f, .42f), Vec3 { .765f, .845f * blink, .57f } * s, 0x0d0e26, .39f, Up, true);
    g.bead(at(.29f, .42f, .905f), s * .25f, 0xffffff, 1);
    g.bead(at(-.33f, -.31f, .907f), s * .124f, 0xadffff, 1);
}

struct Manta {
    Frame g;
    float t, charge;
    Color sky, highlight;
    bool solar;
    float beat = 2.52f * t;
    float lift = std::sin(beat) * .16f;
    Color warning = mix(solar ? Gleam : Water, 0xff3624, charge);

    // A travelling wave sweeps from nose to tip and then through the
    // flexible trailing edge. Shorter ripples follow each scallop.
    Vec3 wing(float sign, float u, float v) const
    {
        float sweep = std::sin(beat - 1.78f * u - .78f * v);
        float arch = std::sin(Pi * u);
        float x = .56f + u * (4.07f - .28f * sweep * sweep);
        float y = .19f + u * (.61f + 1.28f * sweep) + arch * (.52f - v * .56f) - v * (1 - u) * .82f + lift
            + .14f * std::sin(2 * Pi * v) * arch;
        float z = 1.02f - (1.64f + .38f * std::cos(beat - u)) * u * u
            - v * ((1 - u) * (2.92f + .16f * std::cos(8 * Pi * u)) + arch * .61f);
        return { sign * x, y, z };
    }

    void sail(float sign) const
    {
        int n = g.close ? 32 : g.distant ? 12 : 20;
        int ribs = g.distant ? 6 : 12;
        Color tip = mix(highlight, 0xffba46, charge);
        Color body = mix(sky, 0xf12f78, charge);
        for (int j = 0; j < n; ++j) {
            float u = float(j) / n, w = float(j + 1) / n;
            Vec3 a = wing(sign, u, 0), b = wing(sign, w, 0);
            float width = .078f * (1 - u) + .031f;
            g.pipe(a, b, width, width, Sun, .89f);
            g.pipe(a + Up * width, b + Up * width, .022f, .022f, Gleam, 1);
            for (int k = 0; k < ribs; ++k) {
                float v = float(k + 1) / ribs;
                Vec3 c = wing(sign, u, v), d = wing(sign, w, v);
                Color ink = mix(Deep, body, .22f + .7f * u);
                ink = mix(ink, tip, .21f * (1 + std::sin(9 * u - 4 * v - beat)) + .36f * v);
                if (k == 0 || k == ribs - 1) ink = mix(ink, tip, .85f);
                if (k == ribs - 2) ink = Deep;
                auto x = g.point(a), y = g.point(b), z = g.point(c), h = g.point(d);
                g.r.face(x, y, z, ink, .72f);
                g.r.face(y, z, h, mix(ink, highlight, .055f), .75f);
                if (k == ribs - 1) g.pipe(c, d, .027f, .027f, Gleam, 1);
                a = c;
                b = d;
            }
        }
        // Sol's overlapping flight feathers bend at the same joints as the sail.
        if (solar) {
            for (int i = 0; i < 8; ++i) {
                float u = .16f + i * .108f;
                auto root = wing(sign, u, .77f);
                auto end = wing(sign, u, 1) + Vec3 { sign * (.37f + .32f * u),
                    -.38f + .51f * std::sin(beat - 2 * u), -.66f - .56f * u };
                plume(g, root, end, { sign * .23f, .04f, 0 }, Up * .17f, i % 2 ? Pearl : highlight, Sun);
                g.glow(end, warning, .3f, 156);
            }
        }
        // Matching constellations are stitched into both sails.
        Vec3 previous;
        for (int i = 0; i < 7; ++i) {
            float u = .16f + i * .114f;
            float v = i % 2 ? .58f : .34f;
            auto star = wing(sign, u, v);
            if (i) g.pipe(previous, star, .014f, .014f, Gleam, 1);
            g.bead(star, i % 2 ? .06f : .098f, Pearl, 1);
            g.glow(star, warning, .44f, 138);
            previous = star;
        }
        auto end = wing(sign, 1, 0);
        g.bead(end, .1f, Gleam, 1);
        g.glow(end, Gleam, .77f, 196);
        if (g.distant) return;
        for (int k = 1; k <= 6; ++k) {
            float v = std::fmod(t * .73f + k * .16f, 1.f);
            g.glow(
                wing(sign, 1, v) + Vec3 { .16f * sign * v, -v, -v * 2.2f }, tip, .22f, 200 * (1 - v), true);
        }
    }

    void streamer(int sign) const
    {
        float side = float(sign);
        auto tail = [&](float u) {
            float a = beat - 4.26f * u + side * .63f;
            return Vec3 { side * (.37f + 1.14f * u) + .48f * std::sin(a) * u,
                .22f + lift + .62f * std::cos(a) * u, -.68f - u * (sign ? 2.98f : 4.22f) };
        };
        Vec3 a = tail(0);
        int n = g.close ? 20 : 10;
        for (int i = 1; i <= n; ++i) {
            float u = float(i) / n;
            Vec3 b = tail(u);
            float radius = .21f * (1 - u) * (1 - u) + .044f;
            g.pipe(a, b, radius + .015f, radius, i % (n / 5) ? sky : Gleam, .7f);
            a = b;
        }
        Vec3 fin = tail(1) - tail(.85f);
        plume(g, a - fin * .3f, a + fin * 1.48f, Across * .25f, Up * .16f, highlight, Gleam);
        g.glow(a + fin, highlight, .64f, 181, true);
    }

    void corona() const
    {
        Vec3 center { 0, .59f + lift, -.45f };
        float radius = 1.49f + .24f * charge;
        auto sunray = [&](float a) { return Vec3 { std::sin(a), std::cos(a), 0 }; };
        for (int i = 0; i < 36; ++i) {
            float a = t * .31f + 2 * Pi * i / 36;
            auto radial = sunray(a), rim = center + radial * radius;
            g.pipe(rim, center + sunray(a + Pi / 18) * radius, .056f, .056f, Sun, 1);
            if (i % 2) continue;
            auto tip = rim + radial * (i % 4 ? .38f : .72f);
            g.pipe(rim, tip, .153f, 0, i % 4 ? warning : highlight, .96f);
            g.glow(tip, warning, .38f, 166, i % 4 == 0);
        }
    }

    void crown() const
    {
        // A circlet and five tall, faceted points around a central jewel.
        Vec3 seat { 0, .63f + lift, .64f };
        g.pipe(seat, seat + Up * .22f, .51f, .59f, Sun, .91f);
        g.pipe(seat + Up * .14f, seat + Up * .21f, .596f, .607f, Gleam);
        for (int i = 0; i < 5; ++i) {
            float a = i * 2 * Pi / 5;
            Vec3 radial { std::sin(a), 0, std::cos(a) };
            Vec3 tip = seat + radial * .7f + Up * (i ? .66f : .83f);
            g.pipe(seat + radial * .43f + Up * .16f, tip, .235f, .021f, Sun, .86f);
            g.bead(tip, .069f, Gleam, 1);
            if (!i) g.glow(tip, Gleam, .42f, 190);
        }
        g.oval(seat + Vec3 { 0, .29f, .66f }, { .139f, .22f, .113f }, warning, .98f);
        g.glow(seat + Vec3 { 0, .32f, .74f }, warning, .53f, 148);
    }

    void draw() const
    {
        for (int i = -1; i <= 1; ++i)
            streamer(i);
        g.oval({ 0, lift - .18f, .12f }, { 1.14f, .585f, 1.72f }, Pearl);
        g.oval({ 0, lift + .095f, .047f }, { 1.26f, .72f, 1.83f }, solar ? mix(sky, Deep, .48f) : Deep);
        for (float s : { -1.f, 1.f }) {
            sail(s);
            Vec3 eye { s * .657f, lift + .066f, 1.615f };
            eyes(g, eye, .257f, 1, warning);
            Vec3 root { .901f * s, lift - .052f, 1.01f }, mid { 1.294f * s, lift - .061f, 1.534f };
            Vec3 tip { 1.393f * s, lift + .291f, 2.098f };
            g.pipe(root, mid, .201f, .137f, sky, .65f);
            g.pipe(mid, tip, .142f, .005f, Gleam, .77f);
            g.bead(mid, .149f, Sun, .9f);
            auto clasp = wing(s, .087f, 0.f);
            g.bead(clasp, .134f, Sun);
            g.bead(clasp + Front * .086f, .071f, highlight, .96f);
            g.glow(tip, warning, .35f, 135);
            Vec3 brow { .67f * s, lift + .323f, 1.503f };
            g.pipe(brow, brow + Vec3 { .32f * s, .027f, -.35f }, .065f, .003f, Gleam, .83f);
            for (int j = 0; j < 3; ++j) {
                auto fleck = Vec3 { s * (.19f + .052f * j), lift + .34f + .064f * j, 1.74f - .06f * j };
                g.bead(fleck, .036f, highlight, .98f);
            }
            for (int i = 0; i < 4; ++i) {
                Vec3 p { s * (.82f + .06f * std::cos(float(i))), lift + .625f, .34f - .36f * i };
                g.bead(p, .111f - .012f * i, highlight, .9f);
                g.glow(p, highlight, .26f);
            }
            for (int i = 0; i < 3; ++i) {
                Vec3 p { s * .87f, lift - .42f, .28f - .31f * i };
                g.pipe(p, p + Vec3 { s * .17f, .18f, -.19f }, .047f, .022f, Deep);
            }
            Vec3 a { 0, lift - .246f, 1.835f };
            for (int i = 1; i <= 7; ++i) {
                float u = i / 7.f;
                Vec3 b { .46f * s * u, lift - .246f + .11f * u * u, 1.835f - .131f * u * u };
                g.pipe(a, b, .037f, .035f, Midnight);
                a = b;
            }
        }
        for (int i = 0; i < 5; ++i) {
            float u = i * .2f;
            Vec3 a { 0, .77f + lift - .32f * u, -.14f - .27f * i };
            plume(g, a, a + Vec3 { 0, .44f - .24f * u, -.53f }, Across * .21f, Up * .18f, sky, highlight);
        }
        auto crest = Vec3 { 0, lift + .47f, 1.638f };
        g.oval(crest, { .108f, .158f, .075f }, Gleam, .91f, { 0, 1, -.65f });
        g.oval(crest + Front * .042f, { .07f, .111f, .06f }, highlight, .96f, { 0, 1, -.65f });
        if (solar)
            corona();
        else
            crown();
    }
};

struct Familiar {
    Frame g;
    int world;
    float t, joy;
    Plumage paint = colours[world];
    float wiggle = std::sin(t * 5.35f);
    float spring = .026f * std::cos(t * 3.4f) + joy * .056f * wiggle;
    Vec3 face { 0, .98f + spring, .073f };

    void ears(float s) const
    {
        auto spot = [&](float x, float y, float z) { return face + Vec3 { s * x, y, z }; };
        float flick = .044f * std::sin(t * 4.1f + s);
        switch (world) {
        case 0: {
            Vec3 angle { s * (.36f + flick), 1, -.09f };
            g.oval(spot(.39f, .555f, -.054f), { .164f, .417f, .103f }, paint.coat, .4f, angle);
            g.oval(spot(.407f, .60f, .015f), { .106f, .287f, .069f }, 0xe34c84, .5f, angle);
            if (s > 0) {
                auto flower = spot(.40f, .451f, .29f);
                for (int i = 0; i < 5; ++i) {
                    float theta = i * 2 * Pi / 5;
                    g.bead(flower + Vec3 { .085f * std::sin(theta), .085f * std::cos(theta), 0 }, .065f,
                        Pearl, .95f);
                }
                g.bead(flower + Front * .052f, .062f, Sun, 1);
            }
            break;
        }
        case 1: {
            auto base = spot(.42f, .32f, 0), middle = spot(.519f, .519f, .047f);
            auto tip = spot(.61f + flick, .78f, .077f);
            g.pipe(base, middle, .222f, .149f, paint.coat, .62f);
            g.pipe(middle, tip, .151f, .018f, paint.trim, .57f);
            g.pipe(base + Front * .147f, tip + Front * .003f - Up * .11f, .128f, 0, Pearl, .91f);
            for (int i = 0; i < 2; ++i)
                g.pipe(spot(.512f, -.142f + .08f * i, .09f), spot(.75f + .065f * i, -.16f + .147f * i, .16f),
                    .145f, 0, Pearl);
            break;
        }
        case 2:
            g.bead(spot(.45f, .409f + flick * .42f, -.026f), .235f, paint.highlight);
            g.bead(spot(.45f, .41f + flick * .42f, .07f), .155f, paint.trim);
            g.oval(spot(.311f, .048f, .409f), { .203f, .207f, .067f }, paint.trim, .5f, { s * .35f, 1, 0 });
            break;
        case 3:
            for (int i = 0; i < 3; ++i) {
                auto join = spot(.47f, .063f, .03f);
                Vec3 fin = spot(.935f - i * .078f, .48f - .265f * i + flick, .061f - .107f * i);
                plume(g, join, fin, { .061f * s, .156f, 0 }, Front * .071f, paint.trim, 0xff3c7b);
                g.bead(fin, .064f, 0xffb2c1);
            }
            break;
        case 4: {
            Vec3 base = spot(.34f, .392f, 0), elbow = spot(.49f, .516f, 0), tip = spot(.514f, .775f, -.09f);
            g.pipe(base, elbow, .177f, .099f, paint.trim);
            g.pipe(elbow, tip, .11f, .004f, Gleam, .7f);
            g.pipe(elbow - Up * .046f, elbow, .12f, .11f, Sun, .89f);
            plume(g, spot(.51f, .09f, -.06f), spot(.836f, .36f + flick, -.20f), Up * .17f, Front * .067f,
                paint.trim, Sun);
            break;
        }
        case 5: {
            auto base = spot(.23f, .422f, -.06f), tip = spot(.43f + flick, .78f, .089f);
            g.pipe(base, tip, .037f, .025f, paint.trim);
            g.bead(tip, .104f, Sun, .92f);
            g.glow(tip, Gleam, .28f, 158, true);
            for (int i = 0; i < 2; ++i) {
                auto point = spot(.96f - .1f * i, .29f - i * .58f, -.34f + .24f * wiggle);
                auto wing = spot(.4f, -.16f, -.31f);
                plume(g, wing, point, { -.111f * s, .228f, 0 }, Front * .068f, paint.trim, paint.highlight);
            }
            break;
        }
        case 6: {
            // Dune fox. The inner ears flex with their oversized outer shells.
            Vec3 root = spot(.33f, .22f, -.05f), tip = spot(.86f + flick, .92f, -.14f);
            Vec3 span { .215f * s, -.173f, 0 };
            plume(g, root, tip, span, Front * .16f, 0xa4452c, paint.coat);
            plume(g, root + Front * .10f, tip - Up * .127f + Front * .08f, span * .65f, Front * .104f,
                0xff6d75, 0xffb478);
            g.bead(tip, .048f, paint.trim, .94f);
            for (int j = 0; j < 3; ++j)
                plume(g, spot(.37f, -.15f, .31f), spot(.749f - .04f * j, -.027f - .12f * j, .13f),
                    Up * .121f, Front * .073f, Pearl, paint.highlight);
            if (s > 0) {
                auto tail = spot(.18f, -.68f, -.54f), brush = spot(.9f + flick, -.024f, -.33f);
                auto mid = (tail + brush) * .5f + Vec3 { .175f, -.18f, 0 };
                g.pipe(tail, mid, .082f, .265f, paint.coat);
                g.pipe(mid, brush, .27f, .015f, Pearl);
            }
            break;
        }
        case 7: {
            // Lantern frog with little lily pads and a firefly on a curved stalk.
            Vec3 brow = spot(.35f, .288f, .127f);
            g.bead(brow, .267f, paint.coat);
            g.oval(brow + Front * .175f, { .201f, .164f, .048f }, paint.highlight);
            g.oval(spot(.57f, -.166f, .174f), { .138f, .141f, .15f }, 0xffb132, .87f);
            g.glow(spot(.631f, -.17f, .259f), 0xffaf31, .325f, 137);
            plume(g, spot(.286f, -.507f, -.136f), spot(.852f, -.42f + flick, -.277f),
                Front * .293f, Up * .116f, 0x068e66, 0x74eb74);
            if (s > 0) {
                auto base = spot(0, .39f, -.21f), elbow = spot(0, .899f, -.16f);
                auto tip = spot(flick, .795f, .261f);
                Vec3 a = base;
                for (int i = 1; i <= 7; ++i) {
                    float u = i / 7.f;
                    auto b = base * ((1 - u) * (1 - u)) + elbow * (2 * u * (1 - u)) + tip * (u * u);
                    g.pipe(a, b, .026f, .022f, 0x19875a);
                    a = b;
                }
                g.bead(tip, .146f, Sun, .94f);
                g.bead(tip + Front * .069f, .111f, Pearl, 1);
                g.glow(tip, Gleam, .55f + .13f * wiggle, 201, true);
            }
            break;
        }
        case 8: {
            // The ear cogs turn in opposite directions. Wind-up key on the back.
            auto axle = spot(.421f, .392f, -.09f);
            g.pipe(axle - Front * .074f, axle + Front * .067f, .29f, .296f, paint.highlight, .8f);
            for (int i = 0; i < 10; ++i) {
                float a = (.83f * t + i * Pi / 5) * s;
                auto dir = Vec3 { std::sin(a), std::cos(a), 0 };
                g.pipe(axle + dir * .244f, axle + dir * .344f, .065f, .049f, Sun);
            }
            g.bead(axle + Front * .06f, .21f, 0x713e47);
            g.bead(axle + Front * .142f, .129f, paint.trim, .87f);
            g.bead(axle + Front * .245f, .05f, Pearl, 1);
            auto arm = spot(.403f, -.543f, -.392f);
            auto joint = spot(.85f, -.46f, -.38f);
            g.pipe(arm, joint, .051f, .051f, 0x633646);
            g.bead(joint, .07f, Sun);
            for (int k : { -1, 1 }) {
                auto key = joint + Vec3 { s * .074f, k * .094f, 0 };
                g.bead(key, .099f, paint.highlight);
                g.bead(key + Front * .055f, .058f, Midnight);
            }
            break;
        }
        case 9: {
            // Clouds part around the curled horns as the little lamb flaps.
            for (int i = 0; i < 4; ++i) {
                float a = i * .425f + .19f;
                g.bead(spot(.546f * std::sin(a), .452f * std::cos(a), .16f), .186f, Pearl);
            }
            auto center = spot(.611f, .212f, .188f);
            Vec3 p = center - Across * (.18f * s);
            for (int i = 1; i <= 11; ++i) {
                float a = .621f * i;
                auto q = center + Vec3 { -s * std::cos(a), std::sin(a), 0 } * (.194f - .013f * i)
                    + Front * (.016f * i);
                g.pipe(p, q, .071f, .067f, i % 2 ? Sun : Gleam, .86f);
                p = q;
            }
            for (int i = 0; i < 3; ++i) {
                auto tip = spot(1.139f - .102f * i, -.089f - .178f * i + wiggle * .16f, -.36f);
                plume(g, spot(.334f, -.591f, -.155f), tip, Up * .133f, Front * .102f, Pearl, paint.highlight);
            }
            break;
        }
        case 10: {
            auto root = spot(.433f, .314f, -.059f);
            auto tip = spot(.668f, .658f + flick, -.021f);
            g.pipe(root, tip, .204f, .018f, paint.coat);
            g.pipe(root + Front * .153f, tip + Front * .036f, .091f, .011f, paint.highlight);
            // A forked yellow bolt floats over each gliding membrane.
            auto a = spot(.432f, -.39f, .041f), b = spot(.983f, .133f + flick, .012f);
            auto mid = spot(.782f, -.02f, .086f);
            plume(g, a, b, { .18f * s, -.189f, 0 }, Front * .067f, 0x7f6bfd, paint.highlight);
            g.pipe(b, mid - Up * .119f, .047f, .083f, paint.trim, 1);
            g.pipe(mid - Up * .119f, mid - Across * (.071f * s), .079f, .055f, Gleam, 1);
            g.pipe(mid - Across * (.071f * s), spot(.468f, -.38f, .23f), .076f, 0, paint.trim, 1);
            g.glow(b, Water, .30f, 197, true);
            break;
        }
        case 11: {
            auto base = spot(.271f, .32f, -.047f), fork = spot(.412f, .645f, -.095f);
            g.pipe(base, fork, .092f, .061f, Sun, .91f);
            for (int k = 0; k < 2; ++k) {
                auto bud = spot(.37f + k * .235f, .865f - .14f * k, -.06f);
                g.pipe(fork, bud, .061f, .025f, Gleam, 1);
                g.bead(bud, .073f, k ? paint.trim : Pearl, .95f);
                g.glow(bud, Gleam, .219f);
            }
            auto tip = spot(.871f, .405f + flick, .023f);
            plume(g, spot(.369f, .104f, 0), tip, Up * .183f, Front * .135f, Pearl, 0xec5797);
            auto collar = spot(.26f, -.504f, .279f);
            for (int i = 0; i < 3; ++i)
                plume(g, collar, spot(.357f + i * .19f, -.805f + i * .162f, .23f),
                    { .106f * s, .109f, 0 }, Front * .084f, paint.trim, Pearl);
            break;
        }
        }
    }

    void draw() const
    {
        Color coat = paint.coat;
        // The nose dips on each hop, while the paws lag behind.
        g.oval({ 0, .469f + spring * .44f, -.185f }, { .501f, .433f, .49f }, coat);
        g.oval({ 0, .39f, .203f }, { .326f, .272f, .199f }, Pearl);
        g.bead({ .152f * wiggle, .426f + wiggle * .08f, -.64f }, .215f, paint.highlight);
        g.oval(face, { .641f, .525f, .542f }, coat);
        float blink =
            std::clamp(14.f * std::abs(std::fmod(4.32f + t + world * .21f, 4.32f) - 3.44f), .074f, 1.f);
        for (float s : { -1.f, 1.f }) {
            Vec3 at = face + Vec3 { .269f * s, .037f, .493f };
            eyes(g, at, .156f, blink, world == 3 ? 0x3f78ff : paint.trim);
            ears(s);
            g.oval(face + Vec3 { s * .443f, -.128f, .384f }, { .112f, .057f, .051f }, 0xff6e86, .71f);
            if (!g.distant) {
                for (int i = 0; i < 2; ++i) {
                    Vec3 spot = face + Vec3 { s * (.431f + i * .044f), -.113f, .438f - i * .008f };
                    g.bead(spot, .013f, Pearl, .99f);
                }
            }

            Vec3 paw { .293f * s, .141f + .053f * (1 + s * wiggle), .093f * s * wiggle };
            g.oval(paw, { .162f, .137f, .196f }, paint.highlight);
            Vec3 arm { .396f * s, .435f + joy * .087f * s * wiggle, .248f };
            g.oval(arm, { .146f, .208f, .142f }, paint.highlight, .52f, { s * .242f, 1, .5f });
            Vec3 brow = face + Vec3 { .273f * s, .265f, .398f };
            g.oval(brow, { .067f, .031f, .045f }, Pearl, .8f, { s * .14f, 1, 0 });
        }
        g.oval(face + Vec3 { 0, -.138f, .467f }, { .221f, .127f, .098f }, Pearl);
        auto middle = face + Vec3 { 0, -.081f, .562f };
        g.oval(middle, { .073f, .051f, .043f }, Midnight, .34f);
        g.oval(middle - Up * .117f, { .066f, .066f, .022f }, Deep);
        g.oval(middle - Up * .147f + Front * .012f, { .043f, .024f, .022f }, 0xff5f7a, .77f);
        for (float s : { -1.f, 1.f }) {
            Vec3 start = middle - Up * .075f + Front * .003f;
            Vec3 mid = start + Across * (s * .061f) - Up * .009f;
            g.pipe(start, mid, .012f, .013f, Midnight);
            g.pipe(mid, start + Across * (s * .103f) + Up * .018f - Front * .009f, .014f, .008f, Midnight);
        }
        if (world == 11) {
            auto ring = [&](int i) {
                float a = 2 * Pi * i / 32;
                return face + Vec3 { .61f * std::cos(a), .879f + .119f * std::cos(a), .55f * std::sin(a) };
            };
            for (int i = 0; i < 32; ++i) {
                g.pipe(ring(i), ring(i + 1), .022f, .022f, Gleam, 1);
                if (!(i % 8)) g.glow(ring(i), Pearl, .18f, 155, true);
            }
        }
        // A sprout on every cub is their shared family trait.
        for (float s : { -1.f, 1.f }) {
            Vec3 top = face + Up * .473f + Front * .137f;
            plume(g, top, top + Vec3 { s * .23f, .213f + .048f * s * wiggle, -.19f }, Front * .105f,
                Up * .118f, paint.trim, paint.highlight);
        }
        if (joy > 0) {
            g.pipe({ 0, .431f, .443f }, { 0, .528f, .443f }, .068f, .068f, Sun, .91f);
            g.bead({ 0, .482f, .477f }, .071f, Gleam, .9f);
            for (int i = 0; i < 4; ++i) {
                float a = 1.72f * t + Pi * .5f * i;
                Vec3 p { .89f * std::cos(a), .48f + .149f * std::sin(3 * a), .74f * std::sin(a) };
                g.glow(p, paint.highlight, .23f, 172 * joy, true);
            }
        }
    }
};

struct HunterRig {
    Frame g;
    int world;
    float t, fury;
    Color plate = mix(0x361347, colours[world].coat, .45f);
    Color heat = mix(0xff2838, 0xffed4a, fury);

    // The Farfield sentries spread scissor wings as their single stinger charges.
    void scissorWing(Vec3 joint, float s) const
    {
        float beat = .31f * std::sin(t * 12) + .31f * fury;
        Vec3 wrist = joint + Vec3 { s * .44f, beat + .16f, .04f };
        g.pipe(joint, wrist, .141f, .095f, Midnight);
        g.bead(wrist, .106f, heat, .94f);
        for (int k = 0; k < 3; ++k) {
            Vec3 tip = wrist + Vec3 { s * (.61f - .154f * k), beat + .15f - .224f * k,
                -.338f - .286f * k + fury * (.61f - .32f * k) };
            plume(g, wrist, tip, Front * .143f, Up * .074f, plate, colours[world].trim);
            g.pipe(wrist, tip, .045f, .002f, heat, .88f);
        }
    }

    void draw() const
    {
        // Split the shell before a shot, exposing the glowing accumulator.
        g.oval({ 0, 0, -.111f }, { .632f, .46f, .714f }, Midnight);
        g.oval({ 0, .207f, -.19f }, { .296f, .419f, .382f }, heat, .89f);
        if (world >= SectorSize) {
            Vec3 bend { 0, .887f, -.819f }, joint { 0, 1.08f, -.353f };
            Vec3 tip { 0, 1.09f - .35f * fury, .489f };
            g.pipe({ 0, .033f, -.62f }, bend, .184f, .111f, plate);
            g.bead(bend, .157f, Sun);
            g.pipe(bend, joint, .129f, .213f, Midnight);
            g.pipe(joint, tip, .186f, .009f, heat, .95f);
            g.glow(tip, Ember, .5f + .33f * fury, 179, true);
        }
        for (float s : { -1.f, 1.f }) {
            Vec3 panel { s * (.315f + .143f * fury), .239f, -.19f };
            g.oval(panel, { .381f, .373f, .769f }, plate, .44f, { s * .48f, 1, -.29f });
            Vec3 root { .472f * s, .154f, -.114f };
            if (world >= SectorSize) {
                scissorWing(root, s);
            } else {
                for (int k = 0; k < 2; ++k) {
                    float beat = std::sin(t * 26 - 1.1f * k);
                    Vec3 tip { s * (1.14f - .15f * k), .19f + .343f * beat, -.451f - .46f * k };
                    plume(g, root, tip, Front * .19f, Up * .132f, 0x5348b0, 0xd458fa);
                    g.pipe(root, tip, .048f, .014f, 0xfb9afd, .94f);
                }
            }
            for (int k = 0; k < 3; ++k) {
                float slide = .057f * std::sin(t * 4 + k);
                Vec3 start { .46f * s, -.224f, .369f - .34f * k };
                Vec3 joint = start + Vec3 { .312f * s, -.131f + slide, .106f - .18f * k };
                Vec3 end = joint + Vec3 { .062f * s, -.303f + slide, -.117f };
                g.pipe(start, joint, .104f, .084f, Midnight);
                g.bead(joint, .098f, Sun, .75f);
                g.pipe(joint, end, .073f, 0, 0xa5b0ec);
            }
            Vec3 hinge { .487f * s, -.161f, .459f }, mid { .562f * s, -.281f, .669f };
            Vec3 tip { (.21f + .13f * fury) * s, -.226f, .945f };
            g.pipe(hinge, mid, .161f, .118f, 0x8053bf);
            g.pipe(mid, tip, .119f, 0, Gleam, .65f);
            Vec3 horn { .314f * s, .242f, .308f };
            Vec3 spike = horn + Vec3 { s * .228f, .47f, .25f };
            g.pipe(horn, spike, .139f, .011f, 0xd99c5e);
            g.bead(spike, .051f, heat, 1);
            if (!g.distant) {
                for (int i = 0; i < 3; ++i) {
                    Vec3 stud = panel + Vec3 { .096f * s, .325f, -.274f + .206f * i };
                    g.bead(stud, .062f, i == 1 ? heat : Sun, .91f);
                }
            }
        }
        g.oval({ 0, .011f, .441f }, { .662f, .356f, .331f }, 0x232548);
        g.oval({ 0, -.011f, .59f }, { .553f, .247f, .201f }, 0x78518e, .58f);
        g.oval({ 0, .012f, .658f }, { .534f, .228f, .172f }, Midnight);
        for (float s : { -1.f, 1.f }) {
            auto eye = Vec3 { s * .25f, .05f, .831f };
            g.pipe(eye - Vec3 { s * .146f, .072f, 0 }, eye + Vec3 { s * .116f, .063f, -.081f }, .073f, .044f,
                heat, 1);
            g.glow(eye, Ember, .354f, 165);
            auto bolt = Vec3 { .551f * s, .035f, .609f };
            g.bead(bolt, .069f, Sun, .76f);
            g.bead(bolt + .046f * Front, .037f, Midnight);
            auto thruster = Vec3 { s * .225f, -.08f, -.746f };
            g.pipe(thruster, thruster - Front * .18f, .204f, .163f, Midnight);
            g.pipe(thruster - Front * .18f, thruster - Front * (.43f + .078f * std::sin(23 * t)), .133f, 0,
                Ember, 1);
            g.glow(thruster - Front * .2f, Ember, .48f, 140);
        }
        g.glow({ 0, .631f, -.157f }, heat, .41f + .45f * fury, 170, true);
        if (fury > .05f) g.glow({ 0, .016f, .872f }, Ember, 1.4f * fury, 226 * fury);
    }
};
} // namespace

void starGuardian(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge)
{
    if (scale <= 0 || !r.visible(feet + up * scale, 6.4f * scale)) return;
    constexpr Color sky[SectorSize] { 0x1b83da, 0xa94d24, 0x3882e1, 0x0473c7, 0xe03460, 0x6841cb };
    constexpr Color shine[SectorSize] { 0x28ffcb, 0xffcf42, 0xa5feff, 0x2ff9fa, 0xffa41e, 0xea78ff };
    int i = std::clamp(world, 0, PlanetCount - 1);
    Frame frame { r, feet + up * (scale * 1.2f), up, facing, scale };
    bool solar = i >= SectorSize;
    Manta { frame, t, clamp01(charge), solar ? colours[i].coat : sky[i],
        solar ? colours[i].highlight : shine[i], solar }.draw();
}

void starCub(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge)
{
    if (scale <= 0 || !r.visible(feet + up * scale, 1.29f * scale)) return;
    Frame frame { r, feet, up, facing, scale };
    Familiar { frame, std::clamp(world, 0, PlanetCount - 1), t, clamp01(charge) }.draw();
}

void starHunter(Raster& r, Vec3 feet, Vec3 up, Vec3 facing, int world, float scale, float t, float charge)
{
    if (scale <= 0 || !r.visible(feet + up * scale, 1.64f * scale)) return;
    Frame frame { r, feet + up * ((1.01f + .105f * std::sin(t * 4.6f)) * scale), up, facing, scale };
    HunterRig { frame, std::clamp(world, 0, PlanetCount - 1), t, clamp01(charge) }.draw();
}

} // namespace snakecraft::wild
