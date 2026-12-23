#include "RangeScape.hpp"
#include "RangeLand.hpp"

#include <array>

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
    bool water, road;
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
    // Fresnel colour and a narrow broken reflection beneath the sun or moon.
    float shallow = clamp01(1 + ray.y + .11f * wave);
    float halo = clamp01(-.93f * ray.z + .35f * ray.x - .1f * ray.y + .052f * wave);
    float line = clamp01((halo - .958f) * 24);
    float fade = clamp01((200 - d) * .01f);
    if (lava) return mix(s.tint, 0xffbd45, fade * clamp01(.22f + wave * .5f));
    auto c = mix(s.tint, r.horizon, shallow * shallow * .65f);
    float foam = .48f * clamp01(1 + s.bed * .84f + .3f * wave);
    c = mix(c, 0x072e78, clamp01(-wave * .13f));
    c = mix(c, 0xbaffee, foam + clamp01(wave * .18f));
    c = mix(c, mix(0xfff0b7, 0x9ad8ff, r.darkness), line * line * .94f);
    return mix(s.tint, c, fade);
}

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
    for (float step = .75f; step <= 48; step *= 2) {
        // Only the coarsest grid can move by one cell at a time. Every other
        // grid must snap to its parent, including across the world seam.
        int snap = step < 48 ? 2 : 1;
        Ring origin { int(std::floor(r.eye.x / (snap * step))) * snap,
            int(std::floor(r.eye.z / (snap * step))) * snap };
        bool first = step == .75f;
        auto vertex = [&](int i, int j) {
            float x = (origin.x + i) * step, z = (origin.z + j) * step;
            auto h = sampleLand(x, z);
            Vec3 p { x, std::max(h.bed, 0.f), z };
            return Vertex { p, groundColor(h, p, r, t), h.bed < 0, h.road };
        };
        auto patch = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
            bool water = a.water && b.water && c.water;
            if (a.water || b.water || c.water || a.road || b.road || c.road) {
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

struct Garden {
    Color stem, shade, light, flower;
};
constexpr Garden flora[] { { 0x723a43, 0xd55387, 0xffa4ca, 0xfff5eb },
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
    void canopy(int kind, float roll) const
    {
        Garden g = color;
        if (kind == 0 && roll > .67f) {
            g.shade = 0x15884c;
            g.light = 0x77d741;
        }
        auto trunk = at(.155f * std::sin(yaw), .63f + .11f * roll);
        stem(root, trunk, .088f, .055f, g.stem);
        float flat = kind == 1 ? .62f : 1.f;
        sphere(trunk, .46f, .32f * flat, g.shade);
        sphere(at(.09f * std::cos(yaw), .93f), .37f, .32f * flat, g.light);
        if (!near) return;
        for (int i = 0; i < 5; ++i) {
            float a = i * Pi * .4f;
            auto knot
                = at(.36f * std::cos(a), .62f + .061f * i + .11f * std::cos(yaw + a), .4f * std::sin(a));
            stem(at(.02f, .32f), knot, .042f, .016f, g.stem);
            sphere(knot, .252f, .21f * flat, i & 1 ? g.shade : g.light);
            if (kind == 7) {
                Vec3 end = knot + forward(t + a) * (.045f * unit) - Up * (.49f * unit);
                stem(knot, end, .061f, .015f, g.light);
                sphere(end, .038f, .049f, g.flower, .94f);
                r.sparkle(end, g.flower, unit * .21f, 164);
            } else {
                sphere(knot + Up * (.129f * unit), .126f, .119f, mix(g.flower, g.light, .57f));
                if (kind == 1 || kind == 0)
                    sphere(knot - Up * (.18f * unit), .057f, .064f, kind ? Gold : Coral);
            }
        }
    }
    void pine(int kind) const
    {
        stem(root, at(0, .7f), .074f, .032f, color.stem);
        for (int j = 0; j < 3; ++j) {
            float y = .26f + .233f * j, w = .37f - j * .07f;
            auto tip = at(0, y + .52f);
            stem(at(0, y), tip, w, 0, j ? color.light : color.shade);
            if (kind == 2)
                stem(at(0, y + .061f), tip, .94f * w, 0, 0xecfaff);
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
            if (roll < .21f) continue;
            auto s = sampleLand(p.x, p.z);
            if (s.bed < 1 || s.bed > 74 || s.road || s.clearing) continue;
            Vec3 local = rangeDelta(cityAt(s.region), p);
            if (std::abs(local.x) < 8.4f && local.z > 72 && local.z < 159) continue;
            p.y = s.bed;
            float d = distance(r.eye, p);
            if (d > 240 || !r.visible(p + Up * 3.5f, 10)) continue;
            float h = (3.2f + seed.next() * 6.2f) * clamp01((240 - d) / 60);
            if (s.region == 6 || s.region == 4) h *= .73f;
            h *= clearance(r, player, p, h * .61f);
            if (h < .19f) continue;
            auto g = flora[s.region];
            bool stone = roll < .41f || s.bed > 60;
            if (stone) {
                if (d > 53) continue;
                auto height = h * .14f;
                r.orb(p, { height, height * .88f, height * 1.29f }, mix(g.stem, 0x8a83a3, seed.next()), 6, 3,
                    .31f);
                continue;
            }
            if (d > 88) {
                bool peak = s.region == 2 || s.region == 3 || s.region == 4 || s.region == 10;
                auto q = p + Up * h;
                r.pole(p - Up * 2, q, .42f, .13f, g.stem, 3);
                if (s.region == 0 && roll > .67f) g.light = 0x70d744;
                if (peak)
                    r.pole(p + Up * (.23f * h), q, h * .33f, 0, g.light, 5, .21f);
                else
                    r.orb(p + Up * (.73f * h), { .44f * h, .4f * h, .44f * h }, g.light, 5, 3, .18f);
                continue;
            }
            if (d < 38) r.disc(p + Up * .06f, h * .53f, h * .43f, 0x232a5a, 108);
            Plant plant { r, p - Up * .24f, g, h, 2 * Pi * seed.next(), t, d < 46 };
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
                if (amount > .93f && (s.region == 0 || s.region == 3 || s.region == 7 || s.region == 11)) {
                    auto pad = p + Up * (.031f + .013f * std::sin(t * 2 + a));
                    r.orb(pad, { .38f, .023f, .32f }, 0x49c785, 6, 3, .5f, a);
                    r.orb(pad + Up * .074f, { .152f, .122f, .145f }, 0xff90c3, 6, 3, .8f, a);
                    continue;
                }
                float flash = std::sin(a + t * 1.85f);
                if (flash < .15f) continue;
                Color c = mix(s.tint, 0xfffddd, .53f + .44f * flash);
                Vec3 edge { (.11f + .39f * amount) * flash, 0, .068f * flash };
                p.y = .014f;
                r.face(p - edge, p + edge, p + Vec3 { .05f, 0, .09f }, c, .95f);
                if (flash > .95f && amount > .68f) r.sparkle(p, c, .18f, int(flash * 174), true);
                continue;
            }
            if (s.road) {
                if (amount > .3f || d > 27) continue;
                r.orb(p, { .169f, .048f, .117f }, mix(s.tint, 0xab5685, .21f), 5, 3, .3f, a);
                continue;
            }
            float h = (.23f + .41f * amount) * clamp01((40 - d) * .1f);
            auto stem = forward(a) * h;
            auto leaf = cross(stem, Up);
            auto g = flora[s.region];
            float wave = .38f * std::sin(a + t * 2 + p.z * .33f);
            Color dark = mix(s.tint, g.stem, .44f);
            Color light = mix(s.tint, 0xedff8f, .43f);
            auto base = p - Up * .038f;
            auto bud = p + Up * h + wave * stem;
            for (float side : { 1.f, -1.f }) {
                r.face(
                    base + stem * .31f, base - stem * .28f, bud + leaf * side, side < 0 ? light : dark, .31f);
                r.face(base - leaf * .18f, base + leaf * .18f, bud - stem * (side * .78f), light, .32f);
            }
            if (amount < .72f) continue;
            Color flower = amount < .78f ? Gold : amount < .86f ? g.flower : g.light;
            if (s.region == 0 && amount > .86f) flower = 0xf34564;
            auto top = bud + Up * (.13f * h);
            r.face(base - leaf * .14f, base + leaf * .14f, top, dark, .37f);
            r.orb(top, { .31f * h, .19f * h, .31f * h }, flower, 5, 3, .69f);
            if (d < 14) {
                auto size = .12f * h;
                r.orb(top + Up * size, { size, size, size }, Gold, 5, 3, .9f);
            }
            if (s.region == 5 || s.region == 7 || (r.darkness > .4f && amount > .86f))
                r.sparkle(top + Up * (1.2f + .62f * wave), g.flower, .29f, 117, amount > .94f);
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
                    r.orb(head, Vec3 { .213f, .154f, .198f } * gain, flower, 6, 4, .62f);
                    if (d < 19) {
                        for (int n = 0; n < 5; ++n) {
                            auto tip = head + forward(n * 2 * Pi / 5) * .16f * gain + Up * .084f * gain;
                            r.orb(tip, Vec3 { .135f, .086f, .135f } * gain, flower, 5, 3, .62f);
                        }
                        r.orb(head + Up * .151f * gain, Vec3 { .097f, .062f, .097f } * gain, 0xffbc22, 5, 3,
                            .9f);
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
    forest(r, player, t);
    meadow(r, t);
    gardens(r, player, t);
    koi(r, t);
    gliders(r, t);
}
} // namespace snakecraft::wild
