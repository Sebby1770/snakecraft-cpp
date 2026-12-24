#include "RangeScape.hpp"
#include "RangeLand.hpp"

#include <array>
#include <vector>

namespace snakecraft::wild {
namespace {
struct Seed {
    unsigned state;
    Seed(int x, int z, int step)
    {
        int w = int(RangeWidth) / step, h = int(RangeDepth) / step;
        state = unsigned((x % w + w) % w) * 0x7feb352du ^ unsigned((z % h + h) % h) * 0x846ca68bu;
        state ^= state >> 16;
        state *= 0x21f0aaadu;
        state ^= state >> 15;
        next();
    }
    float next()
    {
        state = state * 1664525u + 1013904223u;
        return (state >> 8) / 16777216.f;
    }
};

// Concentric grids keep the same vertex budget at river level or in flight.
// At each join the fine edge lies exactly along the next coarser edge.
struct Vertex {
    Vec3 p;
    Color hue;
    float bed;
    bool road, ember;
};

// Ground light and ripples are evaluated in metres, with whole numbers of
// wavelengths across each torus axis. Neither the camera nor the active grid
// changes the positions of the moving cloud shadows or wave crests.
Color groundColor(const RangeSample& s, Vec3 p, const Raster& r, float t)
{
    constexpr float k = 2 * Pi / 1200;
    float x = k * p.x, z = k * p.z;
    if (s.bed >= 0) {
        float wind = std::sin(5 * x + 3 * z - t * .12f) + .54f * std::sin(4 * x - 9 * z - t * .15f)
            + .28f * std::sin(14 * x + 17 * z + t * .1f);
        float shade = clamp01(.26f + .63f * wind);
        float fade = .176f * (1 - r.darkness * .8f);
        return mix(s.tint, 0x2c3578, shade * fade);
    }
    float d = distance(p, r.eye);
    if (d >= 200) return s.tint;
    float u = std::sin(64 * x + 109 * z - t * 1.45f), v = std::sin(39 * x - 157 * z + t * 1.92f);
    float broad = .6f * u + .4f * v;
    float wave = broad + .36f * std::sin(76 * x + 372 * z + t * 2.53f);
    bool lava = s.region == 4;
    Vec3 ray = (p - r.eye) / std::max(.01f, d);

    // A sky gradient broken up by overlapping wave trains. The warm
    // reflection follows the projected sun, narrowing at the horizon.
    float grazing = clamp01(1 + ray.y + .19f * wave);
    float halo = clamp01(-.934f * ray.z + .355f * ray.x - .15f * ray.y + .073f * wave);
    float line = clamp01((halo - .95f) * 17);
    float fade = clamp01((200 - d) * .01f);
    if (lava) return mix(s.tint, 0xffbd45, fade * clamp01(.22f + wave * .5f));
    auto sky = mix(0x1369bd, r.horizon, grazing * grazing);
    auto c = mix(s.tint, sky, grazing * .68f);
    float foam = .51f * clamp01(1 + s.bed * .69f + .51f * wave);
    c = mix(c, 0x062b6b, clamp01(-wave * .23f));
    c = mix(c, 0x69fff4, foam + clamp01(wave * .36f));
    c = mix(c, mix(0xfff0b7, 0x9ad8ff, r.darkness), line * line * .94f);
    return mix(s.tint, c, fade);
}

// Trace a narrow contour inside the shore. Interpolate both sides of the
// crest on the actual triangle so it also hugs non-level shoreline cells.
void breaker(Raster& r, const Vertex& a, const Vertex& b, const Vertex& c, float t)
{
    if (a.ember || b.ember || c.ember) return;
    float near = clamp01((132 - distance(a.p, r.eye)) / 47);
    if (near <= 0) return;
    auto surf = [t](const Vertex& v) {
        auto& p = v.p;
        float phase = (2 * Pi / 1200) * (115 * p.x + 84 * p.z);
        return v.bed + .42f + .19f * std::sin(phase - t * 2);
    };
    float u = surf(a), v = surf(b), w = surf(c);
    if ((u > 0) == (v > 0) && (v > 0) == (w > 0)) return;
    auto draw = [&](Vec3 tip, Vec3 p, Vec3 q, float x, float y, float z) {
        auto edge = [=](Vec3 end, float h, float width) {
            return tip + (end - tip) * clamp01((x + width) / (x - h)) + Up * .026f;
        };
        float width = .105f * near;
        auto left = edge(p, y, -width), right = edge(q, z, -width);
        auto outerL = edge(p, y, width), outerR = edge(q, z, width);
        r.tintedFace(left, right, outerL, 0xe1fffc, 0xe1fffc, 0x78f7ec, .93f);
        r.tintedFace(outerL, right, outerR, 0x78f7ec, 0xe1fffc, 0x78f7ec, .93f);
    };
    if ((v > 0) == (w > 0))
        draw(a.p, b.p, c.p, u, v, w);
    else if ((u > 0) == (w > 0))
        draw(b.p, c.p, a.p, v, w, u);
    else
        draw(c.p, a.p, b.p, w, u, v);
}

// Samples on the seven moving grids are immutable. Key by world lattice
// coordinate and spacing, never by camera or frame, so the two split-screen
// views can reuse samples in any order. Recompute light and mist every frame.
struct LandTile {
    int x = 0, z = 0;
    RangeSample value { 0, 0, -1, false, false };
    const RangeSample& get(int i, int j, float step)
    {
        if (i != x || j != z || value.region < 0) {
            x = i;
            z = j;
            value = sampleLand(i * step, j * step);
        }
        return value;
    }
};

void hills(Raster& r, float t)
{
    constexpr int radius = 20;
    struct Ring {
        int x, z;
        bool inside(int u, int v) const
        {
            return u >= x - radius && u < x + radius && v >= z - radius && v < z + radius;
        }
    };
    Ring inner { };
    std::array<Vertex, radius * 2 + 1> previous { }, row { };
    constexpr int span = 2 * radius + 1;
    static thread_local std::vector<LandTile> tiles(7 * span * span);
    int level = 0;
    for (float step = .75f; step <= 48; step *= 2, ++level) {
        // Only the coarsest grid can move by one cell at a time. Every other
        // grid must snap to its parent, including across the world seam.
        int snap = step < 48 ? 2 : 1;
        Ring origin { int(std::floor(r.eye.x / (snap * step))) * snap,
            int(std::floor(r.eye.z / (snap * step))) * snap };
        bool first = step == .75f;
        auto vertex = [&](int i, int j) {
            float x = (origin.x + i) * step, z = (origin.z + j) * step;
            int a = (origin.x + i) % span, b = (origin.z + j) % span;
            auto& tile = tiles[(level * span + (b < 0 ? b + span : b)) * span + (a < 0 ? a + span : a)];
            auto& h = tile.get(origin.x + i, origin.z + j, step);
            Vec3 p { x, std::max(h.bed, 0.f), z };
            return Vertex { p, groundColor(h, p, r, t), h.bed, h.road, h.region == 4 };
        };
        auto patch = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
            bool water = a.bed < 0 && b.bed < 0 && c.bed < 0;
            if (step <= 6 && std::min({ a.bed, b.bed, c.bed }) < 0
                && std::max({ a.bed, b.bed, c.bed }) > -.7f)
                breaker(r, a, b, c, t);
            if (a.bed < 0 || b.bed < 0 || c.bed < 0 || a.road || b.road || c.road) {
                r.tintedFace(a.p, b.p, c.p, a.hue, b.hue, c.hue, water ? .54f : .33f);
                return;
            }
            Color rgb = mix(mix(a.hue, b.hue, .5f), c.hue, .3333f);
            r.face(a.p, b.p, c.p, rgb, .21f);
        };
        for (int j = -radius; j <= radius; ++j) {
            for (int i = -radius; i <= radius; ++i) {
                int u = i + radius;
                auto& p = row[u];
                p = vertex(i, j);
                bool horizontal = std::abs(j) == radius && i % 2;
                bool vertical = std::abs(i) == radius && j % 2;
                if (step < 48 && (horizontal || vertical)) {
                    auto& a = horizontal ? row[u - 1] : previous[u];
                    auto b = vertex(i + int(horizontal), j + int(vertical));
                    p.p.y = (a.p.y + b.p.y) * .5f;
                    p.hue = mix(a.hue, b.hue, .5f);
                }
                if (u == 0 || j == -radius) continue;
                if (!first && inner.inside((origin.x + i - 1) * 2, (origin.z + j - 1) * 2)) continue;
                const auto& a = previous[u - 1];
                const auto& b = previous[u];
                const auto& c = row[u - 1];
                auto mid = (a.p + b.p + c.p + p.p) * .25f;
                float rise = std::max({ std::abs(mid.y - a.p.y), std::abs(mid.y - b.p.y),
                    std::abs(mid.y - c.p.y), std::abs(mid.y - p.p.y) });
                if (!r.visible(mid, step * .75f + rise)) continue;
                patch(a, b, c);
                patch(b, p, c);
            }
            std::swap(row, previous);
        }
        inner = origin;
    }
}

// Distant ranges use the real high points of the height field as anchors.
// Gradually sink the skyline detail into the ground before it can approach
// the playable foreground. The local surface is always the collision mesh.
void ridgelines(Raster& r)
{
    struct Summit {
        Vec3 base;
        int region;
        float height, width, azimuth;
    };
    static const auto summits = [] {
        std::vector<Summit> peaks;
        constexpr int pitch = 80;
        for (int j = 0; j < int(RangeDepth) / pitch; ++j) {
            for (int i = 0; i < int(RangeWidth) / pitch; ++i) {
                Seed seed(i, j, pitch);
                auto x = (i + seed.next()) * pitch, z = (j + seed.next()) * pitch;
                auto s = sampleLand(x, z);
                if (s.bed < 57 || s.clearing) continue;
                float height = (s.bed - 20) * (.39f + .81f * seed.next());
                peaks.push_back({ { x, s.bed, z }, s.region, height, 46 + 42 * seed.next(),
                    2 * Pi * seed.next() });
            }
        }
        return peaks;
    }();
    for (auto& peak : summits) {
        auto base = nearRange(peak.base, r.eye);
        float d = distance(base, r.eye);
        if (d < 175 || d > 973 || !r.visible(base, peak.width + peak.height)) continue;
        float gain = clamp01((d - 175) / 222) * clamp01((973 - d) / 188);
        float height = (peak.height + 38) * gain - 38;
        if (height <= 0) continue;
        auto wind = forward(peak.azimuth);
        auto top = base + Up * height + wind * (.23f * height);
        bool hot = peak.region == 4 || peak.region == 6;
        Color snow = hot ? 0xffb446 : 0xfffafd;
        Color shadow = hot ? 0x7f274c : 0x253167;
        Color rock = hot ? 0xc24432 : 0x6564a6;
        Vec3 foot, ridge, cap;
        for (int j = 0; j <= 12; ++j) {
            int i = j % 12;
            float angle = peak.azimuth + i * Pi / 6;
            auto axis = forward(angle) * peak.width;
            float lip = i % 2 ? .48f : .87f;
            auto a = base + axis * (lip + .29f) - Up * 57;
            auto b = base + axis * (.67f * lip) + Up * (.21f * height);
            auto c = top + (b - top) * ((i % 2 ? .51f : .27f) + .13f * std::cos(3 * angle));
            if (j) {
                auto stone = i % 2 ? shadow : rock;
                auto ice = i % 2 ? mix(snow, shadow, .31f) : snow;
                r.face(foot, a, b, shadow, .13f);
                r.face(foot, b, ridge, stone, .18f);
                r.face(ridge, b, c, stone, .2f);
                r.face(ridge, c, cap, stone, .24f);
                r.tintedFace(cap, c, top, ice, ice, snow, .41f);
            }
            foot = a;
            ridge = b;
            cap = c;
        }
    }
}

struct Garden {
    Color stem, shade, light, flower;
};
constexpr Garden flora[] { { 0x672f42, 0xa62a76, 0xff91b6, 0xfff5eb },
    { 0x8e4734, 0xe57019, 0xffbe29, 0xfff571 }, { 0x3c385d, 0x0b6474, 0x94c4ec, 0xf0ffff },
    { 0x252655, 0x5245f8, 0x2addff, 0xfda1e4 }, { 0x272039, 0x382947, 0xae373c, 0xff931e },
    { 0x331a5a, 0x631ca9, 0xde70fe, 0x77fff3 }, { 0x93593c, 0x0e7960, 0x68c959, 0xff4779 },
    { 0x21245a, 0x0b7073, 0x2bdab6, 0xffcd49 }, { 0x293a49, 0x924c44, 0xe49939, 0x8ffff7 },
    { 0x5261ac, 0x6b93e6, 0xd6f2fc, 0xffa0cc }, { 0x151546, 0x392b89, 0x725bfa, 0x79dafe },
    { 0x054f5c, 0xea528e, 0xffcaa8, 0xffebb7 } };
static_assert(std::size(flora) == RegionCount);

struct Plant {
    Raster& r;
    Vec3 root;
    Garden color;
    float unit, yaw, t;
    bool near;
    Vec3 at(float x, float y, float z = 0) const
    {
        return root + unit * (right(yaw) * x + Up * y + forward(yaw) * z);
    }
    void sphere(Vec3 p, float w, float h, Color c, float emission = .15f) const
    {
        r.orb(p, { w * unit, h * unit, w * unit }, c, near ? 7 : 5, near ? 4 : 3, emission);
    }
    void stem(Vec3 a, Vec3 b, float w, float v, Color c, float emission = .14f) const
    {
        r.pole(a, b, w * unit, v * unit, c, near ? 6 : 4, emission);
    }
    // A branch ends in a broad, folded spray. Each of the drooping lobes
    // has a sunlit crest, a shaded underside and a lifted leading edge.
    void spray(Vec3 center, float w, float h, Color leaf, float phase, bool needles = false) const
    {
        float radius = w * unit;
        if (!r.visible(center, radius + h * unit)) return;
        int sides = near ? 10 : 6;
        auto v = forward(phase);
        auto apex = center + Up * (h * unit) + v * (.17f * radius);
        auto base = center - Up * (.42f * h * unit);
        auto underside = mix(color.shade, leaf, .25f);
        auto crest = mix(leaf, Ivory, needles ? .14f : .34f);
        Vec3 last;
        for (int j = 0; j <= sides; ++j) {
            int i = j % sides;
            float a = i * (2 * Pi / sides);
            auto dir = forward(a + phase);
            float lip = i & 1 ? .88f : 1.14f;
            auto rim = center + dir * (radius * lip)
                + Up * (unit * h * ((i & 1 ? .19f : -.21f) + .14f * dot(v, dir)));
            if (j) {
                if (near) {
                    r.tintedFace(last, rim, apex, leaf, leaf, crest, .18f);
                    // Little mantle folds interrupt the straight silhouette.
                    auto mid = (last + rim) * .5f;
                    auto tip = mid + (mid - center) * .22f - Up * (.21f * h * unit);
                    r.face(last, tip, rim + (apex - rim) * .37f, i & 1 ? leaf : crest, .26f);
                } else {
                    r.face(last, rim, apex, i % 3 ? leaf : crest, .19f);
                }
                if (r.eye.y < center.y + radius) r.face(last, base, rim, underside, .14f);
            }
            last = rim;
        }
    }
    void canopy(int kind, float roll) const
    {
        auto g = color;
        auto lean = .22f * std::sin(yaw);
        auto fork = at(lean, .38f);
        auto trunk = at(lean * .37f, .76f);
        stem(at(0, -.08f), fork, .102f, .061f, g.stem);
        stem(fork, trunk, .064f, .033f, g.stem);
        float flat = kind == 1 ? .57f : .75f + .18f * std::cos(yaw);
        float gust = .019f * std::sin(1.75f * t + yaw);
        for (int i = 0; i < 5; ++i) {
            auto dir = forward(yaw + 2.4f * i);
            float reach = .33f + .16f * std::sin(yaw + i);
            auto knot = fork + (dir * reach + Up * (.17f + i * .076f)) * unit;
            auto crown = knot + (dir * .076f + right(yaw) * gust) * unit;
            Color leaf = mix(g.shade, g.light, .19f + .16f * i);
            if (near) {
                auto elbow = fork + unit * (dir * .17f + Up * (.021f * i));
                stem(fork, elbow, .041f, .039f, g.stem);
                stem(elbow, knot, .039f, .015f, g.stem);
                stem(at(0, .19f), root + dir * (.22f * unit), .062f, .027f, g.stem);
            } else {
                stem(fork, knot, .039f, .019f, g.stem);
            }
            spray(crown, .337f, .24f * flat, leaf, yaw + i);
            if (!near) continue;
            spray(crown + (dir * .123f + Up * (.134f * flat)) * unit, .181f, .139f * flat,
                mix(leaf, g.light, .61f), yaw + i + .72f);
            if (kind == 7) {
                Vec3 end = knot + forward(t + i) * (.045f * unit) - Up * (.49f * unit);
                stem(knot, end, .061f, .015f, g.light);
                sphere(end, .038f, .049f, g.flower, .94f);
                r.sparkle(end, g.flower, unit * .21f, 164);
            } else if (kind == 0 || kind == 11 || kind == 1) {
                // Flecks of blossom and hanging tassels follow the wind.
                for (int k = -2; k <= 2; ++k) {
                    auto u = forward(yaw + i * 2.4f + .41f * k);
                    auto across = cross(u, Up);
                    auto bud = crown + u * (.293f * unit);
                    auto fall = .06f + .06f * std::sin(yaw + k * 7 + i);
                    auto end = bud - Up * (unit * fall) + right(yaw) * (gust * 3 * unit);
                    auto wing = across * (.041f * unit);
                    r.tintedFace(bud - wing, bud + wing, end, leaf, leaf, g.light, .26f);
                    auto bloom = end + Up * (.039f * unit);
                    r.face(bloom - wing, bloom + wing, end, g.flower, .53f);
                    r.face(bloom - wing, bloom + wing, bloom + Up * (.035f * unit), g.flower, .42f);
                }
            }
        }
        auto top = at(lean * .42f + gust, .9f);
        spray(trunk, .47f, .251f * flat, mix(g.shade, g.light, .74f), yaw + .87f);
        spray(top, .41f, (.213f + .119f * roll) * flat, g.light, yaw);
    }
    void pine(int kind) const
    {
        stem(root, at(0, .7f), .074f, .032f, color.stem);
        for (int j = 0; j < 4; ++j) {
            float y = .23f + .193f * j, w = .39f - j * .065f;
            auto leaf = mix(color.shade, color.light, j * .29f);
            spray(at(0, y), w, .48f, leaf, yaw + j, true);
            if (kind == 2)
                spray(at(0, y + .086f), w * .89f, .42f, 0xe6faff, yaw + j, true);
            else if (near)
                for (int s : { -1, 1 })
                    sphere(at(w * s * .72f, y + .136f), .027f, .043f, color.flower, 1);
        }
    }
    void shards(int kind) const
    {
        for (int i = near ? -2 : -1; i <= 1; ++i) {
            auto toe = at(i * .19f, 0);
            auto tip = at(i * .39f, 1.1f - .35f * std::abs(i), i * .24f);
            auto neck = toe * .34f + tip * .66f;
            stem(toe, neck, .14f, .189f, i ? color.light : color.shade);
            stem(neck, tip, .189f, 0, kind == 4 ? 0xf53316 : color.flower, .77f);
            if (!i && near) r.sparkle(tip, color.flower, unit * .39f, 178, true);
        }
    }
    void mushroom() const
    {
        stem(root, at(.06f, .75f), .14f, .088f, 0x9cb0ff);
        auto head = at(.06f, .7f);
        sphere(head, .42f, .15f, color.flower, .91f);
        sphere(at(.06f, .79f), .465f, .286f, color.light, .51f);
        if (near) {
            for (int i = 0; i < 7; ++i) {
                auto p = head + unit * (forward(.898f * i) * .37f + Up * .25f);
                sphere(p, .052f, .04f, color.flower, .92f);
            }
            r.sparkle(at(.06f, .59f), color.flower, unit * .54f, 157);
        }
    }
    void palm() const
    {
        stem(root, at(.15f, .47f), .077f, .063f, color.stem);
        auto crown = at(.07f, .94f);
        stem(at(.15f, .47f), crown, .062f, .052f, color.stem);
        for (int j = 0; j < 8; ++j) {
            auto v = forward(j * Pi / 4 + yaw);
            auto mid = crown + (v * .33f + Up * (.12f + .02f * std::sin(t * 3 + j))) * unit;
            auto w = cross(v, Up) * (.114f * unit);
            auto end = crown + (v * .63f - Up * (.17f * (j % 2))) * unit;
            auto c = j % 2 == 0 ? color.light : color.shade;
            r.face(crown, mid - w, mid + w, c, .22f);
            r.face(end, mid + w, mid - w, c, .19f);
        }
        if (near) sphere(at(.17f, .88f), .074f, .081f, 0xcf5230);
    }
    void brass() const
    {
        stem(root, at(0, .79f), .075f, .075f, color.stem);
        stem(at(0, .22f), at(0, .46f), .125f, .13f, color.light);
        float a = t * .28f;
        Vec3 h = at(0, .76f), z = forward(yaw) * (.1f * unit);
        stem(h - z, h + z, .31f, .31f, color.light);
        sphere(h + z, .166f, .166f, color.flower);
        if (near) {
            for (int i = 0; i < 8; ++i) {
                float phase = a + i * Pi / 4;
                auto axis = right(yaw) * std::sin(phase) + Up * std::cos(phase);
                stem(h + axis * (.27f * unit), h + axis * (.4f * unit), .083f, .083f, color.light);
            }
        }
    }
};

float clearance(const Raster& r, Vec3 player, Vec3 base, float radius)
{
    Vec3 ray = player - r.eye;
    Vec3 horizontal { ray.x, 0, ray.z };
    float u = clamp01(dot(base - r.eye, horizontal) / std::max(.01f, dot(horizontal, horizontal)));
    auto rel = r.eye + ray * u - base;
    float gap
        = std::max({ rel.y - 2.6f * radius, -rel.y, std::sqrt(rel.x * rel.x + rel.z * rel.z) - radius });
    return clamp01((gap - .83f) / 2.52f);
}

void forest(Raster& r, Vec3 player, float t)
{
    constexpr int step = 12;
    int x = int(std::floor(r.eye.x / step)), z = int(std::floor(r.eye.z / step));
    for (int j = z - 21; j <= z + 21; ++j) {
        for (int i = x - 21; i <= x + 21; ++i) {
            Seed seed(i, j, step);
            Vec3 p { (i + .1f + .8f * seed.next()) * step, 0, (j + .1f + .8f * seed.next()) * step };
            float roll = seed.next();
            if (roll < .115f) continue;
            auto s = sampleLand(p.x, p.z);
            if (s.bed < 1 || s.bed > 74 || s.road || s.clearing) continue;
            Vec3 local = rangeDelta(cityAt(s.region), p);
            if (std::abs(local.x) < 8.4f && local.z > 72 && local.z < 159) continue;
            p.y = s.bed;
            float d = distance(r.eye, p);
            if (d > 240 || !r.visible(p + Up * 5.5f, 14)) continue;
            float h = (4.2f + seed.next() * 7.6f) * clamp01((240 - d) / 60);
            if (s.region == 6 || s.region == 4) h *= .73f;
            h *= clearance(r, player, p, h * .87f);
            if (h < .19f) continue;
            auto g = flora[s.region];
            bool stone = roll < .242f || s.bed > 60;
            // An avenue of flowering cherries frames the south gate.
            if (s.region == 0) {
                if (roll > .68f && (std::abs(local.x) > 22 || local.z < 64 || local.z > 170))
                    g = { 0x643743, 0x096f65, 0x86ce46, 0xffdb48 };
                else
                    g.light = mix(g.light, 0xffdfbc, seed.next() * .61f);
            }
            if (stone) {
                if (d > 53) continue;
                auto height = h * .14f;
                r.orb(p, { height, height * .88f, height * 1.29f }, mix(g.stem, 0x8a83a3, seed.next()), 6, 3,
                    .31f);
                continue;
            }
            // Choose detail by projected tree size so a copse does not
            // change silhouette all at once when the camera advances.
            if (d > 33 + 3.5f * h) {
                bool peak = s.region == 2 || s.region == 3 || s.region == 4 || s.region == 10;
                auto q = p + Up * h;
                r.pole(p - Up * 2, q, .078f * h, .024f * h, g.stem, 3);
                auto shade = mix(g.shade, g.light, .39f);
                if (peak) {
                    r.pole(p + Up * (.22f * h), q, h * .35f, 0, shade, 5, .21f);
                    r.pole(p + Up * (.54f * h), q + Up * (.25f * h), h * .26f, 0, g.light, 5, .26f);
                } else {
                    auto v = forward(2 * Pi * seed.next()) * (.19f * h);
                    auto mid = p + Up * (.54f * h);
                    r.pole(mid + v, q, h * .54f, h * .14f, shade, 5, .17f);
                    r.pole(mid - v + Up * (.11f * h), q + Up * (.08f * h), h * .5f, h * .15f, g.light, 5,
                        .21f);
                }
                continue;
            }
            if (d < 38) r.disc(p + Up * .06f, h * .53f, h * .43f, 0x232a5a, 108);
            Plant plant { r, p - Up * .24f, g, h, 2 * Pi * seed.next(), t, d < 14 + h * 1.62f };
            switch (s.region) {
            case 2:
            case 10: plant.pine(s.region); break;
            case 3:
            case 4: plant.shards(s.region); break;
            case 5: plant.mushroom(); break;
            case 6: plant.palm(); break;
            case 7:
                if (roll < .73f)
                    plant.mushroom();
                else
                    plant.canopy(7, roll);
                break;
            case 8: plant.brass(); break;
            default: plant.canopy(s.region, roll); break;
            }
        }
    }
}

// Five cupped petals with a warm centre. The same geometry makes
// river lilies, clustered wildflowers and the roses along the gate.
void blossom(Raster& r, Vec3 head, float size, Color hue, float yaw)
{
    auto middle = head + Up * (.21f * size);
    Color edge = mix(hue, Ivory, .35f);
    for (int i = 0; i < 5; ++i) {
        auto dir = forward(yaw + i * .4f * Pi) * size;
        auto wing = cross(dir, Up) * .48f;
        auto center = head + dir * .67f + Up * (.37f * size);
        auto tip = head + dir + Up * (.56f * size);
        r.tintedFace(head, center - wing, center + wing, hue, edge, hue, .57f);
        r.face(tip, center + wing, center - wing, edge, .61f);
    }
    r.pole(middle, middle + Up * (.43f * size), size * .43f, size * .31f, 0xffbc18, 5, .87f);
}

void pool(Raster& r, const RangeSample& s, Vec3 p, float a, float amount, float t, float d)
{
    float fade = clamp01((40 - d) * .12f);
    if (amount > .88f && (s.region == 0 || s.region == 3 || s.region == 7 || s.region == 11)) {
        auto pad = p + Up * (.036f + .012f * std::sin(t * 2 + a));
        Vec3 last;
        for (int n = 0; n <= 10; ++n) {
            auto end = pad + forward(a + .55f * n) * (.45f * fade) + Up * .016f;
            if (n) r.face(last, end, pad, n % 3 ? 0x14a772 : 0x57c851, .48f);
            last = end;
        }
        if (amount > .93f) blossom(r, pad, .274f * fade, 0xff539b, a);
    }
    float flash = std::sin(a + t * 1.85f);
    float scale = fade * clamp01(.42f + flash);
    if (scale < .01f) return;
    auto c = s.region == 4 ? 0xffce48 : mix(s.tint, 0xecfffb, .51f + .41f * flash);
    Vec3 edge = r.side * ((.23f + .68f * amount) * scale);
    Vec3 across = cross(r.side, Up);
    p.y = .039f;
    p += across * (.24f * std::cos(a - t * 1.41f));
    for (float sign : { -1.f, 1.f })
        r.face(p - edge, p + edge, p + across * (.086f * scale * sign), c, .94f);
    if (flash > .84f && amount > .57f) {
        auto glint = p + across * .31f;
        r.face(glint, glint + edge * .64f, glint + across * .12f, c, .97f);
        r.sparkle(p, c, .28f * scale, int((flash - .84f) * 1245), true);
    }
}

void meadow(Raster& r, float t)
{
    constexpr int step = 2;
    int x = int(std::floor(r.eye.x / step)), z = int(std::floor(r.eye.z / step));
    for (int j = z - 20; j <= z + 20; ++j) {
        for (int i = x - 20; i <= x + 20; ++i) {
            Seed seed(i, j, step);
            Vec3 p { (i + seed.next()) * step, 0, (j + seed.next()) * step };
            auto s = sampleLand(p.x, p.z);
            p.y = std::max(0.f, s.bed);
            if (!r.visible(p, 1.8f)) continue;
            float d = distance(p, r.eye);
            if (d < 1.9f || d >= 40) continue;
            if (s.clearing && (rangeDistance(p, cityAt(s.region)) < 31 || rangeDistance(p, Haven) < 56))
                continue;
            float a = seed.next() * 2 * Pi, amount = seed.next();
            if (s.bed < 0) {
                pool(r, s, p, a, amount, t, d);
                continue;
            }
            if (s.road) {
                if (d > 31) continue;
                float size = (.086f + .22f * amount) * clamp01((31 - d) / 9);
                Color dust = mix(s.tint, amount > .53f ? 0xffdda0 : 0x89434b, .36f);
                auto axis = right(a) * size;
                auto width = forward(a) * (.64f * size);
                auto mid = p + Up * .026f;
                r.face(mid - axis, mid + axis, mid + width, dust, .38f);
                r.face(mid - axis, mid + axis, mid - width, dust, .38f);
                if (amount > .57f) {
                    auto grain = mid + axis * 1.48f;
                    r.face(grain, grain + axis * .51f, grain + width * .91f, dust, .44f);
                }
                continue;
            }
            bool reed = s.bed < 1.29f && s.region != 4;
            float h = (.21f + .43f * amount) * clamp01((40 - d) * .1f) * (reed ? 1.54f : 1);
            float wind = .24f * std::sin(t * 2 + p.z * (2 * Pi / 18) + p.x * (2 * Pi / 24));
            auto g = flora[s.region];
            auto stem = forward(a) * h;
            auto leaf = cross(stem, Up);
            auto sway = Vec3 { wind, 0, .14f * std::cos(a + t) } * h;
            Color dark = reed ? 0x11815a : mix(s.tint, 0x043458, .51f);
            Color light = reed ? 0xc2dc54 : mix(s.tint, 0xf3ff7d, .48f);
            auto base = p - Up * .095f;
            auto bud = p + Up * h + sway;
            // Fans of alternating blades. Low clumps fill the gaps between
            // taller flowers. A travelling gust leans the tips together.
            int blades = d < 17 ? 10 : 5;
            for (int n = 0; n < blades; ++n) {
                auto dir = forward(a + n * 2.4f);
                auto side = cross(dir, Up) * (.135f * h);
                auto root = base + dir * (.18f * h);
                auto tip = bud + dir * ((.51f + .17f * (n % 4)) * h) - Up * ((n % 3) * .13f * h);
                if (n >= 5) {
                    auto shift = stem * .61f - leaf * .64f;
                    root += shift;
                    tip = root + (tip - base) * .71f;
                }
                if (d < 17)
                    r.tintedFace(root - side, root + side, tip, dark, dark, n % 3 ? light : s.tint, .27f);
                else
                    r.face(root - side, root + side, tip, n % 3 ? dark : light, .27f);
            }
            if (amount < .59f) continue;
            auto top = bud + Up * (.17f * h);
            r.face(base - leaf * .053f, base + leaf * .053f, top, dark, .37f);
            if (reed) {
                r.pole(top - Up * (.31f * h), top, h * .058f, h * .055f, 0x9f4b32, 4, .33f);
                continue;
            }
            Color flower = amount < .71f ? Gold : amount < .87f ? g.flower : g.light;
            if (s.region == 0 && amount > .87f) flower = 0xf42562;
            if (d < 19) {
                blossom(r, top, .41f * h, flower, a);
                if (amount > .82f) {
                    auto small = top - stem * .65f - Up * (.31f * h);
                    blossom(r, small, .29f * h, flower, a);
                }
            } else {
                r.pole(top - Up * (.14f * h), top, .13f * h, .39f * h, flower, 5, .68f);
            }
            if (s.region == 5 || s.region == 7 || (r.darkness > .4f && amount > .86f))
                r.sparkle(top + Up * (1.2f + .62f * wind), g.flower, .29f, 117, amount > .94f);
        }
    }
}

// A hand-laid border either side of the south avenue. The narrow gold
// inlay and alternating diamond tiles point towards each city's gate.
void avenue(Raster& r, Vec3 city, int region)
{
    constexpr Vec3 south { 0, 0, 1 }, east { 1, 0, 0 };
    Color enamel = region == 0 ? 0x009e97 : flora[region].shade;
    for (int row = 0; row < 72; ++row) {
        auto center = city + south * (71.5f + 1.25f * row);
        center.y = landHeight(center.x, center.z) + .048f;
        if (distance(center, r.eye) > 53 || !r.visible(center, 4)) continue;
        for (int sign : { -1, 1 }) {
            auto side = east * sign;
            auto point = center + side * 3.17f;
            auto along = south * .591f;
            auto slab = [&](Vec3 mid, Vec3 u, Vec3 v, Color face, Color shade) {
                r.face(mid - u - v, mid + u + v, mid - u + v, face, .36f);
                r.face(mid - u - v, mid + u + v, mid + u - v, shade, .39f);
            };
            Color terracotta = row % 2 ? 0xb3634e : 0xc57a50;
            slab(point, side * .33f, along, terracotta, mix(terracotta, 0xffc562, .24f));
            slab(point + Up * .016f - side * .282f, side * .041f, along, Gold, 0xf6ab48);
            if (row % 3) continue;
            auto m = point + Up * .024f;
            auto u = side * .105f + south * .21f, v = side * .105f - south * .21f;
            slab(m, u, v, Ivory, Gold);
            slab(m + Up * .012f, u * .67f, v * .67f, enamel, mix(enamel, Ivory, .32f));
        }
    }
}

// The approach to each southern gate passes between two gardens, with
// space around the cub's nest for flyers arriving from the side.
void gardens(Raster& r, Vec3 player, float t)
{
    int region = regionAt(r.eye);
    auto city = nearRange(cityAt(region), r.eye);
    if (rangeDistance(city, r.eye) > 266) return;
    avenue(r, city, region);
    auto palette = flora[region];
    auto accent = region == 0 ? 0xf02c6a : palette.light;
    auto trim = region == 0 ? 0x20bba5 : palette.shade;
    constexpr Vec3 east { 1, 0, 0 }, south { 0, 0, 1 };
    for (int sign : { -1, 1 }) {
        auto side = east * sign;
        for (int start : { 80, 119, 145 }) {
            Vec3 previous;
            for (int i = 0; i <= 4; ++i) {
                auto p = city + side * 5.7f + south * (start + 4.f * i);
                p.y = landHeight(p.x, p.z);
                auto last = previous;
                previous = p;
                float d = distance(r.eye, p);
                if (d > 110 || !r.visible(p + Up, 5)) continue;
                float gain = clearance(r, player, p, 1.3f) * clamp01((110 - d) / 20);
                if (gain < .035f) continue;
                if (d < 36) r.disc(p + Up * .035f, .59f, .42f, 0x21213f, int(117 * gain));
                auto post = p + Up * 1.25f * gain;
                r.pole(p - Up * .15f, post, .139f, .126f, palette.stem, 6);
                r.pole(post - Up * .16f, post, .155f, .159f, Gold, 6, .5f);
                if (i == 0 || i == 4) {
                    auto lamp = p + Up * 2.9f * gain;
                    r.pole(post, lamp, .082f, .069f, palette.stem, 6);
                    r.orb(lamp, Vec3 { .214f, .336f, .214f } * gain, 0xffdb75, 6, 4, .96f);
                    r.pole(lamp + Up * .22f * gain, lamp + Up * .48f * gain, .295f, .035f, trim, 6);
                    r.sparkle(lamp, Gold, .97f * gain, int(83 + 125 * r.darkness));
                    Vec3 joint = lamp - Up * .35f * gain;
                    r.pole(joint, joint + side * 1.25f * gain, .053f, .043f, Gold, 5);
                    auto a = joint + side * .14f * gain, b = joint + side * 1.13f * gain;
                    auto c = (a + b) * .5f;
                    auto hem = c - Up * 1.42f * gain + south * (.18f * std::sin(t * 2 + p.z));
                    r.face(a, b, hem, accent, .44f);
                    auto edge = c + (hem - c) * .797f;
                    r.face(a + side * .14f * gain + south * .01f, b - side * .14f * gain + south * .01f,
                        edge + south * .01f, Ivory, .75f);
                    if (d < 34) {
                        auto pin = c + (hem - c) * .228f + south * .026f;
                        auto gem = (hem - c) * .126f;
                        auto band = side * .141f * gain;
                        r.face(pin + gem, pin - band, pin + band, accent, .68f);
                        r.face(pin - gem, pin - band, pin + band, trim, .62f);
                    }
                }
                if (!i) continue;
                if (clearance(r, player, last, 1.1f) > .73f) {
                    for (float h : { .43f, .91f }) {
                        auto a = last + Up * h * gain, b = p + Up * h * gain;
                        r.pole(a, b, .074f, .074f, h < .5f ? palette.stem : 0xbf6947, 4);
                    }
                }
                if (d > 48) continue;
                Seed seed(start + i, region, 1);
                for (int j = 0; j < 6; ++j) {
                    auto root = p - south * (j * .62f + .37f) - side * (.21f + .69f * seed.next());
                    float height = (.37f + .3f * seed.next()) * gain * clamp01((48 - d) * .13f);
                    if (height < .05f) continue;
                    root.y = landHeight(root.x, root.z);
                    auto head = root + Up * height + side * (.12f * std::sin(t * 1.6f + j + root.z));
                    auto shade = j % 2 ? palette.shade : trim;
                    r.orb(root + Up * .18f * gain, Vec3 { .43f, .31f, .51f } * gain,
                        mix(shade, 0x168a51, .79f), 5, 3, .31f);
                    Color flower = j % 3 == 0 ? accent : j % 3 == 1 ? Gold : Ivory;
                    blossom(r, head, .322f * gain, flower, float(j));
                    if (d < 22) {
                        auto pair = head - Up * .125f - side * (.27f * gain);
                        blossom(r, pair, .176f * gain, palette.flower, float(i));
                    }
                }
            }
        }
    }
}

// Small schools live in the same patch of water on every visit. The splash
// circles are centred on the actual launch and landing points of each leap.
void koi(Raster& r, float t)
{
    constexpr int step = 12;
    int x = int(std::floor(r.eye.x / step)), z = int(std::floor(r.eye.z / step));
    for (int j = z - 3; j <= z + 3; ++j) {
        for (int i = x - 3; i <= x + 3; ++i) {
            Seed seed(i, j, step);
            Vec3 p { (i + .25f + .5f * seed.next()) * step, 0, (j + .25f + .5f * seed.next()) * step };
            float d = distance(p, r.eye);
            if (d > 37 || d < 3 || !r.visible(p, 5)) continue;
            auto s = sampleLand(p.x, p.z);
            if (s.bed > -1.2f || s.region == 4) continue;
            float yaw = seed.next() * 2 * Pi;
            Vec3 dir = forward(yaw), across = right(yaw);
            auto phase = std::fmod(t + seed.next() * 5.75f, 5.75f);
            if (phase > 2.77f) continue;
            float scale = clamp01((37 - d) * .2f);
            auto ripple = [&](Vec3 center, float age) {
                if (age < 0 || age >= 1.2f) return;
                float radius = .23f + age * .98f;
                float width = .066f * scale * clamp01(1 - age / 1.2f);
                Vec3 last;
                for (int n = 0; n <= 20; ++n) {
                    auto q = center + forward(2 * Pi * n / 20) * radius + Up * .023f;
                    if (n && (n % 5)) r.pole(last, q, width, width, 0xc3ffff, 3, .93f);
                    last = q;
                }
                if (age < .44f) {
                    for (int k = 0; k < 7; ++k) {
                        auto q = center + forward(k * 2.4f) * radius + Up * (11 * age * (.44f - age));
                        r.orb(q, Vec3 { .055f, .119f, .055f } * scale, 0xcaffff, 5, 3, .92f);
                    }
                }
            };
            for (int b = 0; b < 2; ++b) {
                Vec3 start = p + across * b * 1.3f;
                float u = (phase - b * .4f) * .98f;
                ripple(start - dir * 1.6f, u);
                ripple(start + dir * 1.6f, u - 1);
                if (u < 0 || u >= 1) continue;
                Vec3 head = start + dir * (3.2f * u - 1.6f) + Up * (5.8f * u * (1 - u));
                Vec3 aim = normalized(dir * 3.2f + Up * (5.8f * (1 - 2 * u)));
                auto top = cross(across, aim);
                Vec3 mid = head - aim * (.31f * scale), tail = head - aim * (.63f * scale);
                auto c = b ? 0xffbd20 : 0xf44134;
                r.pole(mid, head, .17f * scale, .073f * scale, c, 6, .47f);
                r.pole(tail, mid, .035f * scale, .17f * scale, Ivory, 6, .44f);
                r.orb(head, Vec3 { .089f, .08f, .089f } * scale, c, 6, 3, .5f);
                for (int side : { -1, 1 }) {
                    auto fin = tail - aim * scale * .19f;
                    r.face(tail, fin, fin + top * (.21f * side * scale) - aim * scale * .13f, c, .59f);
                    r.face(mid, head, mid + across * (side * .27f * scale) - aim * .15f * scale, c, .45f);
                    r.orb(head + (across * (side * .107f) - aim * .14f + top * .049f) * scale,
                        Vec3 { .032f, .037f, .032f } * scale, Ink, 5, 3);
                }
            }
        }
    }
}

// A flock patrols the skyline of each region. Nearby butterflies flutter
// about a fixed patch of blossom, independent of the player's position.
void gliders(Raster& r, float t)
{
    for (int i = 0; i < RegionCount; ++i) {
        Vec3 p = nearRange(cityAt(i), r.eye);
        float a = i * 1.37f + t * .073f;
        p += forward(a) * 191 + Up * (52 + std::sin(a * 3) * 6);
        if (distance(p, r.eye) > 610 || !r.visible(p, 24)) continue;
        for (int j = -3; j <= 3; ++j) {
            auto at = p + forward(a) * (j * 4.5f) - right(a) * (4.8f * std::abs(j))
                + Up * (1.6f * std::sin(j + t));
            for (float side : { -1.f, 1.f }) {
                Vec3 wing = at + forward(a) * (1.65f * side) + Up * (.16f + .83f * std::sin(3.5f * t + j));
                r.face(at + right(a) * .53f, at - right(a) * .36f, wing, 0x37406e, .63f);
                r.face(at + right(a) * .5f, at - right(a) * .22f, wing + Up * .12f, 0xfffcea, .64f);
            }
        }
    }
    constexpr int step = 12;
    int x = int(std::floor(r.eye.x / step)), z = int(std::floor(r.eye.z / step));
    for (int j = z - 2; j <= z + 2; ++j) {
        for (int i = x - 2; i <= x + 2; ++i) {
            Seed seed(i, j, step);
            float a = seed.next() * 2 * Pi + t;
            Vec3 base { (i + seed.next()) * step, 0, (j + seed.next()) * step };
            auto s = sampleLand(base.x, base.z);
            base.y = std::max(0.f, s.bed) + 1.4f + std::sin(2 * a) * .6f;
            auto p = base + forward(a) * 1.35f;
            if (!r.visible(p, .47f) || distance(r.eye, p) < 3) continue;
            float f = std::sin(a * 15);
            for (int side : { -1, 1 }) {
                auto tip = p + (forward(a) * (side * (.17f - .072f * f)) + Up * (.13f * f));
                auto hue = s.region == 1 ? Gold : flora[s.region].flower;
                r.face(p + right(a) * .086f, p - right(a) * .086f, tip, hue, .91f);
                r.face(tip, tip + right(a) * .083f, p + right(a) * .086f, Gold, .93f);
            }
        }
    }
}
} // namespace

void drawRangeLand(Raster& r, float t, Vec3 player)
{
    hills(r, t);
    ridgelines(r);
    forest(r, player, t);
    meadow(r, t);
    gardens(r, player, t);
    koi(r, t);
    gliders(r, t);
}
} // namespace snakecraft::wild
