#include "FlightFX.hpp"

namespace snakecraft::wild {
namespace {
constexpr Color Mint = 0x5cffee, Pearl = 0xfffcea, Nectar = 0xffbd36;

void gem(Raster& r, Vec3 p, Vec3 axis, float size, Color c)
{
    Vec3 tip = p + axis * size, tail = p - axis * size;
    auto side = normalized(cross(axis, r.aim)) * (.53f * size);
    Vec3 mid = p - r.aim * (.43f * size);
    r.face(p - side, tip, mid, Pearl, 1);
    r.face(tip, p + side, mid, c, .92f);
    r.face(mid, p + side, tail, mix(c, Ink, .26f), .85f);
    r.face(tail, p - side, mid, c, 1);
}

void arch(Raster& r, const RushGate& gate, int index, bool final, float t)
{
    const bool active = index == 0;
    Vec3 x = right(gate.yaw), z = forward(gate.yaw);
    const float radius = gate.radius;
    auto point = [&](float angle, float dr = 0.f, float depth = 0.f) {
        return gate.center + (x * std::sin(angle) + Up * std::cos(angle)) * (radius + dr) + z * depth;
    };
    auto core = active ? Pearl : Mint;
    auto edge = active ? Nectar : 0x2384b1;
    const int pieces = active ? 48 : 24;
    for (int i = 0; i < pieces; ++i) {
        float a = i * 2 * Pi / pieces, b = (i + 1) * 2 * Pi / pieces;
        Vec3 p = point(a), q = point(b);
        if (p.y < ground(p.x, p.z) - .5f) continue;
        r.pole(p, q, active ? .075f : .047f, active ? .075f : .047f, core, 6, 1);
        if (active || i % 3 != 2) {
            float width = active ? .133f : .072f;
            r.pole(point(a, .155f), point(b, .155f), width, width, i % 6 == 0 ? 0x632452 : edge, 6, .67f);
        }
        if (active && i % 3 == 0) {
            r.sparkle(p, edge, .92f, 149);
            if (i % 6 == 0) gem(r, point(a, .17f, -.15f), normalized(p - gate.center), .34f, Mint);
        }
    }
    // Swept enamel feathers at each shoulder of the active gate.
    if (active) {
        for (float side : { -1.f, 1.f }) {
            for (int k = 0; k < 3; ++k) {
                float a = side * (1.05f + k * .134f);
                Vec3 root = point(a, .15f), base = point(a + side * .176f, .19f);
                Vec3 tip = root + x * (side * (1.27f - .21f * k)) + Up * (.52f - .10f * k);
                auto ridge = (root + base) * .46f + tip * .08f - z * .115f;
                r.face(root, ridge, tip, Pearl, 1);
                r.face(ridge, base, tip, k == 0 ? Nectar : Mint, .86f);
                r.pole(root, base, .128f, .111f, 0xf59320, 6, .54f);
            }
        }
        for (int k = 0; k < 12; ++k) {
            float a = k * Pi / 6 + t * .93f;
            r.sparkle(point(a, .42f), Gold, .18f, 196, true);
        }
        float y = .18f + .15f * std::sin(t * 4);
        auto p = point(0, y + .36f);
        gem(r, p, Up, .51f, final ? 0xff75bc : Mint);
        r.sparkle(p, final ? 0xff85f1 : Mint, 1.1f, 155);
        // The centre bonus is intentionally small to keep the next gate in view.
        auto center = gate.center;
        gem(r, center, Up, .28f, Mint);
        r.sparkle(center, Mint, .74f, 172, true);
    }
}

void ghostSnake(Raster& r, const FlightRecord& ghost, float stamp, Vec3 player)
{
    if (stamp <= 0 || stamp >= ghost.seconds || stamp * FlightRecord::SampleRate >= ghost.samples.size())
        return;
    Vec3 head = ghost.position(stamp);
    if (!r.visible(head, 7.f) || distance(player, head) < 1.25f) return;
    Vec3 f = normalized(head - ghost.position(stamp - .12f));
    Vec3 x = normalized(cross(f, Up));
    r.orb(head, { .42f, .38f, .42f }, 0x9efbff, 12, 6, 1);
    for (float side : { -1.f, 1.f })
        r.orb(head + x * (.27f * side) + f * .218f + Up * .13f, { .095f, .13f, .08f }, 0x134376, 7, 5, 1);
    auto prev = head;
    for (int i = 1; i <= 16; ++i) {
        auto p = ghost.position(stamp - .052f * i);
        float w = (17 - i) * .014f;
        if (distance(prev, p) > .005f) r.pole(prev, p, w + .014f, w, i % 4 == 0 ? 0xb6ffff : 0x489dff, 6, 1);
        if (i % 3 == 0) r.sparkle(p, Mint, .87f, 139);
        prev = p;
    }
    gem(r, head + Up * .91f, Up, .26f, Mint);
    r.sparkle(head, Mint, 1.1f, 150);
}
} // namespace

void drawCourse(Raster& r, const SkyRush& race, const FlightRecord* ghost, Vec3 player, float time)
{
    int count = int(race.gates.size());
    for (int i = race.passed; i < std::min(count, race.passed + 4); ++i) {
        const auto& gate = race.gates[i];
        if (r.visible(gate.center, gate.radius + 2)) arch(r, gate, i - race.passed, i == count - 1, time);
        if (i + 1 == count || i > race.passed + 1) continue;
        // Gold directional arrows follow the surface between gates.
        auto line = race.gates[i + 1].center - gate.center;
        auto dx = normalized(cross(line, Up));
        auto f = normalized(Vec3 { line.x, 0, line.z });
        for (float t : { .31f, .52f, .73f }) {
            Vec3 p = gate.center + line * t;
            p.y = ground(p.x, p.z) + .18f;
            for (float s : { -1.f, 1.f }) {
                Vec3 a = p + dx * (.58f * s) - f * .41f;
                a.y = ground(a.x, a.z) + .18f;
                r.pole(p, a, .077f, .019f, i == race.passed ? Gold : Mint, 5, .92f);
            }
        }
    }
    if (ghost) ghostSnake(r, *ghost, race.elapsed, player);
}

void drawWake(Raster& r, const Survival& g, float t, bool boosted)
{
    bool active = g.dashRemaining > 0 || boosted;
    if (!active && g.frenzy <= 0) return;
    auto c = active ? Mint : Gold;
    for (float s : { -1.f, 1.f }) {
        Vec3 prev;
        int count = std::min(int(g.body.size()), 13);
        for (int i = 0; i < count; ++i) {
            auto v = normalized(cross(g.body[std::max(i - 1, 0)] - g.body[std::min(count - 1, i + 1)], Up));
            float u = float(i) / count;
            auto p =
                g.body[i] + v * (s * (.82f - .32f * u)) + Up * (.12f + .22f * std::cos(u * 5 - t * 8 + s));
            float w = .091f * (1 - u);
            if (i > 0) r.pole(prev, p, w + .009f, w, i % 4 ? c : Pearl, 6, 1);
            if (i % 2 == 0) r.sparkle(p, c, .74f, 160, i % 4 == 0);
            prev = p;
        }
    }
    if (g.frenzy > 0) {
        for (int j = 0; j < 9; ++j) {
            float a = t * 2.4f + 2 * Pi * j / 9;
            auto p = g.head() + forward(a) * 1.57f + Up * (.91f + .47f * std::sin(a * 3));
            gem(r, p, Up, .127f, Gold);
            r.sparkle(p, Gold, .42f, 141);
        }
    }
}
} // namespace snakecraft::wild
