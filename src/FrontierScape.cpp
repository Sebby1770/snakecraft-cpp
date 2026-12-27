#include "FrontierScape.hpp"

#include <vector>

namespace snakecraft::wild {
namespace {
struct Palette {
    Color dark, light, sand, shore, bark, shade, leaf, bud;
};

constexpr Palette plants[] {
    { 0x187456, 0xb6df48, 0xffd381, 0x15ecd2, 0x663535, 0x046151, 0x89d837, 0xff5979 },
    { 0xc45937, 0xffbc4e, 0xffe098, 0x1ee3ac, 0x246754, 0x1f8361, 0xa2da5e, 0xf74765 },
    { 0x568bc5, 0xf2feff, 0xadf7ff, 0x65ecff, 0x543046, 0x1d507d, 0x8fe4fd, 0xfefbff },
    { 0x241d36, 0x994132, 0xfc8756, 0x5ad9cb, 0x231e37, 0x431834, 0x973640, 0xff7824 },
    { 0x143f53, 0x46b87a, 0x84c584, 0x21eada, 0x773841, 0x106153, 0x8adb53, 0xff93e4 },
    { 0x3a2569, 0xa05db6, 0xeca0ca, 0x64f9ec, 0xd49ecb, 0x441992, 0xa043ea, 0x84ffff },
    { 0x17a486, 0xc0ed50, 0xffe4a3, 0x36fff3, 0xa45a3b, 0x046867, 0x6cdc61, 0xff6d47 },
    { 0x945032, 0xf8bc51, 0xffde95, 0x49eadc, 0x783935, 0x92243a, 0xff8f26, 0xffec3b },
    { 0x366153, 0xb7d355, 0xfacc8c, 0x84ffed, 0x70344a, 0xa8286e, 0xff80af, 0xffefcf },
    { 0x073741, 0x409e84, 0x8bc488, 0x4bffe5, 0x332246, 0x0d5358, 0x49b987, 0xa0ffb5 },
    { 0x2e3977, 0x8c8cde, 0xffb5ca, 0x4cf8f3, 0x34255c, 0x422a88, 0x775aeb, 0xb6faff },
    { 0x8a7230, 0xf6cd4e, 0xffeb9d, 0x7de4cc, 0x652339, 0x495529, 0xabc442, 0xff9e20 },
};
static_assert(std::size(plants) == FrontierNames.size());

float ease(float a, float b, float x)
{
    x = clamp01((x - a) / (b - a));
    return x * x * (3 - 2 * x);
}
int repeat(int n, int period)
{
    int rem = n % period;
    return rem < 0 ? rem + period : rem;
}

// Streams are seeded per lattice cell. Changing the level of detail of one
// plant has no effect on its neighbours or on the other side of a seam.
struct Seed {
    unsigned state;
    Seed(int i, int j, int step)
    {
        state = unsigned(repeat(i, int(FrontierWidth) / step)) * 0x65671acfU
            ^ unsigned(repeat(j, int(FrontierDepth) / step)) * 0xaf2e952dU;
        state = (state ^ (state >> 16)) * 0x7feb352dU;
        state = (state ^ (state >> 15)) * 0x846ca68bU;
        state ^= state >> 16;
    }
    float next()
    {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / 16777216.f;
    }
    float signedUnit() { return 2 * next() - 1; }
};

template <int Step, int R, class Visitor> void neighbourhood(Vec3 origin, Visitor visit)
{
    static_assert(int(FrontierWidth) % Step == 0 && int(FrontierDepth) % Step == 0);
    const int x = int(std::floor(origin.x / Step)), z = int(std::floor(origin.z / Step));
    for (int j = z - R; j <= z + R; ++j)
        for (int i = x - R; i <= x + R; ++i) {
            Seed seed(i, j, Step);
            Vec3 base { (i + .09f + .82f * seed.next()) * Step, 0, (j + .09f + .82f * seed.next()) * Step };
            visit(base, seed);
        }
}

Color pigment(const FrontierSite& h, int biome)
{
    const auto& p = plants[biome];
    if (h.bed < 0) return mix(p.shore, biome == 9 ? 0x071f47 : 0x0353a2, ease(0, 5, -h.bed));
    float hue = clamp01(h.hue);
    auto color = mix(p.dark, p.light, hue);
    color = mix(p.sand, color, ease(.21f, 1.47f, h.bed));
    if (h.bed > 32) {
        float height = h.bed + 23 * (h.hue - .5f);
        bool warm = biome == 1 || biome == 3 || biome == 11;
        auto stone = warm ? mix(0x713248, 0xaf5733, hue) : mix(0x363560, 0x8285a7, hue);
        color = mix(color, stone, ease(36, 59, height));
        color = mix(color, warm ? 0xffb350 : 0xf4fdff, ease(63, 82, height));
    }
    return color;
}

Color ground(const FrontierSite& h, Vec3 p)
{
    Vec3 across { };
    auto offset = [](float axis) {
        float local = axis - 1000 * std::floor(axis / 1000);
        return local < 72 ? local - 72 : std::max(0.f, local - 928);
    };
    across.x = offset(p.x);
    across.z = offset(p.z);
    auto color = pigment(h, h.biome);
    if (!across.x && !across.z) return color;
    float dx = across.x > 0 ? 120.f : -120.f, dz = across.z > 0 ? 120.f : -120.f;
    float u = .5f * ease(0, 72, std::abs(across.x)), v = .5f * ease(0, 72, std::abs(across.z));
    auto shifted = [&](float x, float z) { return pigment(h, frontierBiome({ p.x + x, 0, p.z + z })); };
    if (u) color = mix(color, shifted(dx, 0), u);
    if (v) color = mix(color, mix(shifted(0, dz), shifted(dx, dz), u), v);
    return color;
}

// The fixed texture of each terrain sample is cached on sliding grids.
// Recompute only light and reflections as the camera and sun move.
struct Sample {
    int x = 0, z = 0;
    float bed = 0;
    Color tint = 0;
};
struct Vertex {
    Vec3 p;
    Color color;
    float bed;
};
Color water(const Raster& r, Vec3 p, const Sample& tile, float t)
{
    float d = distance(r.eye, p);
    if (d > 195) return tile.tint;
    float x = p.x - 100 * std::floor(p.x / 100), z = p.z - 100 * std::floor(p.z / 100);
    constexpr float k = 2 * Pi / 100;
    float ripple = .52f * std::sin(k * (6 * x + 14 * z) + t)
        + .32f * std::cos(k * (11 * x - 22 * z) - 1.58f * t)
        + .16f * std::sin(k * (7 * x + 37 * z) - 2.73f * t);
    Vec3 ray = normalized(p - r.eye);
    float facing = clamp01(1 + ray.y + .19f * ripple);
    float sun = ease(.91f, 1, ray.x * .356f - ray.z * .932f - ray.y * .15f + ripple * .084f);
    float foam = ease(-1.06f, -.04f, tile.bed + .18f * ripple);
    auto blue = mix(tile.tint, 0x042975, clamp01(-ripple * .44f));
    blue = mix(blue, r.horizon, .55f * facing * facing);
    blue = mix(blue, 0x9efffa, clamp01(.6f * foam + ripple * .31f));
    blue = mix(blue, mix(0xfff3c9, 0xc4ecff, r.darkness), .92f * sun);
    return mix(blue, tile.tint, ease(116, 195, d));
}

void floorMesh(Raster& r, float t)
{
    constexpr int radius = 16, side = radius * 2 + 1, levels = 7;
    static thread_local std::vector<Sample> samples(side * side * levels);
    int lastX = 0, lastZ = 0;
    for (int level = 0; level < levels; ++level) {
        int step = 1 << level;
        int x = int(std::floor(r.eye.x / (step * 2))) * 2;
        int z = int(std::floor(r.eye.z / (step * 2))) * 2;
        auto fetch = [&](int i, int j) {
            int u = x + i, v = z + j;
            auto& a = samples[(level * side + repeat(v, side)) * side + repeat(u, side)];
            Vec3 p { float(u * step), 0, float(v * step) };
            if (!a.tint || a.x != u || a.z != v) {
                auto h = frontierSite(p.x, p.z);
                a = { u, v, h.bed, ground(h, p) };
            }
            p.y = std::max(0.f, a.bed);
            Color color = a.tint;
            if (a.bed < 0)
                color = water(r, p, a, t);
            else {
                constexpr float k = 2 * Pi / 1000;
                float cloud = std::cos(k * (3 * p.x + 7 * p.z) - .17f * t)
                    + .61f * std::sin(k * (5 * p.x - 8 * p.z) + .14f * t);
                color = mix(color, 0x163456, .15f * ease(-.6f, .96f, cloud));
            }
            return Vertex { p, color, a.bed };
        };
        std::array<Vertex, side> upper { }, row { };
        auto triangle = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
            bool water = a.bed < 0 || b.bed < 0 || c.bed < 0;
            if (water || level < 2)
                r.tintedFace(a.p, b.p, c.p, a.color, b.color, c.color, water ? .5f : .18f);
            else
                r.face(a.p, b.p, c.p, mix(mix(a.color, b.color, .5f), c.color, 1.f / 3), .21f);
        };
        for (int j = -radius; j <= radius; ++j) {
            for (int i = -radius; i <= radius; ++i) {
                auto& v = row[i + radius];
                v = fetch(i, j);
                // Each ring snaps to the parent lattice. Stitch alternating
                // outer vertices to its edge for crack-free altitude changes.
                bool uEdge = (i % 2) && std::abs(j) == radius;
                bool vEdge = (j % 2) && std::abs(i) == radius;
                if (uEdge || vEdge) {
                    auto& a = uEdge ? row[i + radius - 1] : upper[i + radius];
                    auto b = fetch(i + int(uEdge), j + int(vEdge));
                    v.p.y = (a.p.y + b.p.y) * .5f;
                    v.color = mix(a.color, b.color, .5f);
                }
                if (i == -radius || j == -radius) continue;
                if (level && std::abs((x + i) * 2 - lastX - 1) < radius
                    && std::abs((z + j) * 2 - lastZ - 1) < radius)
                    continue;
                auto& a = upper[i + radius - 1];
                auto& b = upper[i + radius];
                auto& c = row[i + radius - 1];
                Vec3 center = (a.p + b.p + c.p + v.p) * .25f;
                float extent = std::max({ std::abs(a.p.y - center.y), std::abs(b.p.y - center.y),
                    std::abs(c.p.y - center.y), std::abs(v.p.y - center.y) });
                if (!r.visible(center, .75f * step + extent)) continue;
                if (std::abs(a.p.y - v.p.y) < std::abs(b.p.y - c.p.y)) {
                    triangle(a, b, v);
                    triangle(a, v, c);
                } else {
                    triangle(a, b, c);
                    triangle(b, v, c);
                }
            }
            std::swap(upper, row);
        }
        lastX = x;
        lastZ = z;
    }
}
// A palette and silhouette for every habitat. Nearby plants use the same
// dimensions as distant ones but gain branches, split fronds and roots.
struct Tree {
    Raster& r;
    Vec3 p;
    float h, angle, wind;
    int kind;
    bool close, middle;
    const Palette& c = plants[kind];
    Color green = mix(c.shade, c.leaf, .49f + .24f * std::sin(angle * 8));
    Vec3 tip = p + (Up + forward(angle) * .123f) * h;

    void trunk(float width, float top)
    {
        auto a = p - Up * (h * .135f + .32f);
        auto b = tip - Up * (.17f * h);
        if (!middle) {
            r.pole(a, tip, width * h, top * h, c.bark, 3, .09f);
            return;
        }
        auto kink = p + (b - p) * .47f - right(angle) * (.053f * h);
        r.pole(a, kink, width * h * 1.31f, width * h * .76f, c.bark, 6);
        r.pole(kink, tip, width * h * .76f, top * h, mix(c.bark, c.sand, .13f), 5);
        if (close || kind == 4)
            for (int k = 0; k < 5; ++k) {
                auto arm = forward(angle + 1.257f * k) * h;
                auto root = p + arm * (.135f + (k % 2) * .1f) - Up * (.05f * h);
                r.pole(kink, root, width * h * .51f, .042f * h, c.bark, 4);
            }
    }

    void palm()
    {
        trunk(.056f, .036f);
        auto leaf = [&](float a, float span, float slope, Color green, int sections) {
            Vec3 along = forward(a), across = right(a);
            auto center = [&](float u) {
                float lift = u * (slope + .46f * (1 - u) + wind * u * .11f);
                return tip + (along * (span * u) + Up * lift) * h;
            };
            auto mid = tip;
            Vec3 left = mid, edge = mid;
            for (int j = 1; j <= sections; ++j) {
                float u = float(j) / sections;
                float width = (.094f * h) * 4 * u * (1 - u);
                auto next = center(u);
                auto l = next - (across + Up * .52f) * width;
                auto q = next + (across - Up * .41f) * width;
                r.face(mid, next, l, green, .23f);
                r.face(mid, q, next, mix(green, c.leaf, .48f), .21f);
                if (j > 1) {
                    auto serration = close ? along * (h * .045f) : Vec3 { };
                    r.face(left, mid, l + serration, mix(green, c.shade, .24f));
                    r.face(mid, edge, q + serration, green);
                }
                mid = next;
                left = l;
                edge = q;
            }
        };
        int count = middle ? 9 : 6;
        for (int j = 0; j < count; ++j) {
            float a = angle + 2 * Pi * j / count;
            float lift = j % 2 ? -.22f : .045f;
            leaf(a, .47f + .1f * std::cos(4 * a), lift, j % 2 ? green : c.leaf, close ? 5 : 2);
        }
        if (middle) {
            for (int j = 0; j < 4; ++j) {
                auto a = angle + j * 1.57f;
                leaf(a, .25f, .19f, mix(c.leaf, c.sand, .13f), 3);
                auto fruit = tip + (forward(a) * .065f - Up * .083f) * h;
                r.orb(fruit, Vec3 { .05f, .064f, .05f } * h, mix(c.bark, c.sand, .18f), 5, 3);
            }
        }
    }

    void canopy()
    {
        trunk(.082f, .031f);
        bool broad = kind == 11 || kind == 4;
        float width = broad ? .57f : .44f;
        float depth = broad ? .169f : .258f;
        auto crown = [&](Vec3 at, float radius, Color dye) {
            auto size = Vec3 { width, depth, width } * (radius * h);
            r.orb(at, size, dye, close ? 7 : 5, close ? 4 : 3, .14f, angle);
        };
        if (!middle) {
            auto top = tip + Up * (h * depth) + right(angle) * (.11f * h);
            r.pole(tip - Up * (h * depth), tip, width * h * .69f, width * h * 1.21f, green, 5);
            r.pole(tip, top, width * h * 1.21f, width * h * .67f, mix(green, c.leaf, .73f), 5);
            return;
        }
        auto heart = tip - Up * (h * .18f);
        crown(heart, 1.05f, mix(c.shade, green, .52f));
        int count = close ? 6 : 4;
        for (int j = 0; j < count; ++j) {
            float a = angle + j * 2 * Pi / count;
            float scale = (.69f + .13f * std::sin(3 * a));
            auto arm = forward(a) * width * h;
            auto top = tip + arm * .81f - Up * (h * (.14f + .086f * std::cos(4 * a + 1)));
            r.pole(heart - Up * (h * .36f), top, h * .044f, h * .019f, c.bark, 4);
            crown(top, scale, j % 2 ? green : mix(green, c.leaf, .5f));
            if (close && kind == 9) {
                for (int i = 0; i < 7; ++i) {
                    auto leaf = top + forward(a + i * .89f) * (.17f * h);
                    auto down = leaf - (Up * (.28f + .15f * std::sin(a + i)) + right(a) * (.047f * wind)) * h;
                    r.pole(leaf, down, .019f * h, .009f * h, green, 3);
                    if (i % 2) r.sparkle(down, c.bud, .032f * h, 166);
                }
            }
            if (close && kind == 0) {
                auto l = top + arm * .33f;
                r.pole(l, l - (Up - right(a) * (.13f * wind)) * (h * .41f), .007f * h, .004f * h, c.shade, 3);
            }
        }
        crown(tip + right(angle) * (.027f * wind * h), .98f, mix(c.leaf, c.bud, kind == 8 ? .49f : .065f));
    }

    void pine()
    {
        trunk(.058f, .019f);
        for (int j = 0; j < (middle ? 4 : 2); ++j) {
            float u = middle ? j * .2f : j * .44f;
            float span = (.32f - .22f * u) * h;
            auto q = tip - Up * (h * (.73f - u));
            float dy = middle ? .4f : .58f;
            r.pole(q, q + Up * (dy * h), span, .005f * h, green, 6);
            auto snow = q + Up * (.084f * h);
            r.pole(snow, snow + Up * (dy * h), .94f * span, 0, j == 3 ? c.bud : c.leaf, 6, .25f);
        }
    }

    void rock()
    {
        bool quartz = kind == 10;
        for (int j = 0; j < (middle ? 5 : 2); ++j) {
            auto dir = forward(angle + j * 1.257f);
            auto root = p + (dir * (j == 0 ? 0.f : .17f) - Up * .13f) * h;
            auto top = root
                + (Up * (j == 0 ? 1.f : .36f + .18f * std::sin(angle + j)) + dir * (j == 0 ? .14f : .21f))
                    * h;
            auto stone = j % 2 ? green : c.shade;
            float width = h * (j == 0 ? .174f : .1f);
            r.pole(root, top, width, width * .63f, stone, 5, .08f);
            auto point = top + (Up + dir * .33f) * (width * 1.35f);
            r.pole(top, point, width * .64f, 0, c.bud, 5, .63f);
            if (middle) {
                for (int k = 0; k < 3; ++k) {
                    auto side = right(angle + k * 2.09f);
                    r.pole(root + side * width, top + side * (width * .63f), width * .046f, width * .1f,
                        c.bud, 3, .9f);
                }
                r.sparkle(top, c.bud, width * .89f, 120, quartz && j == 0);
            }
        }
    }

    void cactus()
    {
        r.pole(p - Up * .28f, tip, .088f * h, .071f * h, green, 5);
        if (!middle) return;
        r.orb(tip, Vec3 { .071f, .093f, .071f } * h, c.leaf, 6, 4);
        for (int i : { -1, 1 }) {
            auto root = p + (tip - p) * (.45f + i * .095f);
            auto elbow = root + right(angle) * (.21f * i * h) + Up * (h * .06f);
            auto wrist = elbow + Up * (h * .26f);
            r.pole(root, elbow, .057f * h, .053f * h, green, 5);
            r.pole(elbow, wrist, .054f * h, .047f * h, c.leaf, 5);
            r.orb(wrist, Vec3 { .054f, .079f, .054f } * h, c.bud, 5, 3, .4f);
        }
    }

    void fungus()
    {
        trunk(.093f, .052f);
        Vec3 skirt = tip - Up * (h * .098f);
        r.pole(skirt, tip, .37f * h, .48f * h, c.bud, 9, .62f);
        r.pole(tip, tip + Up * (.18f * h), .48f * h, .33f * h, c.shade, 9);
        r.pole(tip + Up * (.18f * h), tip + Up * (.24f * h), .33f * h, 0, green, 9, .44f);
        if (middle) {
            for (int j = 0; j < 9; ++j) {
                float a = angle + j * 2 * Pi / 9;
                auto cap = tip + forward(a) * (.395f * h) + Up * (.09f * h);
                r.orb(cap, Vec3 { .04f, .054f, .042f } * h, c.bud, 4, 3, .78f);
                auto spore = tip + right(a) * (.33f * h) - Up * ((.15f + .22f * std::sin(a * 4 + wind)) * h);
                r.sparkle(spore, c.bud, .065f * h, 177);
            }
        }
    }
};

float clearance(const Raster& r, Vec3 observer, Vec3 base, float height)
{
    auto axis = observer - r.eye;
    auto flat = Vec3 { axis.x, 0, axis.z };
    float u = clamp01(dot(base - r.eye, flat) / std::max(.01f, dot(flat, flat)));
    auto offset = r.eye + axis * u - base;
    float gap = std::max({ -offset.y, offset.y - height * 1.42f,
        std::sqrt(offset.x * offset.x + offset.z * offset.z) - height * .65f });
    return ease(.53f, 4.f, gap);
}

void forest(Raster& r, Vec3 observer, float t)
{
    neighbourhood<12, 21>(r.eye, [&](Vec3 p, Seed seed) {
        float roll = seed.next();
        if (roll < .135f) return;
        auto terrain = frontierSite(p.x, p.z);
        if (terrain.bed < .41f || terrain.radius < 26.5f) return;
        int kind = terrain.biome;
        p.y = terrain.bed;
        auto d = distance(r.eye, p);
        if (d > 246 || !r.visible(p + Up * 7, 17)) return;
        float h = 4.6f + 9.9f * seed.next();
        if (kind == 1) h *= .41f;
        if (kind == 3 || kind == 10) h *= .71f;
        if (kind == 11 && roll < .67f) return;
        if (terrain.bed > 51 && kind != 2 && kind != 10 && kind != 3) return;
        if (roll > .89f) h *= 1.45f;
        h *= (1 - ease(171, 246, d)) * clearance(r, observer, p, h);
        if (h < .31f) return;
        // Keep a view over the spring from the village approach.
        auto x = p.x - 500 - 1000 * std::floor(p.x / 1000);
        auto z = p.z - 500 - 1000 * std::floor(p.z / 1000);
        if (std::abs(x) < 14 && z >= -69 && z < 0) return;
        if (d > 103 + 2 * h && kind != 2) {
            auto g = plants[kind];
            float span = h * (kind == 1 ? .13f : kind == 3 || kind == 10 ? .19f : .54f);
            auto top = p + Up * h;
            r.pole(p - Up * (h * .22f), top, h * .076f, h * .04f, g.bark, 3);
            Color dye = mix(g.shade, g.leaf, .28f + .56f * seed.next());
            r.pole(top - Up * (h * .39f), top, span * .33f, span, dye, 4);
            auto cap = top + Up * (h * .24f) + forward(roll * 2 * Pi) * (.11f * h);
            r.pole(top, cap, span, span * .54f, mix(dye, g.leaf, .42f), 4);
            return;
        }
        float angle = 2 * Pi * seed.next();
        Tree tree { r, p, h, angle, .55f * std::sin(1.45f * t + angle), kind, d < 34 + 1.23f * h,
            d < 59 + 2 * h };
        if (kind == 1)
            tree.cactus();
        else if (kind == 2)
            tree.pine();
        else if (kind == 3 || kind == 10)
            tree.rock();
        else if (kind == 5)
            tree.fungus();
        else if (kind == 6 || (kind == 0 && roll < .52f))
            tree.palm();
        else
            tree.canopy();
    });
}

void flower(Raster& r, Vec3 bud, float radius, float a, Color petal)
{
    auto tip = bud + Up * (radius * .36f);
    for (int j = 0; j < 5; ++j) {
        auto direction = a + 1.25664f * j;
        auto center = bud + forward(direction) * radius + Up * (radius * (j % 2 ? .68f : .91f));
        auto span = right(direction) * radius * .52f;
        auto inner = bud + forward(direction) * radius * .36f + Up * (radius * .42f);
        r.tintedFace(bud, center - span, center + span, 0xffc730, petal, petal, .48f);
        r.face(tip, inner - span * .47f, inner + span * .47f, 0xffd645, .71f);
    }
}

void rosette(Raster& r, Vec3 p, float size, float angle, Color dark, Color light, float wind)
{
    for (int j = 0; j < 7; ++j) {
        float a = angle + 2.4f * j;
        float length = size * (.85f + j * .046f);
        auto side = right(a) * (.17f * length);
        auto bend = forward(a) + Vec3 { wind * .12f, 0, 0 };
        auto knee = p + (bend * .48f + Up * (.97f - .07f * j)) * length;
        auto tip = p + (bend * (.69f + .079f * j) + Up * (1.42f - .17f * j)) * length;
        auto root = p - Up * .064f;
        auto edge = knee - Up * (.13f * size);
        auto mid = mix(dark, light, .36f);
        auto hue = mix(dark, light, .56f + .26f * std::sin(a));
        r.tintedFace(root, edge + side, knee, dark, mid, hue, .08f);
        r.tintedFace(root, knee, edge - side, dark, hue, mid, .08f);
        r.tintedFace(knee, edge + side, tip, hue, mid, light, .15f);
        r.tintedFace(knee, tip, edge - side, hue, light, light, .15f);
    }
}

void pond(Raster& r, Vec3 p, Color bud, float scale, float phase, float t, bool lotus, float depth)
{
    auto ripple = [&](float a, float radius, Color color) {
        auto edge = p + forward(a) * radius;
        for (int i = 1; i <= 7; ++i) {
            auto tip = p + forward(a + i * .15f) * radius;
            r.face(edge, tip, p + (tip - p) * .949f, color, .84f);
            edge = tip;
        }
    };
    p.y = .045f + .027f * std::sin(t * 2 + phase);
    if (lotus && depth < 2.95f) {
        auto span = .59f * scale;
        for (int i = 0; i < 10; ++i) {
            auto a = phase + i * .53f;
            auto left = p + forward(a) * span;
            auto right = p + forward(a + .53f) * span;
            r.tintedFace(p + Up * .04f, left, right, 0x168260, 0x8bdb57, 0x8bdb57, .21f);
        }
        if (phase > 3.15f) {
            flower(r, p + Up * .035f, span * .61f, phase, bud);
            flower(r, p + Up * (span * .21f), span * .41f, phase + .65f, 0xfff9aa);
        }
        if (depth > .75f) ripple(phase + t * .18f, span * 1.31f, 0x9cffe9);
    } else if (depth > 1.12f) {
        auto crest = std::sin(t * 1.41f + phase);
        auto size = scale * (1.37f + .26f * crest);
        auto hue = mix(0x13bcda, 0xf1fff2, .52f + .45f * crest);
        ripple(phase + t * .15f, size, hue);
        ripple(phase + Pi + t * .15f, size * .76f, hue);
        if (crest > .8f)
            r.sparkle(p + forward(phase) * size, 0xf1fff4, .18f * scale, int(806 * (crest - .8f)), true);
    }
}

// Wind acts on individual blades. Food and resources sit above this layer,
// and the shortest grasses grow along the routes through each clearing.
void understory(Raster& r, Vec3 observer, float t)
{
    neighbourhood<2, 23>(r.eye, [&](Vec3 p, Seed seed) {
        float roll = seed.next();
        if (roll < .13f) return;
        auto land = frontierSite(p.x, p.z);
        p.y = std::max(0.f, land.bed);
        float d = distance(r.eye, p);
        if (d > 46 || !r.visible(p + Up * .29f, 1.7f)) return;
        float fade = 1 - ease(29, 46, d);
        if (fade < .08f) return;
        auto angle = seed.next() * 2 * Pi;
        auto k = land.biome;
        auto& g = plants[k];
        if (land.bed < 0) {
            bool lily = k == 4 || k == 9 || k == 0 || k == 8;
            if (roll > .34f)
                pond(r, p, g.bud, fade * (.52f + .53f * seed.next()), angle, t, lily && roll > .62f,
                    -land.bed);
            return;
        }
        float coarse = seed.next();
        bool cold = k == 2 || k == 10, dry = k == 1 || k == 3;
        float x = p.x - 1000 * std::floor(p.x / 1000), z = p.z - 1000 * std::floor(p.z / 1000);
        float wind = std::sin((2 * Pi / 1000) * (60 * x + 27 * z) + t * 2.63f);
        float rise = .66f + .75f * land.hue;
        float margin = clearance(r, observer, p, .33f);
        float size = std::max(.065f, rise * fade) * (.21f + .27f * coarse);
        bool bank = land.bed < 1.33f;
        if (land.radius < 26) {
            size *= .79f;
            if (std::abs(x - 500) < 2.5f) size *= .63f;
        }
        if (bank) size *= 1.9f;
        if (roll > .934f || (cold || dry || land.bed > 54)) {
            if (roll > .68f) {
                Color stone = mix(g.dark, g.light, .19f + .38f * coarse);
                if (k == 3) stone = 0x322044;
                auto width = std::max(.052f, (.14f + coarse * .31f) * fade);
                r.orb(p, Vec3 { 1.25f, .37f, .78f } * width, stone, 5, 3, .19f, angle);
                if (roll > .91f && k == 3) r.sparkle(p + Up * .094f, 0xff6919, .21f, 138);
            }
            if (roll < .86f) return;
        }
        auto leaf = mix(g.shade, g.leaf, clamp01(.46f + land.hue * .28f + .18f * coarse));
        auto grass = mix(g.light, g.leaf, .5f);
        if (k == 7 || k == 8 || k == 5) {
            leaf = mix(g.dark, g.light, .38f);
            grass = g.light;
        }
        if ((roll > .846f || roll < .21f) && margin > .1f && d < 34) {
            float s = std::max(.15f, size) * (.59f + coarse) * margin * (1 - ease(27, 34, d));
            if (k != 2) s *= 1.43f;
            rosette(r, p, s, angle, g.shade, grass, wind);
        }
        auto base = p - Up * (.015f + .005f * d);
        int count = 4 + int(coarse * 4);
        bool bloom = roll > .721f && roll < .846f && d < 29;
        for (int i = 0; i < count; ++i) {
            float a = angle + 2.4f * i;
            float h = size * (.65f + .86f * seed.next());
            auto root = base + forward(a) * (.13f + seed.next() * .47f);
            auto side = right(a) * (.048f + .11f * h);
            auto blade = forward(a) * .63f + Up + Vec3 { .33f * wind, 0, 0 };
            auto end = root + blade * (h + .035f + .005f * d);
            auto hue = i % 2 ? leaf : grass;
            r.tintedFace(root + side, root - side, end, g.dark, leaf, hue, .31f);
            if (bloom && i < 3) {
                auto color = i % 2 || k == 7 ? g.bud : 0xfffbb9;
                auto flowerhead = end + Up * (h * .72f);
                r.face(root, root + side, flowerhead, leaf);
                auto radius = (.104f + .09f * coarse) * fade;
                if (i == 0 || d < 14)
                    flower(r, flowerhead, radius, a, color);
                else
                    r.orb(flowerhead, Vec3 { radius, radius * .76f, radius }, color, 4, 2, .57f);
                if (i == 0 && r.darkness > .28f)
                    r.sparkle(flowerhead + Up * .061f, g.bud, .36f, int(r.darkness * 155), true);
            }
        }
    });
}

// The hatching grove's waterfall feeds the first spring. The water follows
// parabolic arcs and the foam expands from their footprints on the pool.
void springFalls(Raster& r, Vec3 anchor, float t, float scale)
{
    constexpr Vec3 east { 1, 0, 0 }, south { 0, 0, 1 };
    constexpr Color jade = 0x02685a, fern = 0x78ca2c, shimmer = 0x80fff0;
    auto local = [&](float x, float y, float z) { return anchor + Vec3 { x, y, z } * scale; };
    for (int j = -7; j <= 7; ++j) {
        float x = j * 2.4f;
        float span = 2.9f + .65f * std::cos(2.12f * j);
        float height = (1 - .056f * std::abs(x)) * (13 + 3.1f * std::sin(2.06f * j));
        auto foot = local(x, -3, -.27f * std::abs(x) + 1.6f * std::sin(1.4f * j));
        auto crown = local(x, height, -.15f * std::abs(x) - 1.34f * std::cos(1.3f * j));
        auto stone = mix(0x1a2545, 0x536378, .51f + .38f * std::cos(1.44f * j));
        r.pole(foot, crown, span * 1.53f * scale, span * scale, stone, 7, .06f);
        auto moss = Vec3 { span, 1.36f, span } * scale;
        r.orb(crown, moss * 1.14f, jade, 7, 4, .12f);
        r.orb(crown + Up * scale, moss, j % 2 ? fern : 0x2da54f, 7, 3, .26f);
        if (std::abs(j) > 2) {
            auto frond = crown + south * (span * scale);
            rosette(r, frond, scale * 1.28f, .731f * j, jade, fern, std::sin(1.6f * t + j));
            for (int k = 0; k < 5; ++k) {
                auto twig = frond + east * (.68f * scale * (k - 2)) + south * (.74f * scale);
                auto end = twig - Up * (scale * (2.2f + 1.67f * std::sin(k * 5.f + j)));
                r.pole(twig, end, .125f * scale, .042f * scale, jade, 3);
                if (k % 2) flower(r, end, scale * .39f, j, 0xff9595);
            }
        }
    }
    // A pair of palms leaning over the water frames the falls.
    for (int side : { -1, 1 }) {
        auto pos = local(17.f * side, 1.33f, 13);
        Tree tree { r, pos, (14 + side * 2.f) * scale, -side * Pi * .5f, .74f * std::sin(t + side), 6, true,
            true };
        tree.palm();
    }
    for (int source : { 0, -1, 1 }) {
        float x = source * 6.8f;
        float height = !source ? 13.f : source == 1 ? 8.6f : 6.8f;
        float width = source ? 1.75f : 3.7f;
        auto start = local(x, height, 3.f);
        r.pole(start - Up * (scale * (height + 2)), start, scale * (width + 2), scale * (width + .63f),
            0x345151, 7);
        r.orb(start, Vec3 { width + .72f, .61f, width + .83f } * scale, 0x1a9a67, 9, 4, .35f);
        auto current = [&](float u, float v) {
            float reach = 2.18f + 6.72f * u + .22f * std::cos(v * 3);
            return start
                + Vec3 { v * width * (1 + u * .26f), .53f + .15f * u - (height + .61f) * u * u, reach }
                * scale;
        };
        for (int i = -6; i < 6; ++i) {
            float v = i / 6.f;
            float phase = 3.7f * i;
            auto a = current(0, v), b = current(0, v + 1.f / 6);
            auto shade = [&](float s) {
                float streak = .36f + .24f * std::sin(13 * s + phase - 3.9f * t) + .17f * std::sin(phase);
                return mix(0x0ab9ed, 0xebffff, streak + ease(.84f, 1, s) * .5f);
            };
            auto old = shade(0);
            for (int j = 1; j <= 8; ++j) {
                float u = j * .125f;
                auto c = current(u, v), d = current(u, v + 1.f / 6);
                auto hue = shade(u);
                r.tintedFace(a, b, c, old, old, hue, .64f);
                r.tintedFace(b, d, c, old, hue, hue, .69f);
                old = hue;
                a = c;
                b = d;
            }
            float cycle = t * (.81f + .07f * source) + i * .16f;
            float u = cycle - std::floor(cycle);
            auto q = current(u, v) + south * (.21f * scale);
            auto end = current(std::min(1.f, u + .18f), v) + south * (.21f * scale);
            r.pole(q, end, .071f * scale, .031f * scale, 0xddfff9, 4, .94f);
            auto impact = current(1, v);
            auto puff = impact + Up * (scale * (.54f + .21f * std::sin(3.8f * t + i)));
            r.orb(puff, Vec3 { .72f, .56f, .86f } * scale, shimmer, 5, 3, .73f);
            auto spray = impact + (Up * (.67f + 6 * u * (1 - u)) + south * (u * 2.74f)) * scale;
            r.sparkle(spray, 0xe6ffff, scale * .54f, 156, true);
        }
    }
}

// Windblown glints, fallen petals and seed heads add texture without
// interfering with collectible silhouettes or hiding the snake's tail.
void details(Raster& r, Vec3 observer, float t)
{
    auto falls = FrontierStart - Vec3 { 0, 0, 58 };
    float d = distance(observer, falls);
    if (d < 280 && r.visible(falls + Up * 7, 26)) {
        float fade = ease(10, 32, d) * (1 - ease(205, 280, d));
        if (fade > .02f) springFalls(r, falls, t, fade);
    }
    neighbourhood<4, 13>(r.eye, [&](Vec3 p, Seed seed) {
        float density = seed.next();
        auto land = frontierSite(p.x, p.z);
        if (land.bed < 0) return;
        p.y = land.bed;
        float distance = length(p - r.eye);
        if (distance > 49 || !r.visible(p + Up, 3)) return;
        float fade = 1 - ease(32, 49, distance);
        int k = land.biome;
        auto& g = plants[k];
        float angle = seed.next() * Pi * 2;
        bool desert = k == 1 || k == 3;
        if (density < .24f && land.radius > 7 && !desert && k != 2 && k != 10) {
            auto base = p - Up * .27f;
            float road = std::abs(p.x - 500 - 1000 * std::floor(p.x / 1000));
            float size
                = fade * (.68f + 1.23f * seed.next()) * (land.radius > 26 ? 1.f : .72f * ease(3, 9, road));
            size *= clearance(r, observer, p, size);
            if (size > .25f) {
                auto color = (k == 7 || k == 8) ? g.leaf : mix(g.leaf, g.light, .3f);
                if (k == 0 || k == 6) color = mix(0x23ad6d, 0xbaf135, .36f + .33f * std::cos(angle));
                rosette(r, base, size, angle, g.shade, color, std::sin(1.65f * t + angle));
                auto spike = base + Up * (1.45f * size);
                r.pole(base, spike, .049f * size, .02f * size, g.shade, 4);
                for (int n = 0; n < 3; ++n) {
                    auto axis = forward(angle + n * 2.12f);
                    auto end = spike + (axis * .31f - Up * (n * .22f)) * size;
                    r.pole(spike - Up * (n * .22f * size), end, .029f * size, .012f * size, g.shade, 3);
                    flower(r, end, .25f * size, angle, g.bud);
                }
            }
        }
        if (density > .5f && distance < 29) {
            for (int i = 0; i < 5; ++i) {
                auto q = p + forward(angle + 2.3f * i) * (1.49f * seed.next());
                q.y = frontierHeight(q.x, q.z);
                if (q.y < .16f) continue;
                float scale = (.061f + seed.next() * .21f) * (1 - ease(21, 29, distance));
                auto leaf = q + Up * (scale * .126f);
                auto span = right(angle + i) * (.43f * scale);
                auto dir = forward(angle + i) * scale;
                auto hue = mix(g.light, g.leaf, .28f);
                if (k == 0 || k == 7 || k == 8) hue = i == 0 ? g.bud : mix(hue, g.sand, .42f);
                r.face(leaf - span, leaf + span, leaf + dir + Up * (scale * .12f), hue, .3f);
                r.face(
                    leaf + span, leaf - span, leaf - dir + Up * (scale * .18f), mix(hue, g.dark, .21f), .18f);
            }
        }
        if (density < .21f) {
            auto center = p + Up * (1.83f + .92f * std::sin(t + angle));
            auto dir = right(angle);
            auto pos = center + forward(t * .82f + angle) * 1.4f;
            if (r.darkness > .27f) {
                r.sparkle(
                    pos, 0xffe475, .24f * fade, int(203 * (.71f + .29f * std::sin(t * 2 + angle))), true);
            } else if (!desert) {
                float beat = std::sin(t * 10 + angle);
                for (int sign : { -1, 1 }) {
                    auto wing = pos + (Up * beat + dir * float(sign)) * (.14f * fade);
                    auto tip = wing + forward(angle) * (.174f * fade);
                    r.face(pos, wing, tip, sign == 1 ? g.bud : 0xffd140, .71f);
                }
            }
        }
    });
}

// Anchor the distant skyline to high ground. Projecting a second crest on
// these ridges keeps the horizon legible beyond the detailed tree line.
// Each crest sinks below the actual land well before the player reaches it.
void skyline(Raster& r, float t)
{
    neighbourhood<160, 7>(r.eye, [&](Vec3 p, Seed seed) {
        auto site = frontierSite(p.x, p.z);
        if (site.bed < 22) return;
        float d = length(p - r.eye);
        if (d < 350 || d > 1080) return;
        if (!r.visible(p + Up * 95, 234)) return;
        float rise = ease(350, 644, d) * (1 - ease(818, 1080, d));
        float peak = rise * (95 + seed.next() * 147);
        if (peak < 5) return;
        float width = 99 + seed.next() * 68;
        auto crest = p + Up * (site.bed * .82f + peak);
        auto stone = mix(0x283664, plants[site.biome].dark, .39f);
        auto rock = mix(0x615c88, plants[site.biome].sand, .31f);
        bool hot = site.biome == 1 || site.biome == 3;
        auto light = hot ? 0xffb151 : 0xe7f4ff;
        Vec3 last { }, shoulder { }, ledge { };
        float phase = seed.next() * Pi * 2;
        for (int j = 0; j <= 11; ++j) {
            int n = j % 11;
            auto a = phase + n * (Pi * 2 / 11);
            float wall = hot ? .52f : .18f + .08f * std::cos(5 * a);
            auto base = p + forward(a) * (width * (1 + .27f * std::cos(5 * a))) - Up * 30;
            auto flank = p + forward(a) * (.51f * width) + Up * (crest.y * (.51f + .12f * std::sin(4 * a)));
            auto cap = p + forward(a) * (wall * width) + Up * (crest.y * (.77f + .09f * std::cos(6 * a)));
            if (j) {
                r.face(last, base, flank, stone, .16f);
                r.face(last, flank, shoulder, n % 2 ? stone : rock, .15f);
                r.face(shoulder, flank, cap, n % 2 ? rock : stone, .14f);
                r.tintedFace(shoulder, cap, ledge, rock, hot ? rock : light, rock, .32f);
                r.face(ledge, cap, crest, light, .52f);
            }
            last = base;
            shoulder = flank;
            ledge = cap;
        }
    });

    // Small flocks bank and flap above the canopy. Each circle belongs
    // to a fixed patch of sky and is shared by the two cameras.
    if (r.darkness > .74f) return;
    neighbourhood<100, 3>(r.eye, [&](Vec3 p, Seed seed) {
        float angle = t * .18f + seed.next() * 2 * Pi;
        p += Up * (frontierHeight(p.x, p.z) + 24 + seed.next() * 16) + right(angle) * 24;
        float d = distance(p, r.eye);
        if (d > 238 || !r.visible(p, 14)) return;
        float scale = (1 - ease(182, 238, d)) * (1 - ease(.3f, .74f, r.darkness));
        auto dir = forward(angle);
        auto across = right(angle);
        for (int i = -2; i <= 2; ++i) {
            float flap = std::sin(t * 5.2f + i * .7f + angle);
            auto middle
                = p + across * (3.f * i) + dir * (2.4f * std::abs(i)) + Up * (1.2f * std::sin(t + angle + i));
            auto nose = middle - dir * (.59f * scale);
            auto tail = middle + dir * (.52f * scale);
            for (int side : { -1, 1 }) {
                auto joint = middle + (across * (.68f * side) + Up * (.22f + .41f * flap)) * scale;
                auto feather
                    = joint + (across * (.78f * side) + dir * .21f + Up * (.42f * flap - .31f)) * scale;
                r.face(nose, joint, tail, 0xffefbb, .33f);
                r.face(tail, joint, feather, 0x42315a, .21f);
            }
        }
    });
}

} // namespace

void drawFrontierLand(Raster& r, Vec3 observer, float t)
{
    floorMesh(r, t);
    skyline(r, t);
    forest(r, observer, t);
    understory(r, observer, t);
    details(r, observer, t);
}
} // namespace snakecraft::wild
