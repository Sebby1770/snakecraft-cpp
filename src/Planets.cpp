#include "Planets.hpp"
#include "Starcoil.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr float size = GlobeRadius;
struct Paint {
    Color grass, hill, bank, foam, water, channel, shade, petal;
};
constexpr std::array<Paint, PlanetCount> paints {
    { { 0x24b986, 0xb5e552, 0xffdc83, 0xa2ffea, 0x10cee7, 0x1989dc, 0x16886b, 0xffea78 },
        { 0xe37a38, 0xffca58, 0xffe698, 0xffdc46, 0xff9a0e, 0xde560f, 0xb95529, 0xff4076 },
        { 0x79bbef, 0xf2fbff, 0xc6f7ff, 0x79edff, 0x409bdf, 0x3663c4, 0x5c8ec7, 0xd8ffff },
        { 0x315ea4, 0x19b3bb, 0x7fe6dd, 0x5bfffa, 0x2b90ff, 0x3327a9, 0x193576, 0x8dfff5 },
        { 0x271d43, 0x834154, 0xd94b22, 0xff7126, 0xffb51b, 0xffef82, 0x321430, 0xff9933 },
        { 0x32266b, 0xb364c7, 0x7d78f0, 0x5efbff, 0x479bea, 0x3c42cb, 0x332059, 0xfcb7ff },
        { 0xdb5327, 0xffd360, 0xffec9e, 0x8bffdc, 0x06d5c4, 0x018daf, 0x933439, 0xff5b51 },
        { 0x172659, 0x158f83, 0x18bfaf, 0x65ffce, 0x147ab3, 0x262578, 0x141e50, 0xffce57 },
        { 0x30324e, 0x28868c, 0xffc870, 0xae562c, 0x6b3451, 0x25dedd, 0x18243b, 0xff9e53 },
        { 0x3caeee, 0xd0fffa, 0xffffff, 0xa7f7ff, 0x5984f5, 0x5b49cc, 0x3572c1, 0xffcac5 },
        { 0x170e3e, 0x5c4abd, 0x9265ff, 0xc19bff, 0x64ccff, 0xf2ffff, 0x170f46, 0x43ecff },
        { 0x049693, 0xafea70, 0xffda7e, 0xfffce6, 0xffbae7, 0xff6ca5, 0x006e69, 0xff9ad9 } }
};

float random01(unsigned seed)
{
    seed = (seed ^ (seed >> 16)) * 0x21f0aaadu;
    seed = (seed ^ (seed >> 15)) * 0x735a2d97u;
    return float(seed & 65535) / 65536;
}

// Continuous fields on the sphere keep the shores seamless at both poles.
// All landforms share the clipping pass below, from the machine's belt
// tracks to the archipelago of clouds.
float river(Vec3 p, int world)
{
    float a = world * 1.05f;
    float x = p.x * std::cos(a) + p.z * std::sin(a), z = p.z * std::cos(a) - p.x * std::sin(a);
    switch (world) {
    case 6: return z * .83f + .32f * x + .22f * std::sin(7 * p.y + x);
    case 7: return .73f * x + .3f * std::sin(6 * p.y - z) + .21f * std::cos(7 * z + x);
    case 8: return (std::abs(p.y + .28f * x) - .38f) * 2.3f;
    case 9: return .34f * (std::sin(5 * x + z) + std::sin(5 * p.y + 3 * x) + std::sin(5 * z + p.y));
    case 10: return (x + .14f * std::sin(12 * z + 9 * p.y) + .05f * std::sin(24 * x + 16 * z)) * 1.7f;
    case 11: return z + .32f * std::sin(6 * p.y + x * 2) + .18f * std::cos(9 * x);
    }
    return x + .29f * std::sin(4 * p.y + 2 * z + a) + .19f * std::sin(6 * z - 3 * p.y)
        + .07f * std::sin(9 * x + 4 * z);
}
struct Tile {
    Vec3 a, b, c;
    Color color;
    float glow;
};
struct Sample {
    Vec3 p;
    float value;
};
struct Site {
    Vec3 n;
    float water;
    int seed;
};
struct Atlas {
    std::vector<Tile> tiles;
    std::vector<Site> sites;

    // Clip each terrain triangle once per colour band. Matching shores,
    // shallows and beaches are baked into the ground instead of floating
    // textured layers, so the whole surface stays traversable.
    void cut(Sample a, Sample b, Sample c, int world)
    {
        auto ink = paints[world];
        Vec3 n = (a.p + b.p + c.p) / 3;
        float wave =
            std::sin(n.x * 10 + n.z * 3) + std::sin(n.y * 8 + n.x * 5) + std::sin(n.z * 11 + n.y * 4);
        float amount = .51f + .142f * wave + .026f * std::sin(71 * n.x - 39 * n.y);
        if (world == 6) {
            // Overlapping scallops of light on the crests of the dunes.
            float crest = 1 - std::abs(std::sin(n.y * 7 + 1.13f * std::sin(n.x * 4 + n.z)));
            amount = amount * .59f + crest * .53f;
        }
        Color field = mix(ink.grass, ink.hill, amount);
        // Narrow towpaths trace both banks. Leave natural terrain in the reef.
        const Color path[] = { 0xf8c373, 0xb95528, 0x92cfff, field, 0xb73923, 0x9b84f7,
            0xffc663, field, 0xfba846, field, field, 0xffeaa2 };
        const Color bands[] = { field, path[world], field, ink.bank, ink.foam, ink.water, ink.channel,
            ink.water, ink.foam, ink.bank, field, path[world], field };
        const float edges[] = { -.385f, -.329f, -.21f, -.155f, -.13f, -.074f, .074f, .13f, .155f, .21f, .329f,
            .385f, 4 };
        std::array<Sample, 12> src { }, dst { }, strip { };
        src[0] = a;
        src[1] = b;
        src[2] = c;
        int count = 3;
        for (int i = 0; i < 13 && count > 2; ++i) {
            float edge = edges[i];
            int left = 0, right = 0;
            Sample prev = src[count - 1];
            for (int j = 0; j < count; ++j) {
                auto point = src[j];
                if ((prev.value < edge) != (point.value < edge)) {
                    float d = (edge - prev.value) / (point.value - prev.value);
                    Sample tip { prev.p + (point.p - prev.p) * d, edge };
                    dst[right++] = strip[left++] = tip;
                }
                if (point.value < edge)
                    strip[left++] = point;
                else
                    dst[right++] = point;
                prev = point;
            }
            int width = std::abs(i - 6);
            float glow = width >= 4 ? .26f : world == 4 || world == 10 ? .94f : width == 3 ? .42f : .69f;
            for (int j = 2; j < left; ++j)
                tiles.push_back({ strip[0].p, strip[j - 1].p, strip[j].p, bands[i], glow });
            src = dst;
            count = right;
        }
    }

    explicit Atlas(int world)
    {
        constexpr int grid = 20;
        tiles.reserve(7800);
        for (int side = 0; side < 6; ++side) {
            auto sample = [&](int col, int row) {
                float x = (col * 2 - grid) / float(grid), y = (row * 2 - grid) / float(grid),
                      z = side % 2 ? 1.f : -1.f;
                if (col > 0 && col < grid && row > 0 && row < grid) {
                    auto seed = unsigned(col + row * grid + side * grid * grid);
                    x += .036f * (random01(seed) - .5f);
                    y += .036f * (random01(seed + 4113) - .5f);
                }
                Vec3 n = normalized(side < 2 ? Vec3 { x, y, z }
                        : side < 4           ? Vec3 { z, x, y }
                                             : Vec3 { y, z, x });
                return Sample { n * size, river(n, world) };
            };
            for (int i = 0; i < grid; ++i)
                for (int j = 0; j < grid; ++j) {
                    auto a = sample(i, j), b = sample(i, j + 1), c = sample(i + 1, j + 1),
                         d = sample(i + 1, j);
                    cut(a, b, c, world);
                    cut(a, c, d, world);
                }
        }
        // A golden angle distributes the sites evenly, without bunching at
        // the poles. The smaller samples are flowers, pebbles and ripples.
        for (int count : { 114, 620 }) {
            for (int i = 0; i < count; ++i) {
                float y = (i + .5f) * 2 / count - 1;
                float s = std::sqrt(1 - y * y);
                Vec3 p = forward(i * 2.3999632f + .803f * world + (count == 114 ? .67f : 0.f)) * s + Up * y;
                sites.push_back({ p, std::abs(river(p, world)), count == 114 ? i : i + 114 });
            }
        }
    }
};

struct Frame {
    Vec3 x, y, z;
    Vec3 rotate(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }
};

// Build models on a tangent frame, so a roof or a flower faces out even
// when crossing the back of the globe. Keep their orientation world-fixed.
struct Model {
    Raster& r;
    Vec3 p, x, y, z;
    float scale, t;
    int seed;
    bool detail;

    Vec3 at(float a, float b, float c) const { return p + x * a + y * b + z * c; }
    void ball(Vec3 q, float radius, Color color, float glow = .18f) const
    {
        r.orb(q, Vec3 { radius, radius, radius } * scale, color, 6, 4, glow);
    }
    void cone(Vec3 a, Vec3 b, float ra, float rb, Color color, float glow = .18f, int sides = 7) const
    {
        r.pole(a, b, ra * scale, rb * scale, color, sides, glow);
    }
    void column(float a, float b, float ra, float rb, Color color, float glow = .18f, int sides = 7) const
    {
        cone(p + y * a, p + y * b, ra, rb, color, glow, sides);
    }
    void quad(Vec3 c, Vec3 a, Vec3 b, Color color, float glow = .2f) const
    {
        r.face(c - a - b, c - a + b, c + a + b, color, glow);
        r.face(c - a - b, c + a + b, c + a - b, color, glow);
    }
    void box(Vec3 c, Vec3 a, Vec3 b, Vec3 d, Color color) const
    {
        quad(c + a * (dot(r.eye - c, a) > 0 ? 1 : -1), b, d, color);
        quad(c + b * (dot(r.eye - c, b) > 0 ? 1 : -1), a, d, color);
        quad(c + d * (dot(r.eye - c, d) > 0 ? 1 : -1), a, b, color);
    }
    void shaft(Vec3 base, Vec3 span, float radius, Color color) const
    {
        auto stem = base + span * .69f;
        cone(base, stem, radius * .87f, radius, color, .43f, 5);
        cone(stem, base + span, radius, 0, mix(color, Ivory, .5f), .7f, 5);
        if (detail) r.sparkle(base + span, color, radius * scale * 1.7f, 124, true);
    }
    void banner(Vec3 foot, float length) const
    {
        auto a = foot + y * length;
        cone(foot, a, .042f, .025f, 0x72354d, .18f, 5);
        auto tip = a + x * .84f - y * .22f + z * (.14f * std::sin(t * 4 + seed));
        r.face(a, a - y * .41f, tip, 0xff3146, .63f);
        ball(a, .075f, Gold, .92f);
    }
    void windmill() const
    {
        column(-.13f, 2.15f, .94f, .69f, 0xffebb3);
        column(.05f, .34f, .96f, .92f, 0x9b5248);
        column(1.85f, 2.09f, .83f, .83f, 0xad4d3d);
        column(2.1f, 3.15f, 1.05f, .13f, 0xd7383f);
        column(2.05f, 2.15f, 1.09f, 1.06f, 0xffb049);
        banner(p + y * 3.08f, .84f);
        quad(at(0, .52f, .92f), x * .24f, y * .4f, 0x512643);
        quad(at(0, .63f, .94f), x * .135f, y * .14f, Gold, .88f);
        Vec3 hub = at(0, 2.16f, 1.11f);
        for (int i = 0; i < 4; ++i) {
            float a = .59f * t + i * Pi * .5f + .32f * seed;
            auto d = x * std::cos(a) + y * std::sin(a);
            auto w = y * std::cos(a) - x * std::sin(a);
            cone(hub, hub + d * 1.78f, .045f, .031f, 0x712c2a, .34f, 4);
            auto center = hub + d * 1.24f + w * .16f;
            quad(center, d * .55f, w * .16f, 0xfff6cf, .72f);
            quad(center + d * .43f + z * .01f, d * .059f, w * .16f, 0xe84a34, .61f);
            if (detail)
                for (float sign : { -1.f, 1.f })
                    quad(center + d * (sign * .55f), d * .025f, w * .18f, 0x892d2b);
        }
        ball(hub, .19f, 0x803137);
        ball(hub + z * .12f, .11f, Gold, .91f);
    }
    void house(bool snow) const
    {
        Color wall = snow ? 0xb96338 : 0xffe5a4;
        Color roof = snow ? 0xecffff : seed % 2 ? 0xdf273c : 0xf65e27;
        auto wood = snow ? 0x662e33 : 0xaf4340;
        box(at(0, .51f, 0), x * .82f, y * .61f, z * .73f, wall);
        for (int side : { -1, 1 }) {
            auto eave = at(side * 1.07f, 1.02f, 0), peak = at(0, 2.02f, 0);
            auto across = (peak - eave) * .5f;
            r.face(at(0, 2, side * .73f), at(-.83f, 1.05f, side * .73f), at(.83f, 1.05f, side * .73f), wall,
                .27f);
            box((eave + peak) * .5f, across, z * .92f, (y + x * side) * .071f, roof);
            box((eave + peak) * .5f - y * .084f, across, z * .94f, (y + x * side) * .032f, wood);
            auto w = at(side * .83f, .65f, 0);
            quad(w, z * .23f, y * .28f, wood);
            quad(w + x * (side * .017f), z * .17f, y * .2f, Gold, .95f);
            if (detail) quad(w + x * (side * .022f), z * .025f, y * .22f, wood);
            auto door = at(0, .47f, side * .75f);
            quad(door, x * .19f, y * .44f, 0x51253a);
            quad(door + z * (side * .01f) + y * .15f, x * .10f, y * .12f, Gold, .92f);
            for (float a : { -.5f, .5f }) {
                auto window = at(a, .69f, side * .75f);
                quad(window, x * .156f, y * .19f, wood);
                quad(window + z * (side * .02f), x * .118f, y * .146f, Gold, .98f);
            }
        }
        auto chimney = at(.48f, 1.84f, -.29f);
        box(chimney, x * .13f, y * .38f, z * .15f, 0xb9483a);
        box(chimney + y * .35f, x * .16f, y * .059f, z * .18f, snow ? Ivory : wood);
        if (detail)
            for (int i = 0; i < 3; ++i) {
                float u = std::fmod(.51f * t + i / 3.f + seed * .147f, 1.f);
                ball(chimney + y * (.46f + u) + x * (u * u * .51f), .148f * (1 - u), Ivory, .56f);
            }
    }
    void blossom(bool pink) const
    {
        auto top = at(.14f, 1.63f, 0);
        cone(p, top, .23f, .119f, 0x843e39);
        Color base = pink ? 0xde4376 : 0x0c8e69;
        Color light = pink ? 0xffafc6 : 0x9ddc45;
        for (int i = 0; i < 3; ++i) {
            float a = 2.0944f * i + seed;
            Vec3 branch = top + (x * std::cos(a) + z * std::sin(a)) * .63f + y * (i * .15f - .15f);
            cone(p + y * .65f, branch, .12f, .067f, 0x783539);
            ball(branch, .68f, mix(base, light, i * .33f), .29f);
        }
        ball(top + y * .59f, .83f, light, .33f);
        if (detail && pink)
            for (int j = 0; j < 4; ++j) {
                float u = std::fmod(.31f * t + j * .25f + seed * .13f, 1.f), a = seed + j * 3.8f + u;
                auto q = at(std::sin(a) * 1.22f, 1.89f - u * 1.79f, std::cos(a) * 1.32f);
                r.face(q, q + x * .118f, q + z * .09f + y * .07f, 0xffc4d3, .88f);
            }
    }
    void pine() const
    {
        column(0, 1.3f, .195f, .117f, 0x633447);
        for (int i = 0; i < 3; ++i) {
            float h = .48f + i * .61f, w = 1.08f - .17f * i;
            column(h, h + 1.27f, w, .04f, 0x245579);
            column(h + .24f, h + 1.45f, w * .9f, .01f, i == 0 ? 0xa5e5ff : 0xe8ffff, .46f);
        }
    }
    void cactus() const
    {
        column(0, 1.72f, .28f, .31f, 0x259870);
        ball(p + y * 1.72f, .31f, 0x83c94a);
        for (int sign : { -1, 1 }) {
            auto a = p + y * (.91f + .21f * sign), b = a + x * (sign * .62f);
            auto c = b + y * (.57f + .21f * sign);
            cone(a, b, .18f, .17f, 0x22976a);
            ball(b, .17f, 0x22976a);
            cone(b, c, .17f, .17f, 0x53c346);
            ball(c, .171f, 0xa4dc45);
        }
        ball(at(0, 2.07f, 0), .16f, 0xff4678, .57f);
        ball(at(.12f, 2.09f, 0), .08f, Gold, .78f);
    }
    void mesa() const
    {
        column(-.18f, 1.02f, 1.38f, .86f, 0x9d3227, .29f, 6);
        column(.65f, .86f, 1.13f, 1.04f, 0xff8a32, .31f, 6);
        column(.89f, 1.88f, .88f, .92f, 0xcb532d, .22f, 6);
        column(1.74f, 2.15f, .95f, 1.24f, 0xff872b, .27f, 6);
        column(2.15f, 2.39f, 1.23f, 1.15f, 0xffca56, .39f, 6);
        if (detail)
            for (int i = 0; i < 3; ++i)
                ball(at(.59f * i - .54f, 2.39f, .11f * i), .21f, 0xe4602c);
    }
    void hive() const
    {
        for (int i = 0; i < 5; ++i) {
            float h = i * .54f;
            float w = 1.06f - .066f * (i - 1) * (i - 1);
            column(h, h + .21f, w - .138f, w, 0xe16813, .29f, 10);
            column(h + .21f, h + .56f, w, w - .06f, 0xffb51d, .31f, 10);
            column(h + .53f, h + .60f, w - .052f, w - .13f, 0xffe76a, .52f, 10);
        }
        cone(at(0, .85f, .87f), at(0, .85f, 1.09f), .39f, .38f, 0x56202a, .13f, 10);
        banner(at(0, 2.6f, 0), .8f);
        if (detail)
            for (int i = 0; i < 3; ++i) {
                float a = t * 1.79f + i * 2.21f;
                auto q = at(1.58f * std::cos(a), 1.32f + .48f * std::sin(3 * a), 1.58f * std::sin(a));
                ball(q, .122f, Gold, .9f);
                ball(q + y * .089f + x * .072f, .073f, Ivory, .79f);
                ball(q + y * .089f - x * .072f, .073f, Ivory, .79f);
            }
    }
    void reef() const
    {
        Color base = seed % 2 ? 0xe53683 : 0xff6237;
        column(0, 1.86f, .22f, .12f, base, .41f);
        for (int i = 0; i < 6; ++i) {
            float a = i * 2.42f;
            Vec3 side = x * std::sin(a) + z * std::cos(a);
            Vec3 root = p + y * (.35f + i * .19f);
            Vec3 elbow = root + side * (.94f - .073f * i) + y * .28f;
            Vec3 tip = elbow + y * (.48f + .18f * std::cos(a));
            cone(root, elbow, .15f, .11f, base, .45f, 5);
            cone(elbow, tip, .116f, .094f, mix(base, Gold, .28f), .48f, 5);
            ball(tip, .12f, 0xffc076, .83f);
            if (i % 2 == 0)
                cone(elbow - side * .28f, tip - side * .28f - y * .125f, .098f, .07f, Coral, .65f, 5);
        }
        if (detail)
            for (int i = 0; i < 3; ++i) {
                float a = t * .38f + seed + i * 2.09f;
                Vec3 q = at(1.08f * std::cos(a), 1.93f + std::sin(a * 3) * .27f, 1.08f * std::sin(a));
                auto f = z * std::cos(a) - x * std::sin(a);
                cone(q - f * .17f, q, .02f, .109f, Gold, .69f, 5);
                cone(q, q + f * .17f, .109f, .04f, 0xff8f21, .73f, 5);
                r.face(q - f * .125f, q - f * .31f + y * .126f, q - f * .31f - y * .126f, Gold, .79f);
            }
    }
    void shell() const
    {
        column(-.15f, .38f, .67f, 1.11f, 0xa758eb, .58f, 10);
        column(.36f, .48f, 1.16f, 1.23f, 0xffc4f4, .67f, 10);
        auto hinge = at(0, .47f, -.97f);
        auto last = hinge;
        for (int i = 0; i <= 9; ++i) {
            float a = (i / 9.f - .5f) * 2.65f;
            float length = (1.51f + .94f * std::cos(a));
            auto q = hinge + (x * std::sin(a) + (y * .93f - z * .34f) * std::cos(a)) * length;
            if (i) r.face(hinge, last, q, i % 2 ? 0xde78eb : 0x9f5ede, .65f);
            cone(hinge, q, .06f, .049f, 0xffccee, .7f, 5);
            ball(q, .11f, 0xff9dda, .66f);
            last = q;
        }
        auto pearl = at(0, 1.01f + .13f * std::sin(t * 1.5f + seed), .14f);
        r.orb(pearl, Vec3 { .66f, .66f, .66f } * scale, 0xffe6ff, 11, 6, .68f);
        r.sparkle(pearl + y * .3f, Aqua, 1.52f * scale, 154, true);
    }
    void basalt() const
    {
        for (int i = -1; i <= 1; ++i) {
            Vec3 base = at(i * .73f, -.2f, .31f * i);
            Vec3 top = base + y * (1.23f + random01(seed + i + 124) * 1.53f);
            cone(base, top, .65f, .51f, 0x382546, .18f, 6);
            cone(top, top + y * .062f, .51f, .48f, 0xe64313, .76f, 6);
            cone(top + y * .062f, top + y * .117f, .35f, .29f, 0xffca32, .93f, 6);
            if (detail) {
                float u = std::fmod(t * .49f + .33f * (i + 1) + seed * .21f, 1.f);
                r.sparkle(
                    top + y * (u * 1.39f) + x * (u * .32f), 0xff6819, .38f * scale, int(211 * (1 - u)), true);
            }
        }
    }
    void fortress() const
    {
        column(-.13f, 1.04f, 1.38f, 1.31f, 0x41273b, .26f, 8);
        column(.87f, 1.07f, 1.35f, 1.45f, 0xe4851c, .48f, 8);
        for (int i = -1; i <= 1; ++i) {
            auto base = at(i * .94f, .91f, .31f * i);
            float height = i ? 1.08f : 2.01f;
            float width = i ? .425f : .66f;
            auto top = base + y * height;
            cone(base, top, width, width, 0x754343, .24f, 8);
            cone(top, top + y * .22f, width, width + .113f, 0xffb821, .56f, 8);
            cone(top + y * .22f, top + y * (i ? 1.07f : 1.71f), width + .113f, .049f, i ? 0xe35918 : Gold,
                .47f, 8);
            ball(top + y * (i ? 1.07f : 1.73f), .127f, 0xffebb0, .95f);
            for (int j = 0; j < 5; ++j) {
                auto q = base + (x * std::sin(j * 1.2566f) + z * std::cos(j * 1.2566f)) * (width - .014f);
                cone(q + y * .23f, q + y * (height - .13f), .071f, .052f, Gold, .97f, 4);
            }
        }
        r.sparkle(p + y * 4.6f, Gold, .83f * scale, 186, true);
    }
    void mushroom() const
    {
        column(0, 1.36f, .27f, .18f, 0xa9b1ff, .48f);
        auto color = seed % 2 ? 0xd231ec : 0x5257ff;
        column(1.09f, 1.42f, .21f, 1.19f, 0x37fcfa, .89f, 10);
        column(1.41f, 1.57f, 1.23f, 1.22f, 0xff94ec, .89f, 10);
        column(1.57f, 2.12f, 1.22f, .75f, color, .61f, 10);
        column(2.11f, 2.36f, .75f, .21f, mix(color, Ivory, .21f), .62f, 10);
        column(2.35f, 2.38f, .22f, .15f, 0xffedf7, .88f);
        for (int i = 0; i < 7; ++i) {
            Vec3 side = x * std::cos(i * .8976f) + z * std::sin(i * .8976f);
            auto spot = side * .95f + y * 1.89f;
            cone(p + spot - (y + side) * .12f, p + spot + (y + side) * .019f, .143f, .117f, Aqua, .98f, 6);
        }
        r.sparkle(at(0, 1.43f, 0), 0xec57ff, 1.91f * scale, 111);
    }
    void temple() const
    {
        column(-.11f, .31f, 1.51f, 1.37f, 0x6339a9, .49f, 8);
        column(.3f, .44f, 1.32f, 1.21f, Gold, .71f, 8);
        for (int i = 0; i < 6; ++i) {
            auto base = at(std::sin(i * Pi / 3), .4f, std::cos(i * Pi / 3));
            cone(base, base + y * 1.54f, .15f, .119f, 0xffdde9, .59f, 6);
        }
        column(1.91f, 2.12f, 1.19f, 1.31f, Gold, .78f, 8);
        column(2.12f, 2.69f, 1.38f, .6f, 0x5e48d4, .42f, 8);
        column(2.67f, 2.89f, .63f, .4f, 0xffd268, .78f, 8);
        auto center = p + y * 3.69f;
        Vec3 axis = x * std::cos(t * .4f) + z * std::sin(t * .4f);
        Vec3 prev { };
        for (int i = 0; i <= 14; ++i) {
            float a = (i / 14.f - .5f) * 4.02f;
            auto q = center + (axis * std::sin(a) - y * std::cos(a)) * .71f;
            auto width = [](int j) { return .162f * std::sin(j * Pi / 14) + .024f; };
            if (i) cone(prev, q, width(i - 1), width(i), Gold, .98f, 5);
            prev = q;
        }
        r.sparkle(center + y * .33f, Ivory, .83f * scale, 194, true);
        ball(center + y * .33f, .14f, 0xffffcb, .99f);
    }
    void spires(Color color) const
    {
        shaft(p, y * 2.08f + x * .31f, .38f, color);
        shaft(p, y * 1.26f - x * .48f, .25f, mix(color, Ivory, .3f));
        shaft(p + z * .26f, y * .94f + z * .48f, .25f, color);
    }
    Vec3 radial(float a) const { return x * std::cos(a) + z * std::sin(a); }
    void pyramid(bool obelisk) const
    {
        float rise = obelisk ? 3.37f : 2.38f;
        float wide = obelisk ? .47f : 1.28f;
        float tip = obelisk ? .28f : .36f;
        float foot = wide + .15f;
        box(at(0, .06f, 0), x * foot, y * .18f, z * foot, 0xab4330);
        box(at(0, .24f, 0), x * (wide + .1f), y * .07f, z * (wide + .1f), 0xffb334);
        for (int i = 0; i < 4; ++i) {
            Vec3 front = radial(.5f * Pi * i), side = radial(.5f * Pi * (i + 1));
            Vec3 base = at(0, .3f, 0) + front * wide, peak = at(0, rise, 0) + front * tip;
            Vec3 edge = peak - base;
            Color rock = obelisk ? 0x3c3770 : i % 2 ? 0xffb451 : 0xf6863d;
            r.face(base - side * wide, base + side * wide, peak + side * tip, rock, .32f);
            r.face(base - side * wide, peak + side * tip, peak - side * tip, rock, .32f);
            Vec3 line = base + front * .018f;
            quad(line + edge * .52f, side * .12f, edge * .49f, 0x8f3838);
            quad(line + edge * .52f + front * .011f, side * .05f, edge * .49f, Gold, .84f);
            for (float u : { .23f, .84f })
                quad(line + edge * u, side * (wide + (tip - wide) * u), edge * .026f, 0xffe586, .68f);
            r.face(peak - side * tip, peak + side * tip, at(0, rise + .63f, 0), Gold, .87f);
        }
        r.sparkle(at(0, rise + .59f, 0), 0xffe085, scale * 1.19f, 171, true);
    }
    void palm() const
    {
        auto bend = at(.18f, 1.14f, 0), top = at(-.09f, 2.25f, .18f);
        cone(p, bend, .22f, .15f, 0x863637, .23f, 5);
        cone(bend, top, .16f, .13f, 0xb95630, .23f, 5);
        for (int i = 0; i < 8; ++i) {
            float a = i * Pi / 4 + seed;
            Vec3 d = radial(a), side = radial(a + Pi * .5f);
            float lift = .33f * (i % 2) + .13f * std::sin(t * 2 + a);
            auto tip = top + d * 1.36f + y * (lift - .44f);
            auto mid = top + d * .73f + y * (lift + .27f);
            for (int j : { -1, 1 }) {
                auto margin = mid + side * (.35f * j) - y * .16f;
                Color leaf = j < 0 ? 0x059377 : 0x82de57;
                r.face(top, mid, margin, leaf, .33f);
                r.face(mid, margin, tip, leaf, .38f);
            }
        }
        if (detail)
            for (int i = 0; i < 3; ++i)
                ball(top + radial(i * 2.1f) * .21f - y * .19f, .17f, 0xff4823);
    }
    void lantern(Color tint, Vec3 point, float radius) const
    {
        ball(point, radius, tint, .95f);
        cone(point + y * (radius * .81f), point + y * (radius * 1.24f), radius * .82f, radius * .53f,
            0xc25732, .39f, 5);
        r.sparkle(point, tint, radius * scale * 4.5f, 162);
    }
    void willow() const
    {
        auto fork = at(.19f, 1.44f, .08f);
        cone(p, fork, .42f, .21f, 0x392455);
        for (int i = 0; i < 5; ++i) {
            float a = 2 * Pi * i / 5 + .55f * seed;
            auto d = radial(a);
            cone(p + d * .82f, fork - y * .55f, .053f, .21f, 0x43316a, .28f, 5);
            auto tip = fork + d * 1.03f + y * (1.31f + .42f * std::sin(a * 4));
            cone(fork, tip, .18f, .085f, 0x5d3462, .29f, 5);
            cone(tip - y * .26f, tip + y * .47f, .78f, .38f, i % 2 ? 0x10ad99 : 0x048d96, .28f, 6);
            for (int j = -1; j <= 1; ++j) {
                float wind = .13f * std::sin(t * 1.52f + i + j * .4f);
                auto strand = tip + radial(a + j * .89f) * .52f - y * .13f;
                auto end = strand + d * wind - y * (.63f + .81f * random01(3 * i + j + seed));
                cone(strand, end, .23f, .026f, j ? 0x39e5bc : 0x009e95, .53f, 4);
                if (!j && i % 2 == 0) lantern(0xffb930, end, .17f);
            }
        }
        ball(fork + y * 1.59f, .98f, 0x46eac2, .48f);
    }
    void glowcap() const
    {
        Color ink = seed % 2 ? 0xff548f : 0xa848ee;
        Color glow = seed % 2 ? 0xffcd63 : 0x5bfffd;
        column(0, 1.83f, .39f, .16f, 0x8e7fd5, .37f);
        column(1.42f, 1.9f, .33f, 1.35f, glow, .94f, 10);
        column(1.86f, 2.04f, 1.4f, 1.32f, mix(glow, Ivory, .39f), .94f, 10);
        column(2.04f, 2.8f, 1.31f, .7f, ink, .44f, 10);
        column(2.8f, 3.06f, .7f, .14f, mix(ink, Ivory, .33f), .58f, 10);
        for (int i = 0; i < 7; ++i) {
            auto dir = radial(i * 2 * Pi / 7);
            auto q = at(0, 2.39f, 0) + dir * .99f;
            cone(q - dir * .29f, q + dir * .037f + y * .052f, .19f, .13f, glow, .95f, 6);
            if (i % 2 == 0 && detail) {
                auto base = at(0, 1.9f, 0) + dir * 1.21f;
                auto end = base - y * (.55f + .21f * std::sin(1.28f * t + seed + i));
                cone(base, end, .032f, .024f, glow, .77f, 4);
                lantern(glow, end, .115f);
            }
        }
        r.sparkle(at(0, 1.68f, 0), glow, 2.24f * scale, 155);
    }
    void escapement(bool tower) const
    {
        float h = tower ? 2.71f : .68f + random01(seed + 118) * .71f;
        column(-.1f, h, .77f, .57f, 0x63314b, .29f, 8);
        column(.08f, .31f, .81f, .86f, 0xff8238, .48f, 8);
        column(h - .37f, h - .24f, .66f, .72f, 0x6effef, .97f, 8);
        column(h - .24f, h, .72f, .76f, 0xaa4f24, .33f, 8);
        // Solid wheels with brass teeth and a contrasting insert. The teeth
        // and inlaid spokes turn together on each independent axle.
        auto hub = p + y * h;
        Color metal = seed % 2 ? 0xff9626 : 0xffcf69;
        column(h, h + .31f, 1.19f, 1.19f, metal, .32f, 16);
        column(h + .305f, h + .33f, .87f, .87f, 0x163651, .25f, 16);
        float phase = t * (seed % 2 ? .69f : -.93f) + seed;
        for (int i = 0; i < 12; ++i) {
            auto d = radial(phase + i * Pi / 6), side = radial(phase + (i + 3) * Pi / 6);
            box(hub + d * 1.25f + y * .15f, d * .23f, side * .153f, y * .143f, metal);
            if (i % 2 == 0)
                quad(hub + d * .51f + y * .34f, d * .37f, side * .087f, metal, .54f);
        }
        column(h + .31f, h + .5f, .37f, .32f, 0xda6b26, .3f, 8);
        column(h + .5f, h + .55f, .23f, .23f, 0x81fff7, .99f, 8);
        if (!tower) return;
        // The luminous dial sits proud of the housing, beneath the wheel.
        for (int sign : { -1, 1 }) {
            Vec3 dial = at(0, 1.43f, sign * .81f), axis = z * sign;
            cone(dial - axis * .27f, dial, .79f, .77f, metal, .5f, 12);
            cone(dial, dial + axis * .06f, .64f, .64f, 0xffefd5, .95f, 12);
            for (float speed : { .32f, 3.84f }) {
                float a = speed * t + seed;
                auto arm = x * (sign * std::sin(a)) + y * std::cos(a);
                auto pivot = dial + axis * .095f;
                cone(pivot, pivot + arm * (speed > 1 ? .55f : .39f), .065f, .046f, 0x331637, .26f, 4);
            }
        }
    }
    void skyIsle() const
    {
        float h = 1.47f + .22f * std::sin(t + seed);
        column(h - 1.12f, h, .12f, 1.31f, 0x6b509e, .34f);
        column(h - .38f, h, 1.01f, 1.36f, 0x9e79c4, .42f);
        column(h, h + .28f, 1.39f, 1.19f, 0x4addc8, .54f);
        column(h + .27f, h + .36f, 1.19f, 1.13f, 0xaff763, .47f);
        cone(at(.07f, h, 0), at(.15f, h + 1.19f, 0), .17f, .11f, 0x7d4456);
        ball(at(.15f, h + 1.25f, 0), .57f, 0xff87ac, .37f);
        ball(at(-.29f, h + 1.02f, 0), .39f, 0xffc09c, .36f);
        // Water spills into clouds. Each droplet follows the falling sheet.
        auto spring = at(0, h + .4f, .87f), edge = at(0, h + .16f, 1.45f);
        quad((spring + edge) * .5f, x * .26f, (edge - spring) * .5f, 0x7be9ff, .91f);
        quad(edge - y * .67f, x * .26f, y * .68f, 0x3cb9ff, .77f);
        for (int i = -1; i <= 1; ++i) {
            float u = std::fmod(t + i * .31f + 1, 1.f);
            auto drop = edge + x * (i * .17f) - y * (1.15f * u) + z * .02f;
            quad(drop - y * .07f, x * .041f, y * .12f, Ivory, 1);
            ball(at(i * .39f, .29f, 1.34f), i ? .31f : .49f, 0xe4fbff, .65f);
        }
    }
    void balloon() const
    {
        float h = 2.62f + .31f * std::sin(.84f * t + seed);
        Color silk = seed % 2 ? 0xff425f : 0x975cf5;
        column(h - 1.91f, h - 1.52f, .32f, .43f, 0xae5333, .35f, 6);
        column(h - 1.55f, h - 1.45f, .46f, .46f, Gold, .66f, 6);
        for (int i = 0; i < 4; ++i) {
            Vec3 side = radial(i * Pi * .5f);
            auto q = at(0, h - 1.47f, 0) + side * .34f;
            cone(q, q + side * .22f + y * .89f, .033f, .025f, 0x392455, .4f, 4);
        }
        column(h - 1.09f, h - .19f, .29f, 1.01f, silk, .41f, 10);
        column(h - .19f, h + .18f, 1.01f, 1.01f, 0xfff0bf, .8f, 10);
        column(h + .18f, h + .81f, 1.01f, .78f, silk, .44f, 10);
        column(h + .81f, h + 1.13f, .78f, .34f, 0xffd88a, .49f, 10);
        column(h + 1.13f, h + 1.24f, .34f, .23f, silk, .56f, 10);
    }
    void conductor(bool rods) const
    {
        Color hue = seed % 2 ? 0xba65ff : 0x43f4ff;
        column(-.09f, .51f, 1.12f, 1, 0x322a6b, .19f, 6);
        column(.5f, .63f, 1, .95f, hue, .87f, 6);
        column(.63f, .9f, .95f, .85f, 0x59429c, .31f, 6);
        float h = 3.71f + std::sin(seed * 3.5f) * .45f;
        if (!rods) {
            for (int j = -1; j <= 1; ++j) {
                auto base = at(.49f * j, .78f, .21f * j);
                auto peak = base + x * (j * .47f) + y * (j ? h * .39f : h * .68f);
                cone(base, peak, .48f, .37f, 0x252249, .34f, 5);
                cone(peak, peak + y * .18f, .38f, .34f, hue, .9f, 5);
                cone(peak + y * .18f, peak + y * .84f, .33f, 0, 0x8045e4, .3f, 5);
            }
            return;
        }
        auto tip = [&](int side) { return at(.91f * side, h - .52f * side, 0); };
        for (int sign : { -1, 1 }) {
            auto top = tip(sign);
            cone(at(.39f * sign, .71f, 0), top, .41f, .08f, 0x221548, .32f, 6);
            cone(top - y * .33f, top - y * .18f, .26f, .29f, Gold, .6f, 6);
            ball(top, .21f, 0xd7fdff, 1);
            r.sparkle(top, hue, 1.26f * scale, 168);
        }
        Vec3 prev = tip(-1);
        for (int i = 1; i <= 8; ++i) {
            float arc = std::sin(i * Pi / 8);
            float lift = .23f * std::cos(Pi * i) + .21f * std::sin(11 * t + seed + i);
            Vec3 next = tip(-1) + (tip(1) - tip(-1)) * (i / 8.f) + y * (arc * lift);
            cone(prev, next, .048f, .048f, 0xc4fcff, 1, 4);
            r.sparkle(next, hue, .57f * scale, 119);
            prev = next;
        }
    }
    void flower() const
    {
        auto tip = at(.19f * std::sin(t + seed), 1.69f, .06f);
        cone(p, tip, .17f, .09f, 0x047f71);
        Color petal = seed % 2 ? 0xff589a : 0xf29bff;
        for (int j = 0; j < 10; ++j) {
            Vec3 d = radial(j * Pi / 5), side = radial(j * Pi / 5 + Pi / 2);
            auto mid = tip + d * .86f + y * .21f;
            auto point = mid + d * .48f + y * (.29f + .19f * (j % 2));
            for (int sign : { -1, 1 }) {
                auto corner = mid + side * (.34f * sign) - y * .13f;
                Color tone = sign < 0 ? petal : mix(petal, Ivory, .56f);
                r.face(tip, mid, corner, tone, .63f);
                r.face(corner, mid, point, mix(tone, Ivory, .51f), .73f);
            }
            if (j % 2)
                r.face(p, p + d * .57f + side * .35f, p + d * 1.09f + y * .82f, 0x81df50, .44f);
        }
        ball(tip + y * .28f, .42f, Gold, .81f);
        r.sparkle(tip + y * .54f, 0xffecd5, 1.27f * scale, 151, true);
    }
    void orrery() const
    {
        column(-.12f, .34f, 1.25f, 1.03f, 0xffbf37, .52f, 8);
        column(.34f, .87f, 1.03f, .67f, Ivory, .53f, 8);
        column(.87f, 1.59f, .62f, .98f, 0xe78087, .53f, 8);
        column(1.59f, 1.75f, 1.09f, 1.21f, 0xffc843, .69f, 8);
        auto hub = at(0, 3.01f, 0);
        ball(hub, .43f, 0xffed98, 1);
        r.sparkle(hub, 0xffd970, 2.1f * scale, 143, true);
        for (int j = 0; j < 2; ++j) {
            auto axis = radial((j ? -.46f : .51f) * t + seed);
            auto tilt = j ? (radial(-.46f * t + seed + Pi / 2) * .8f + y * .6f) : y;
            float radius = j ? .91f : 1.29f;
            Vec3 last = hub + axis * radius;
            for (int i = 1; i <= 16; ++i) {
                float a = i * Pi / 8;
                auto q = hub + (axis * std::cos(a) + tilt * std::sin(a)) * radius;
                cone(last, q, .076f, .076f, j ? Ivory : Gold, .86f, 4);
                if (i % 4 == 0) ball(q, .14f, j ? Aqua : 0xff60a3, .88f);
                last = q;
            }
        }
    }
    void habitat(int world, int rank) const
    {
        auto roll = random01(seed + 751);
        bool town = roll < .14f + .065f * rank;
        bool center = roll < .05f + .03f * rank;
        switch (world) {
        case 0:
            if (center)
                windmill();
            else if (town)
                house(false);
            else
                blossom(roll < .81f);
            break;
        case 1:
            if (town)
                hive();
            else if (roll < .61f)
                mesa();
            else
                cactus();
            break;
        case 2:
            if (town)
                house(true);
            else if (roll < .82f)
                pine();
            else
                spires(Aqua);
            break;
        case 3:
            if (town)
                shell();
            else if (roll < .82f)
                reef();
            else
                spires(0xff63ee);
            break;
        case 4:
            if (town)
                fortress();
            else if (roll < .75f)
                basalt();
            else
                spires(0xff6317);
            break;
        case 5:
            if (town)
                temple();
            else if (roll < .85f)
                mushroom();
            else
                spires(0x836eff);
            break;
        case 6:
            if (roll < .49f + .04f * rank)
                pyramid(center || roll > .46f);
            else
                palm();
            break;
        case 7:
            if (roll < .48f)
                willow();
            else if (roll < .87f + .03f * rank)
                glowcap();
            else
                spires(0x41ffdd);
            break;
        case 8:
            escapement(roll < .35f + .08f * rank);
            break;
        case 9:
            if (roll < .39f)
                balloon();
            else
                skyIsle();
            break;
        case 10:
            if (roll < .78f + .05f * rank)
                conductor(roll < .44f);
            else
                spires(0x2fddff);
            break;
        case 11:
            if (roll < .24f + .06f * rank)
                orrery();
            else if (roll < .81f)
                flower();
            else
                blossom(true);
            break;
        }
    }
};

void decoration(
    Raster& r, Vec3 n, Vec3 tx, Vec3 tz, float t, const Site& s, const Paint& ink, int world, int rank)
{
    auto anchor = n * size;
    float wave = std::sin(s.seed + 2.1f * t);
    if (s.water < .135f) {
        auto tint = world == 4 ? 0xffeb54 : 0xd1fcff;
        auto center = anchor + n * .016f;
        if (world == 7 && s.seed % 3 == 0) {
            // Notched lily pads shelter small pools of light.
            auto last = center + tx * .38f;
            for (int i = 1; i < 8; ++i) {
                auto next = center + (tx * std::cos(i * Pi / 4) + tz * std::sin(i * Pi / 4)) * .38f;
                r.face(center, last, next, 0x58dfa7, .68f);
                last = next;
            }
            r.sparkle(center + n * .15f, 0xffce77, .38f, 155, true);
            return;
        }
        r.face(center - tx * .25f, center + tz * .047f, center + tx * (.27f + .123f * wave), tint, .92f);
        if (s.seed % 4 == 0) r.sparkle(center, tint, .35f, 110 + int(95 * wave), true);
        return;
    }
    if (s.water < .23f) return;
    if (s.water > .325f && s.water < .39f && world != 3) {
        Vec3 q = anchor + n * .022f;
        Color tint = mix(ink.bank, Ivory, .43f);
        r.face(q - tx * .086f, q + tz * .127f, q + tx * .11f, tint, .72f);
        return;
    }
    Vec3 top = anchor + n * (.22f + .075f * std::sin(s.seed * 5.f)) + tx * (wave * .05f);
    Color stalk = mix(ink.shade, ink.grass, .29f);
    for (int sign : { -1, 1 })
        r.face(anchor, anchor + tx * (sign * .16f), top + tx * (sign * .28f), stalk, .36f);
    if (s.seed % 5 <= rank) {
        Color flower = s.seed % 2 ? ink.petal : Ivory;
        r.face(top - tx * .106f, top + tx * .11f, top + n * .12f, flower, .92f);
        r.face(top - tz * .092f, top + tz * .11f, top - n * .092f, flower, .88f);
        if ((world >= 3 || rank == 3) && s.seed % 9 == 0)
            r.sparkle(top + n * (.64f + wave * .4f), ink.petal, .29f, 111 + int(wave * 88), true);
    }
}
} // namespace

void drawPlanet(
    Raster& r, int world, Vec3 axisX, Vec3 axisY, Vec3 axisZ, float t, int restored, bool showcase)
{
    world = std::clamp(world, 0, int(paints.size()) - 1);
    static const std::array<Atlas, paints.size()> atlas { Atlas(0), Atlas(1), Atlas(2), Atlas(3), Atlas(4),
        Atlas(5), Atlas(6), Atlas(7), Atlas(8), Atlas(9), Atlas(10), Atlas(11) };
    const auto& land = atlas[world];
    auto ink = paints[world];
    Frame frame { axisX, axisY, axisZ };
    auto eye = Vec3 { dot(axisX, r.eye), dot(axisY, r.eye), dot(axisZ, r.eye) };
    for (const auto& tile : land.tiles) {
        // Cull only fully hidden triangles to keep the horizon continuous.
        if (dot(eye, tile.a) < 141 && dot(eye, tile.b) < 141 && dot(eye, tile.c) < 141) continue;
        r.face(frame.rotate(tile.a), frame.rotate(tile.b), frame.rotate(tile.c), tile.color, tile.glow);
    }
    int rank = std::clamp(restored, 0, 3);
    for (auto& site : land.sites) {
        bool tiny = site.seed >= 114;
        float facing = dot(site.n, eye);
        if (facing < (tiny ? 10 : -13)) continue;
        Vec3 n = frame.rotate(site.n), base = n * size;
        if (!r.visible(base, tiny ? .7f : 6.f)) continue;
        auto tx = normalized(cross(axisY, n));
        auto tz = cross(tx, n);
        if (tiny) {
            if (world >= SectorSize && !showcase && n.y > .978f) continue;
            decoration(r, n, tx, tz, t, site, ink, world, rank);
            continue;
        }
        if (site.water < .245f) continue;
        float factor = .75f + .33f * random01(site.seed + 682);
        if (showcase && world >= SectorSize) {
            // Keep the tallest lightning rods in frame at atlas zoom.
            factor *= .81f + .19f * clamp01((length(eye) - 40) * .14f);
        } else if (!showcase) {
            // Shrink scenery in the flight path without sudden popping.
            float fade = clamp01((distance(Up, n) - .18f) * 2.57f);
            factor *= fade * fade * (3 - 2 * fade);
            if (world >= SectorSize) factor *= .76f;
            if (factor < .04f) continue;
        }
        // The footprint hugs the globe so the soft contact shadow never
        // projects past the limb. Each building and tree has its own garden.
        if (facing > 10) {
            Vec3 center = base + n * .021f;
            auto last = center;
            for (int i = 0; i <= 9; ++i) {
                Vec3 side = tx * std::cos(i * 2 * Pi / 9) + tz * std::sin(i * 2 * Pi / 9);
                Vec3 next = normalized(base + side * (1.11f * factor)) * 12.019f;
                if (i) r.face(center, last, next, mix(ink.shade, ink.grass, .37f), .28f);
                last = next;
            }
        }
        auto model = Model { r, base, tx * factor, n * factor, tz * factor, factor, t, site.seed,
            showcase || facing > 12 };
        model.habitat(world, rank);
        if (model.detail && facing > 7) {
            for (int k = 0; k < 2; ++k) {
                float a = site.seed * 3.59f + .44f * k;
                auto side = tx * std::sin(a) + tz * std::cos(a);
                auto q = normalized(base + side * factor * 1.23f) * 12.08f;
                auto color = world == 0 ? 0x4cb459 : world == 2 ? 0xc6fcff : ink.shade;
                model.cone(q - n * .14f, q + n * (.197f * factor), .32f, .228f, color, .27f, 6);
                model.cone(q + n * (.18f * factor), q + n * (.38f * factor), .239f, .08f,
                    mix(color, ink.hill, .67f), .33f, 6);
                if (rank >= 2) model.ball(q + n * (.39f * factor), .088f, ink.petal, .91f);
            }
        }
    }
}
} // namespace snakecraft::wild
