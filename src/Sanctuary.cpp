#include "Sanctuary.hpp"

#include "Evercoil.hpp"
#include "RangeLand.hpp"
#include "StarBeasts.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };
constexpr Color Inkwood = 0x44355d, Bark = 0x9d5047, Mint = 0x26cfa6, Rose = 0xf54470;
constexpr Color Amber = 0xffba39, Violet = 0x7048ce, Pool = 0x18c0ef, Pearl = 0xffeabe;

// Keep a wide approach from the south. The plaza and the six plots lie
// inside the same level glade used by the simulation and the terrain map.
struct Plot {
    Vec3 site;
    Color paint;
};
constexpr std::array<Plot, 6> plots { { { { -42, 0, -4 }, Rose }, { { 27, 0, 24 }, Mint },
    { { 42, 0, -5 }, Amber }, { { -27, 0, 24 }, Pool }, { { -30, 0, -38 }, Violet },
    { { 30, 0, -38 }, 0xe650b3 } } };

struct Glade {
    Raster& r;
    Vec3 player, center;
    float t;
    bool detail;

    void panel(Vec3 p, Vec3 x, Vec3 y, Color color, float light = .21f) const
    {
        r.face(p - x - y, p + x - y, p + x + y, color, light);
        r.face(p - x - y, p + x + y, p - x + y, color, light);
    }

    void tier(
        Vec3 p, float base, float h, float bottom, float top, Color c, float light = .27f, int n = 12) const
    {
        auto a = p + Up * base;
        r.pole(a, a + Up * h, bottom, top, c, n, light);
    }

    void lantern(Vec3 p, float k, Color tone) const
    {
        tier(p, -.75f * k, 1.5f * k, .64f * k, .64f * k, tone, .97f, 6);
        tier(p, .75f * k, .42f * k, .86f * k, .25f * k, Inkwood, .2f, 6);
        tier(p, -1.04f * k, .31f * k, .3f * k, .68f * k, Bark, .2f, 6);
        r.sparkle(p, tone, k * 2.7f, 148);
    }

    // Lower any roof between the player and the chase camera. Keep the
    // entire skyline in the overview, where the eye is outside the glade.
    float clearance(Vec3 base, float width, float height) const
    {
        auto span = player - r.eye;
        if (length(span) > 32) return 1;
        Vec3 horizontal { span.x, 0, span.z };
        float u = clamp01(dot(base - r.eye, horizontal) / std::max(.01f, dot(horizontal, horizontal)));
        auto delta = r.eye + span * u - base;
        float gap = std::max(std::hypot(delta.x, delta.z) - width, delta.y - height);
        float f = clamp01((gap - 1) / 4);
        return f * f * (3 - 2 * f);
    }

    void plaza(unsigned buildings) const;
    void grove() const;
    void willow() const;
    void emblem(Vec3 p, int index, Color color) const;
    void plot(int index, bool built) const;
    void lodge(Vec3 p) const;
    void orchard(Vec3 p) const;
    void windmill(Vec3 p) const;
    void bath(Vec3 p) const;
    void observatory(Vec3 p) const;
    void concert(Vec3 p) const;
    void parade(const Evercoil& g) const;
};

void Glade::plaza(unsigned buildings) const
{
    // Each roof lights a matching piece of the compass rose.
    tier(center, -.4f, .54f, 15, 14.7f, Inkwood, .26f, 30);
    tier(center, .14f, .08f, 14.6f, 14.5f, Gold, .63f, 30);
    tier(center, .22f, .05f, 14, 13.9f, 0xe2bb96, .25f, 30);
    tier(center, .27f, .06f, 11, 10.95f, 0x384a78, .37f, 30);
    auto hub = center + Up * .37f;
    for (int i = 0; i < 6; ++i) {
        auto color = plots[i].paint;
        bool lit = buildings & (1u << i);
        Vec3 d = normalized(plots[i].site), side = cross(d, Up);
        Vec3 tip = hub + d * 10.6f, root = hub + d * 2;
        for (int sign : { -1, 1 }) {
            Vec3 edge = hub + d * 5.8f + side * (2.25f * sign);
            r.face(tip, root, edge, lit ? mix(color, Ivory, sign == 1 ? .4f : 0.f) : Mist, lit ? .84f : .22f);
            if (!detail) continue;
            r.pole(tip, edge, .09f, .1f, Gold, 4, .68f);
            r.pole(root, edge, .09f, .1f, Gold, 4, .68f);
        }
        float road = length(plots[i].site) - 13;
        auto middle = center + d * (13 + .5f * road);
        panel(middle + Up * .058f, side * 2.6f, d * (.5f * road), 0xe3af75);
        if (!detail) continue;
        for (float s = 16; s < road + 3; s += 2.6f) {
            auto tile = center + d * s + Up * .105f;
            panel(tile, side * 2.03f, d * 1.08f, Pearl);
            for (float sign : { -1.f, 1.f }) {
                auto curb = tile + side * (sign * 2.43f);
                r.pole(curb - d, curb + d, .16f, .16f, color, 5, .44f);
            }
        }
    }
    tier(center, .36f, .05f, 2.75f, 2.75f, Gold, .8f);
    tier(center, .41f, .05f, 2.1f, 2.1f, 0x19d8c3, .68f);
    if (!detail) return;
    // A planted border follows the edge of the paving. The inner breaks
    // alternate with the six paths, leaving the southern steps open.
    for (int sign : { -1, 1 }) {
        for (int j = 0; j < 3; ++j) {
            float a = sign * (.32f + .74f * j);
            for (int i = -3; i <= 3; ++i) {
                float turn = a + .056f * i;
                auto base = center + forward(turn) * 16.8f;
                if (!r.visible(base, 3)) continue;
                float h = 1.32f - .15f * std::abs(i);
                r.orb(base + Up * .34f, { 1.36f, h, 1.43f }, i % 2 ? 0x15976f : 0x45b658, 6, 4);
                auto flower = base + Up * (.37f + h) + East * (.09f * std::sin(t * 2 + turn));
                r.orb(flower, { .46f, .44f, .46f }, i % 2 ? Gold : 0xff86ad, 5, 3, .69f);
                if (i == 0) r.sparkle(flower + Up, Gold, .92f, 173, true);
            }
        }
    }
    for (int j = 0; j < 13; ++j) {
        float z = 15.3f + 2.8f * j;
        float w = 4.53f - .22f * j;
        auto tile = center + South * z + Up * .08f;
        panel(tile, East * w, South * 1.14f, 0xf1c487);
        for (int sign : { -1, 1 }) {
            auto rim = tile + East * ((w + .3f) * sign);
            panel(rim, East * .29f, South * 1.14f, 0x965464);
        }
    }
    // Pairs of lamps and garlands guide visitors in from the south.
    for (float sign : { -1.f, 1.f }) {
        for (int i = 0; i < 4; ++i) {
            auto post = center + East * (sign * (7 + .8f * i)) + South * (14 + 9 * i);
            tier(post, 0, 4, .26f, .17f, Inkwood);
            tier(post, .05f, 1, .6f, .52f, Bark);
            lantern(post + Up * 4.8f, .8f, i % 2 ? Aqua : Gold);
            if (i == 3) continue;
            auto prev = post + Up * 3.8f;
            for (int n = 1; n <= 8; ++n) {
                float u = n / 8.f;
                auto v = post + East * (.8f * sign * u) + South * (9 * u) + Up * (3.8f - 5 * u * (1 - u));
                r.pole(prev, v, .041f, .041f, Inkwood, 4);
                if (n > 1 && n < 8) {
                    auto breeze = East * (.43f * std::sin(t * 3 + n));
                    r.face(prev, v, (prev + v) * .5f - Up * 1.18f + breeze, plots[(i + n) % 6].paint, .61f);
                }
                prev = v;
            }
        }
    }
}

void Glade::grove() const
{
    // Tapering evergreens at the back of the glade frame the rooftops.
    // Their uneven spacing also leaves approaches from the east and west.
    for (int n = -14; n <= 14; ++n) {
        float a = n * .144f;
        if (std::abs(std::abs(a) - Pi / 2) < .18f) continue;
        auto tree = center + forward(a) * (60 + 4 * std::cos(2.4f * n));
        if (!r.visible(tree + Up * 8, 11)) continue;
        float h = 11 + 5 * std::cos(n * 1.81f);
        float rise = clearance(tree, 3.66f, h + 2);
        if (!rise) continue;
        r.disc(tree + Up * .07f, 3.9f, 2.9f, Inkwood, 119);
        tree -= Up * ((1 - rise) * (h + 2));
        tier(tree, 0, 3, .65f, .49f, Bark, .24f, 6);
        for (int j = 0; j < 3; ++j) {
            float width = 2.2f + .12f * h - .61f * j;
            auto color = n % 3 ? 0x087e77 : 0x168851;
            tier(tree, 1.68f + j * .23f * h, h * .52f, width, 0, mix(color, Lime, j * .24f), .18f, 7);
        }
        if (detail) {
            auto hedge = tree + right(a) * 3.75f;
            r.orb(hedge, { 2.12f, 1.66f, 2.24f }, 0x789d32, 6, 4);
            r.orb(hedge + South * 1.37f + Up * 1.15f, { .61f, .61f, .61f }, Coral, 5, 3, .49f);
        }
    }
}

void Glade::willow() const
{
    Vec3 p = center - South * 17;
    if (!r.visible(p + Up * 15, 24)) return;
    float rise = clearance(p, 3.6f, 20);
    if (!rise) return;
    p -= Up * (36 * (1 - rise));
    auto fork = p + Up * 9 - East * 1.8f;
    auto crown = p + Up * 20 + East * 1.5f;
    r.pole(p - Up, fork, 3.4f, 2, Inkwood, 10, .38f);
    r.pole(fork, crown, 2.1f, .92f, Bark, 9, .36f);
    // A blossom canopy on rising, forked limbs with trailing strings of stars.
    for (int n = 0; n < 11; ++n) {
        float a = n * 2.4f, phase = t + n * 4.17f;
        Vec3 d = forward(a), x = right(a);
        auto knee = fork + d * (4 + n % 3) + Up * (2 + n * .67f);
        auto bud = p + d * (12 - n * .58f) + Up * (15 + n * .95f) + x * (.35f * std::sin(phase));
        r.pole(fork, knee, 1.4f, .82f, 0x71395d, 7, .37f);
        r.pole(knee, bud, .92f, .37f, Bark, 6);
        Color hue = n % 2 ? 0xff648f : 0xe53e90;
        r.orb(bud, { 6.5f, 4.5f, 5.6f }, hue, 8, 5, .43f, a);
        r.orb(bud + Up * 2.4f, { 5.2f, 3.4f, 5.3f }, 0xffb8b1, 8, 4, .53f);
        if (!detail) continue;
        r.pole(p + Up * 2.9f, p + d * 6, 1.3f, .2f, Inkwood, 6);
        for (int j = -1; j <= 1; ++j) {
            Vec3 hook = bud + d * 4 + x * (j * 2);
            Vec3 end = hook - Up * (7 + (n + j) % 4) + x * (.85f * std::sin(phase + j));
            r.pole(hook, end, .12f, .05f, 0xf96aa6, 4, .62f);
            if (!j)
                lantern(end, .87f, 0xffce56);
            else
                for (int k = 0; k < 3; ++k) {
                    auto v = end + (hook - end) * (k * .2f);
                    r.orb(v, { .24f, .69f, .24f }, k == 0 ? Gold : 0xffb2ec, 5, 3, .84f);
                }
        }
    }
    // Threads of amber sap curl up the trunk towards the illuminated crown.
    if (detail) {
        for (int strand = 0; strand < 2; ++strand) {
            Vec3 prev;
            for (int i = 0; i <= 25; ++i) {
                float u = i / 25.f;
                auto spine = u < .5f ? p + (fork - p) * (2 * u) : fork + (crown - fork) * (2 * u - 1);
                auto v = spine + forward(strand * Pi + u * 9) * (3.64f - u * 2.45f);
                if (i) r.pole(prev, v, .12f, .12f, Gold, 4, .9f);
                if (i % 3 == 0) r.sparkle(v, Amber, 1.4f, 202);
                prev = v;
            }
        }
        for (int j = 0; j < 8; ++j) {
            float a = j * 2.4f;
            auto star = p + forward(a) * (17.21f - .78f * j) + Up * (16.43f + j + .77f * std::sin(t + a));
            r.sparkle(star, Ivory, 2.3f, 215, true);
        }
    }
    // Blossom mist and a slow spiral of fireflies, locked to the animation clock.
    for (int n = 0; n < (detail ? 78 : 16); ++n) {
        float u = std::fmod(t * .093f + n * .618f, 1.f);
        float a = 2.4f * n + t * .21f;
        auto v = p + forward(a) * (9 + 7 * std::cos(n * 7.3f)) + Up * (2 + 23 * u);
        float radius = (1 - std::abs(u * 2 - 1)) * (n % 4 ? .6f : 1.31f);
        r.sparkle(v, n % 2 ? Gold : Ivory, radius, 218, n % 4 == 0);
    }
}

void Glade::lodge(Vec3 p) const
{
    tier(p, 0, 7, 7.2f, 7.2f, Pearl);
    tier(p, 6.7f, .8f, 9, 9.5f, Inkwood);
    tier(p, 7.5f, 4, 9.6f, 5, Rose);
    tier(p, 11.5f, 4, 5.4f, 1, 0xe52e69);
    tier(p, 15.4f, .7f, 1.2f, .6f, Gold);
    auto stack = p + East * 4.8f;
    tier(stack, 8, 6, 1.25f, 1, Bark, .2f, 6);
    tier(stack, 14, .9f, 1.46f, 1.4f, Inkwood);
    if (!detail) return;
    for (int k = 0; k < 5; ++k) {
        float u = std::fmod(t * .32f + k * .2f, 1.f);
        float size = std::sin(Pi * u) * 1.34f;
        r.orb(stack + Up * (15 + 8 * u) + East * (6 * u * u), Vec3 { 1, 1, 1 } * size, Pearl, 6, 4, .51f);
    }
    for (int k = 0; k < 12; ++k) {
        Vec3 d = forward((k + .5f) * Pi / 6);
        auto v = p + d * 7.08f;
        auto x = cross(d, Up);
        panel(v + Up * 3.7f, x * 1.31f, Up * 1.72f, Bark);
        panel(v + Up * 3.7f + d * .08f, x, Up * 1.34f, Gold, .91f);
        tier(p + forward(k * Pi / 6) * 7.1f, 0, 7, .27f, .29f, Bark);
    }
    r.orb(p + South * 7.36f + Up * 2.6f, { 1.8f, 2.84f, .81f }, Inkwood);
    r.orb(p + South * 7.8f + Up * 2.4f, { 1.46f, 2.53f, .5f }, 0x169a91);
    lantern(p + South * 8 + Up * 5.87f, .65f, Gold);
}

void Glade::orchard(Vec3 p) const
{
    for (int i = 0; i < 5; ++i) {
        Vec3 trunk = p + forward(2 * Pi * i / 5) * 6.55f;
        tier(trunk, 0, 5, .63f, .33f, Bark);
        auto c = trunk + Up * (5.3f + i % 3);
        r.orb(c, { 3.14f, 3.13f, 3 }, i % 2 ? 0x178965 : 0x78c737, 7, 5, .29f);
        r.orb(c + Up * 1.9f, { 2.4f, 2, 2.41f }, 0xbbdf37, 7, 4, .35f);
        for (int j = 0; j < 7; ++j) {
            auto fruit = c + forward(j * 2.4f) * 2.97f + Up * std::sin(t * 1.6f + j);
            r.orb(fruit, { .61f, .74f, .63f }, j % 2 ? 0xff4a37 : Amber, 6, 4, .52f);
        }
    }
    if (!detail) return;
    for (int i = 0; i < 3; ++i) {
        auto pos = p + East * ((i - 1) * 2.3f) + South * 9;
        tier(pos, 0, 1.54f, .93f, 1.13f, 0xba6931, .2f, 7);
        tier(pos, 1.29f, .2f, 1.23f, 1.23f, Gold);
        r.orb(pos + Up * 1.6f, { .93f, .42f, .91f }, i % 2 ? Amber : Rose);
    }
}

void Glade::windmill(Vec3 p) const
{
    tier(p, 0, 14, 5.8f, 3.7f, Pearl);
    tier(p, 4, .62f, 5.85f, 5.85f, Bark);
    tier(p, 13.6f, .75f, 5.7f, 5.71f, Inkwood);
    tier(p, 14.35f, 6.1f, 6.24f, .3f, 0x149c96);
    if (detail) {
        for (int i = 0; i < 6; ++i) {
            auto wall = p + forward(i * Pi / 3) * 4.87f;
            r.orb(wall + Up * 7.25f, { .73f, 1.45f, .73f }, 0xffbb32, 7, 4, .97f);
            r.sparkle(wall + Up * 7.25f, Amber, 1.96f, 159);
        }
        r.orb(p + South * 5.49f + Up * 1.53f, { 1.36f, 2.53f, .85f }, Inkwood);
    }
    auto hub = p + South * 6.32f + Up * 12.75f;
    r.pole(hub - South * 3, hub + South * .45f, 1.16f, 1.19f, Bark);
    for (int i = 0; i < 4; ++i) {
        float a = i * Pi / 2 + .66f * t;
        auto d = East * std::sin(a) + Up * std::cos(a), side = cross(South, d);
        auto end = hub + d * 10;
        r.pole(hub, end, .22f, .17f, Bark);
        panel(hub + d * 6.3f + side * 1.53f, side * 1.45f, d * 3.52f, Gold, .69f);
        for (int j = 0; j < 4; ++j)
            panel(hub + d * (3.4f + j * 2.06f) + side * 1.53f + South * .04f, side * 1.45f, d * .45f, Ivory);
    }
    r.orb(hub + South * .68f, { 1.4f, 1.4f, .9f }, Rose);
}

void Glade::bath(Vec3 p) const
{
    tier(p, 0, 1.5f, 8.7f, 8.6f, Inkwood, .21f, 18);
    tier(p, 1.48f, .4f, 8.93f, 8.94f, Pearl, .35f, 18);
    tier(p, 1.86f, .12f, 7.82f, 7.82f, Pool, .73f, 18);
    auto source = p - South * 6;
    for (int sign : { -1, 1 }) {
        auto column = source + East * (sign * 4);
        tier(column, 0, 8, .56f, .42f, Bark);
        if (detail) lantern(column + Up * 5.16f + South * .93f, .8f, Gold);
    }
    tier(source, 7.64f, .3f, 6.3f, 6.7f, Gold);
    tier(source, 7.94f, 1.89f, 6.7f, 3.6f, 0x158ea4);
    tier(source, 9.83f, 2.74f, 4.2f, .34f, Mint);
    tier(source, 11.9f, 1.77f, .22f, .21f, Gold);
    if (!detail) return;
    for (int n = 0; n < 12; ++n) {
        Vec3 pivot = p + forward(n * 2.4f) * (2 + n % 5) + Up * 2;
        float u = std::fmod(t * .49f + n * .3741f, 1.f);
        auto v = pivot + Up * (u * 4.8f) + East * (.61f * std::sin(t + n));
        float radius = .46f * std::sin(Pi * u);
        r.orb(v, Vec3 { 1, 1, 1 } * radius, 0xadffff, 7, 4, .66f);
        r.sparkle(v + Up * radius, Ivory, radius * 1.7f, 160);
        panel(pivot + Up * .05f, East * (.86f + .43f * std::cos(t * 3 + n)), South * .12f, Ivory, .84f);
    }
}

void Glade::observatory(Vec3 p) const
{
    tier(p, 0, 10, 6, 5, Violet);
    for (int i = 0; i < 8; ++i) {
        auto d = forward(i * Pi / 4);
        tier(p + d * 5.7f, 0, 10, .43f, .5f, Gold, .66f);
        auto window = p + forward((i + .5f) * Pi / 4) * 5.25f + Up * 5.6f;
        r.orb(window, { .87f, 1.64f, .88f }, Aqua, 6, 4, .91f);
    }
    tier(p, 9.86f, .69f, 7.64f, 7.63f, Inkwood);
    r.orb(p + Up * 10.61f, { 6.72f, 6.9f, 6.72f }, 0x382894, 12, 7, .33f);
    tier(p, 10.52f, .45f, 7.77f, 7.76f, Gold, .74f);
    // A brass telescope scans the horizon above the dome.
    Vec3 d = normalized(forward(2.23f + .68f * std::sin(t * .37f)) + Up * .69f);
    auto root = p + Up * 13.4f;
    r.pole(root, root + d * 10, 1.22f, 2, Amber, 9, .49f);
    r.pole(root + d * 9, root + d * 10.16f, 2.3f, 2.35f, Inkwood, 9);
    r.pole(root + d * 10.14f, root + d * 10.23f, 1.86f, 1.83f, Aqua, 9, .9f);
    auto star = p + Up * (23.7f + std::sin(t));
    tier(star, -2.7f, 2.7f, 0, 1.7f, Amber, .85f, 6);
    tier(star, 0, 2.7f, 1.7f, 0, Ivory, .96f, 6);
    r.sparkle(star, Gold, 6, 235, true);
    if (!detail) return;
    for (int i = 0; i < 4; ++i) {
        float a = t + i * Pi * .5f;
        auto moon = star + forward(a) * 4.5f + Up * (2.35f * std::cos(a));
        r.orb(moon, { .67f, .67f, .67f }, i % 2 ? Aqua : Gold, 6, 4, .86f);
        r.sparkle(moon, Aqua, 1.48f, 187);
    }
}

void Glade::concert(Vec3 p) const
{
    tier(p, .08f, 1.31f, 9, 8.4f, Inkwood);
    tier(p, 1.39f, .33f, 8.4f, 8.39f, Gold);
    tier(p, 1.72f, .2f, 7.68f, 7.68f, 0x82357f);
    // A horseshoe of organ pipes, lit in sequence with the rising notes.
    for (int i = -6; i <= 6; ++i) {
        auto foot = p + forward(i * Pi / 12) * 7.2f;
        float h = 17 - std::abs(i) * 1.42f;
        float flash = .5f + .5f * std::sin(3.82f * t + i);
        tier(foot, 0, h, .86f, .87f, i % 2 ? Rose : 0xac3ab3, .21f + .4f * flash);
        tier(foot, h - .24f, 1.41f, .8f, 1.17f, Amber, .41f + .4f * flash);
        tier(foot, h + 1.16f, .08f, .87f, .87f, Inkwood);
        tier(foot, 2, .9f + flash * 3, .89f, .89f, i % 2 ? Gold : Aqua, .81f);
    }
    for (int i = 0; i < 3; ++i) {
        float u = std::fmod(.26f * t + i / 3.f, 1.f);
        auto note = p + Up * (4 + 13 * u) + East * ((i - 1) * 4.8f + std::sin(t + i));
        auto stem = note + East * .99f;
        auto color = i % 2 ? Aqua : Gold;
        r.orb(note, { 1.21f, .87f, .72f }, color, 7, 4, .91f);
        tier(stem, 0, 3.76f, .18f, .18f, color, .87f);
        r.face(stem + Up * 3.76f, stem + Up * 2.26f, stem + Up * 2.4f + East * 2, color, .91f);
        r.sparkle(note, color, 2.1f, 189);
    }
}

// Small mosaics on the empty foundations preview the future landmarks.
void Glade::emblem(Vec3 p, int index, Color color) const
{
    auto line = [&](float ax, float ay, float bx, float by, float w) {
        r.pole(p + East * ax + South * ay, p + East * bx + South * by, w, w, color, 6, .69f);
    };
    switch (index) {
    case 0: // Roof and chimney
        line(-5, 0, 0, -4, .62f);
        line(0, -4, 5, 0, .62f);
        line(3, -1, 3, -4, .56f);
        for (int i : { -1, 1 }) {
            line(i * 3.55f, -.77f, i * 3.55f, 4, .54f);
            line(i * 3.55f, 4, i * 1.1f, 4, .53f);
        }
        break;
    case 1: // Pair of leaves
        r.orb(p + East * 1.5f, { 1.84f, .43f, 3.36f }, color, 8, 4, .54f, .72f);
        r.orb(p - East * 2, { 1.49f, .43f, 2.65f }, color, 8, 4, .54f, -.72f);
        line(0, 1, 0, 4, .45f);
        break;
    case 2: // Four windmill vanes
        for (int i = 0; i < 4; ++i) {
            float a = (i + .5f) * Pi * .5f;
            auto tip = p + forward(a) * 5.1f;
            r.face(p, tip + right(a), tip - right(a) * 1.75f, color, .64f);
        }
        tier(p, 0, .33f, 1.15f, 1.15f, Gold, .52f);
        break;
    case 3: // Spring water
        for (int i = -1; i <= 1; ++i) {
            float z = i * 2.6f;
            for (int j = -3; j < 3; ++j)
                line(j * 1.61f, z + .65f * std::sin(j * 1.56f), (j + 1) * 1.61f,
                    z + .65f * std::sin((j + 1) * 1.56f), .48f);
        }
        break;
    case 4: // Five-pointed star
        for (int i = 0; i < 5; ++i) {
            float a = i * 2 * Pi / 5;
            r.face(p + forward(a) * 5.68f, p + forward(a - .63f) * 2.19f, p + forward(a + .63f) * 2.19f,
                color, .55f);
        }
        tier(p, 0, .13f, 2.12f, 2.12f, color, .54f);
        break;
    case 5: // Paired notes
        line(-1.44f, 2, -1.44f, -3.4f, .49f);
        line(-1.44f, -3.4f, 3.8f, -4.5f, .66f);
        line(3.8f, -4.5f, 3.8f, 1, .49f);
        r.orb(p + Vec3 { 2.5f, 0, 1.5f }, { 1.77f, .42f, 1.24f }, color, 8, 4, .52f);
        r.orb(p + Vec3 { -2.75f, 0, 2.6f }, { 1.77f, .42f, 1.24f }, color, 8, 4, .52f);
        break;
    }
}

void Glade::plot(int index, bool built) const
{
    auto& lot = plots[index];
    Vec3 p = center + lot.site;
    if (!r.visible(p + Up * 11, 21)) return;
    tier(p, -.35f, .45f, 11.5f, 11.47f, Inkwood, .25f, 18);
    tier(p, .1f, .12f, 11.26f, 11.23f, built ? Gold : lot.paint, .51f, 18);
    tier(p, .22f, .09f, 10.56f, 10.54f, built ? 0xd8845b : Pearl, .28f, 18);
    p += Up * .31f;
    if (!built) {
        // Survey stakes outline the future roof and a small flag identifies
        // the plot by its matching compass colour.
        if (!detail) return;
        for (int i = 0; i < 8; ++i) {
            auto peg = p + forward(i * Pi / 4) * 7;
            tier(peg, 0, 1.25f, .23f, .22f, Bark);
            tier(peg, 1.23f, .31f, .27f, .27f, lot.paint, .51f);
        }
        auto mast = p - South * 6 - East * 1.86f;
        tier(mast, 0, 8.4f, .19f, .16f, Inkwood);
        auto point = mast + Up * 8;
        Vec3 tail = point + East * 4.61f + South * (.74f * std::sin(t * 3 + index)) - Up * 1.53f;
        r.face(point, point - Up * 3, tail, lot.paint, .66f);
        lantern(point + Up, .71f, Gold);
        emblem(p + Up * .055f, index, lot.paint);
        return;
    }
    constexpr float height[] { 18, 12, 24, 14, 26, 22 };
    float f = clearance(p, 9.45f, height[index]);
    if (!f) return;
    p -= Up * ((1 - f) * height[index]);
    switch (index) {
    case 0: lodge(p); break;
    case 1: orchard(p); break;
    case 2: windmill(p); break;
    case 3: bath(p); break;
    case 4: observatory(p); break;
    case 5: concert(p); break;
    }
}

void Glade::parade(const Evercoil& g) const
{
    // Cousins from each biome follow separate concentric tracks. Pausing
    // or opening the map does not change which residents appear.
    for (int i = 0; i < RegionCount; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (!(g.rescued[i] & (1u << j))) continue;
            float phase = i * Pi / 6 + j * 1.3f;
            float a = phase + t * (j == 1 ? -.25f : .37f);
            // After construction the older siblings gather at their own
            // landmark while the first-born keep dancing on the plaza.
            int site = i % int(plots.size());
            float hop = std::max(0.f, std::sin(phase * 3 + t * 4.2f));
            auto foot = center + forward(a) * (6.63f + j * 2.98f) + Up * .47f;
            if (j && g.built(site)) {
                a = phase + j * Pi / 2 + t * (j == 1 ? -.21f : .29f);
                foot = center + plots[site].site + forward(a) * (j == 1 ? 11.52f : 13.67f);
                foot.y += .16f;
            }
            if (!r.visible(foot + Up, 2.4f)) continue;
            r.disc(foot, .88f, .62f, Inkwood, 148);
            auto nose = right(a) * (j == 1 ? -1.f : 1.f);
            starCub(r, foot + Up * (.89f * hop), Up, nose, i, 1.12f, t + phase, .43f);
        }
    }
}
} // namespace

void drawSanctuary(Raster& r, Vec3 player, float t, const Evercoil& g)
{
    Vec3 center = nearRange(Haven, player);
    if (rangeDistance(player, center) > 490) return;
    center.y = landHeight(center.x, center.z);
    if (!r.visible(center + Up * 12, 80)) return;

    Glade glade { r, player, center, t, distance(center, r.eye) < 196 };
    if (distance(center, r.eye) < 290) glade.grove();
    glade.willow();
    if (glade.detail) glade.plaza(g.buildings);
    for (int i = 0; i < int(plots.size()); ++i)
        glade.plot(i, g.built(i));
    if (glade.detail) glade.parade(g);
}
} // namespace snakecraft::wild
