#include "Island.hpp"
#include "Creatures.hpp"
#include "Evolution.hpp"
#include "Nova.hpp"
#include "Settlements.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

namespace snakecraft::wild {
namespace {

float sq(float f)
{
    return f * f;
}
float smooth(float t)
{
    t = clamp01(t);
    return t * t * (3 - 2 * t);
}
float trail(float x, float z)
{
    // The main causeway leads straight to the capital. Two smaller roads
    // branch off to Petalwick and Frostcoil.
    float d = std::abs(x);
    for (int i : { 1, 2 }) {
        Vec3 along = Towns[i].at();
        along.y = 0;
        Vec3 v { x, 0, z };
        float t = clamp01(dot(v, along) / dot(along, along));
        d = std::min(d, length(v - t * along));
    }
    return d;
}
Vec3 onGround(float x, float z)
{
    return { x, ground(x, z), z };
}
float flatDistance(Vec3 a, Vec3 b)
{
    return std::sqrt(sq(a.x - b.x) + sq(a.z - b.z));
}
// The two groves flank the opening trail, so the player can navigate by colour.
float frost(Vec3 p)
{
    return smooth((p.x - 9 + 2.6f * std::sin(p.z * .23f)) / 8);
}
float bloom(Vec3 p)
{
    return smooth((-p.x - 8 - 3.5f * std::cos(p.z * .2f)) / 8);
}
int styleAt(Vec3 p)
{
    return std::abs(int(p.x * 23 + p.z * 31));
}
}

Island::Island(Canvas& canvas)
    : r(canvas)
{
    // Cache the irregular triangular ground and tiny plants. Each hill is
    // sampled with the very same function that carries the snake's spine.
    std::mt19937 rng(2846);
    auto next = [&] { return (rng() % 10000) * .0001f; };
    constexpr int half = 42;
    Vec3 row[half * 2 + 1] { };
    for (int j = -half; j <= half; ++j) {
        Vec3 old { }, diag { };
        for (int i = -half; i <= half; ++i) {
            Vec3 pt = onGround(i + .55f * (next() - .5f), j + .55f * (next() - .5f));
            Vec3 before = row[i + half];
            if (j > -half && i > -half && pt.y > -1.8f) {
                auto patch = [&](Vec3 a, Vec3 b, Vec3 c) {
                    Vec3 p = (a + b + c) / 3;
                    float wave = .25f * std::sin(p.x * .43f + p.z * .11f) + .17f * std::cos(p.z * .56f);
                    Color meadow = mix(0x24824b, 0xa4cd50, .52f + wave + .18f * (next() - .5f));
                    float path =
                        clamp01(1.46f + .24f * std::cos(p.z * 1.75f) + next() * .38f - trail(p.x, p.z));
                    Color base = mix(meadow, 0xeeb875, path * .83f);
                    base = mix(base, mix(0x7ba988, 0xe7b3af, .5f + wave), bloom(p));
                    base = mix(base, mix(0xb4e7fb, 0xf3f6ff, .51f + wave), frost(p));
                    float edge = (flatDistance(p, { }) - 34.8f) * .51f + next() * .4f;
                    base = mix(base, mix(0xe1a76c, 0xffde8f, next()), edge);
                    int town = townAt(p);
                    if (town >= 0) {
                        Color paving[] = { 0xf6d290, 0xffdbb4, 0xd7edf2 };
                        float d = flatDistance(p, Towns[town].at());
                        bool ring = std::abs(d - 4.7f) < .29f || std::abs(d - 8.7f) < .33f;
                        auto stone = ring ? 0x766577 : paving[town];
                        base = mix(stone, 0x503148, .04f + .13f * std::abs(std::sin(i * 5.f + j * 47.f)));
                    }
                    ground_.push_back({ a, b, c, base });
                };
                patch(diag, before, pt);
                patch(diag, pt, old);
            }
            old = pt;
            diag = before;
            row[i + half] = pt;
        }
    }
    for (int i = 0; i < 6900; ++i) {
        auto point = onGround(next() * 74 - 37, next() * 74 - 37);
        if (townAt(point) >= 0 || flatDistance(point, { }) > 36 || trail(point.x, point.z) < 1.1f) continue;
        int type = next() * 100;
        herbs_.push_back({ point, .1f + next() * .24f, next() * 2 * Pi, type });
    }
}

float Island::nightLevel(float phase)
{
    return smooth((phase - 39.f) / 9.f) * smooth((75.f - phase) / 6.f);
}

void Island::sky()
{
    // Distant sun and moon, cloud banks and overlapping ridges around the island.
    r.aurora(time_);
    Vec3 sun = r.eye + Vec3 { 33, 20 - 13 * r.dusk, -111 };
    if (r.darkness > .5f) sun.y += 8;
    if (preview_) sun = r.eye + Vec3 { 60, 20.9f, -108 };
    Color gold = r.darkness > .5f ? 0xd9f6ff : 0xfff8bd;
    float radius = preview_ ? 6.8f : 6.f;
    r.orb(sun, { radius, radius, radius }, gold, 24, 14, 1);
    r.sparkle(sun + normalized(r.eye - sun) * radius, gold, 24, 165);
    std::mt19937 skySeed(417);
    auto rnd = [&] { return float(skySeed() % 1000) * .001f; };
    if (r.darkness > .25f) {
        for (int i = 0; i < 12; ++i) {
            float age = std::fmod(time_ * .66f + i * .38197f, 2.6f);
            if (age > 1) continue;
            auto azimuth = i * Pi / 6.f;
            auto trail = normalized(Up * .52f + right(azimuth));
            Vec3 center = r.eye + forward(azimuth) * 96.f + Up * 38.f - trail * (age * 45.f);
            float strength = std::sin(age * Pi) * r.darkness;
            r.sparkle(center, 0xffecbf, 3.f, int(244 * strength), true);
            for (int j = 1; j < 23; ++j)
                r.sparkle(center + trail * (j * .47f), 0x9aefff, 1.f, int((1.f - j / 23.f) * 101 * strength));
        }
        for (int i = 0; i < 400; ++i) {
            float angle = rnd() * 2 * Pi;
            auto v = r.eye + forward(angle) * 95 + Up * (rnd() * 46);
            float radius = .6f + rnd() * 1.4f;
            if (r.visible(v, 1)) r.sparkle(v, 0xcff4ff, radius, int(255 * r.darkness), true);
        }
        // The horizon must stay fixed across nightfall, independent of the stars.
        skySeed.seed(417);
    }
    for (int i = 0; i < 25; ++i) {
        Vec3 base = r.eye + forward(i * 2.4f + .002f * time_) * 103 + Up * (8 + rnd() * 26);
        Color white = mix(0xfff9e1, 0x3d4770, r.darkness);
        if (!r.visible(base, 17) || (preview_ && i % 3 != 0)) continue;
        for (int j = -2; j <= 2; j++)
            r.orb(base + r.side * (j * 4.f) + Up * (2.f - std::abs(j)),
                { 6.f, 1.9f + .87f * (2 - std::abs(j)), 5.f }, white, 7, 4, .78f);
    }
    for (int i = 0; i < 54; ++i) {
        float a = i * 2.4f;
        float h = (i % 2 == 0 ? 7.f : 12.f) + rnd() * 10;
        float size = 10 + rnd() * 11;
        Vec3 base = forward(a) * (i % 2 == 0 ? 76.f : 92.f);
        Vec3 peak = base + Up * h + right(a) * (rnd() * 8 - 4);
        Color rock = i % 2 ? 0x60749e : 0x3e778f;
        if (!r.visible(base + Up * h * .5f, size + 10)) continue;
        Vec3 prev { }, last { };
        for (int j = 0; j <= 9; ++j) {
            Vec3 edge = base + forward(j * 2 * Pi / 9) * size - Up * 3;
            Vec3 snowline = peak + (edge - peak) * (.16f + .14f * (j % 2));
            if (j) {
                r.face(peak, snowline, last, h > 14 ? 0xf6f6ff : rock);
                r.face(edge, snowline, last, rock);
                r.face(edge, last, prev, rock);
            }
            prev = edge;
            last = snowline;
        }
    }
    for (int j = 0; j < 62; ++j) {
        float a = j * 2 * Pi / 62;
        Vec3 p = forward(a) * (59 + 4 * std::sin(j * .7f)) - Up * 2;
        if (!r.visible(p, 14)) continue;
        float h = 6 + 2 * std::sin(a * 7) + 3 * std::cos(a * 4);
        r.pole(p, p + Up * h, 11, 3, 0x306a67, 7);
        for (int i = 0; i < 4; ++i) {
            Vec3 q = p + Up * (h - 1) + right(a) * (i - 2.f);
            r.pole(q, q + Up * (2.5f + 1.8f * std::cos(i * 1.f + j)), 1.2f, 0, 0x1a5e58, 5);
        }
    }
}

void Island::landscape()
{
    for (const auto& tri : ground_) {
        if (r.visible(tri.a, 2)) r.face(tri.a, tri.b, tri.c, tri.color);
    }
    for (int i = 0; i < 92; ++i) {
        Vec3 a = forward(2 * Pi * i / 92), b = forward(2 * Pi * (i + 1) / 92);
        for (int k = 0; k < 10; ++k) {
            float d = 36 + 3 * k;
            if (!r.visible(a * d, 6)) continue;
            auto tint = mix(0x41dfc7, 0x227aae, k / 5.f + .08f * std::sin(time_ + i + k));
            r.face(a * d, b * d, b * (d + 3), tint);
            r.face(a * d, b * (d + 3), a * (d + 3), tint);
            if (k < 3) {
                float f = d + 1.5f + .6f * std::sin(time_ * 1.7f + i * .9f);
                Vec3 p = a * f + Up * .045f;
                r.face(p, p + a * .14f, p + (b - a) * f * .66f, 0xb4fff9);
            }
        }
    }
}

void Island::foliage()
{
    for (const auto& herb : herbs_) {
        auto p = herb.pos;
        if (!r.visible(p, .8f)) continue;
        float d = distance(r.eye, p);
        if (d > 32 || (d > 19 && herb.type < 53)) continue;
        float s = herb.size, a = herb.angle;
        Vec3 x = right(a) * s, z = forward(a) * s;
        if (frost(p) > .5f && herb.type < 95) {
            if (herb.type % 7 == 0) r.face(p - x, p + x, p + Up * s * 1.43f + z, 0x6386ad);
            continue;
        }
        if (herb.type < 84) {
            Color leaf = herb.type % 2 ? 0x7cbd3f : 0x569e42;
            auto wind = .14f * std::sin(2 * time_ + p.x + p.z);
            r.face(p - x * .44f - Up * .05f, p + x * .15f - Up * .06f,
                p + (Up + Vec3 { wind, 0, 0 }) * s - x * .7f, leaf);
            r.face(p - z * .52f - Up * .03f, p + z * .35f - Up * .05f,
                p + (Up * 1.4f + Vec3 { wind, 0, 0 }) * s, 0xa0d745);
            if (d < 14) r.face(p - x * .25f, p + x * .5f, p + x * .8f + Up * s * .78f, 0x488b41);
        } else if (herb.type < 98) {
            Vec3 top = p + Up * s * 1.34f;
            Color petal = herb.type < 90 ? 0xfffaff : herb.type < 94 ? 0xffb624 : 0xfd8190;
            r.face(p - r.side * .03f, p + r.side * .03f, top, 0x3d7e39);
            if (d < 13) {
                for (int k = 0; k < 5; ++k) {
                    Vec3 off = forward(a + k * 1.257f) * s * .32f;
                    r.face(top, top + off + Up * .075f, top + cross(off, Up) + Up * .075f, petal);
                }
                r.orb(top + Up * .04f, { .05f, .05f, .05f }, 0xffc239, 4, 2, .5f);
            } else
                r.face(top - x * .5f, top + x * .5f, top + Up * .18f, petal);
        } else if (d < 16) {
            r.pole(p - Up * .04f, p + Up * s, .065f, .04f, 0xffdda8, 5);
            r.orb(p + Up * s, { s * .68f, s * .44f, s * .68f }, 0xdf4933, 6, 4);
        }
    }
}

void Island::tree(Vec3 p, float size, int style)
{
    if (!r.visible(p + Up * (size * 2.6f), 3.7f * size)) return;
    Vec3 v = p - r.eye;
    float front = dot(v, r.aim);
    if (preview_ && front < 7 && std::abs(dot(v, r.side)) < 5) return;
    if (preview_) size *= .72f;
    int n = front > 30 ? 5 : 8;
    Vec3 top = p + Up * (size * 3.8f);
    r.pole(p - Up * .16f, top, .44f * size, .17f * size, 0x81513b, n);
    if (front < 19) {
        for (int i = 0; i < 5; ++i) {
            Vec3 t = p + forward(i * 2 * Pi / 5 + style) * .72f * size;
            r.pole(p + Up * .43f * size, t - Up * .1f, .22f * size, .12f * size, 0x6e4736, 5);
        }
    }
    bool cherry = bloom(p) > .45f || (preview_ && p.x < 0);
    float snow = frost(p);
    if (cherry || (style % 4 == 1 && snow < .5f)) {
        for (int j = 0; j < 4; ++j) {
            Vec3 q = top + forward(j * 2.12f + style) * (j == 0 ? 0 : 1.05f) * size
                + Up * size * (j == 0 ? .9f : -.36f);
            if (j != 0) r.pole(p + Up * size * 2, q, .19f * size, .1f * size, 0x885039, 5);
            Color tone = style % 12 == 1 ? (j ? 0xf18330 : 0xffc039) : (j ? 0x77af36 : 0xa5d341);
            if (cherry) tone = j ? (j == 1 ? 0xf87da9 : 0xf04a8b) : 0xffbac6;
            r.orb(q, Vec3 { 1.57f, 1.4f, 1.61f } * size, tone, n, 4, 0, style + j);
        }
        return;
    }
    Color pine = style % 3 ? 0x1d8756 : 0x167269;
    for (int j = 0; j < 3; ++j) {
        Vec3 base = p + Up * (1.42f + j * 1.08f) * size;
        float radius = (1.96f - j * .45f) * size;
        Color tint = mix(pine, style % 3 ? 0x97d83b : 0x4cc989, j * .34f);
        tint = mix(tint, j == 2 ? 0xfffdff : 0x8dcae4, snow);
        Vec3 tip = base + Up * (2.43f * size);
        Vec3 old { }, prev { };
        for (int k = 0; k <= n * 2; ++k) {
            Vec3 f = forward(style + j * .4f + k * Pi / n);
            Vec3 b = base + f * radius * (k % 2 ? .83f : 1.f) + Up * (k % 2 ? .21f : -.15f) * size;
            Vec3 t = base + f * radius * .62f + Up * (.75f * size);
            if (k) {
                r.face(old, prev, t, tint);
                r.face(old, t, b, tint);
                r.face(prev, tip, t, tint);
                r.face(old, b, base - Up * .13f, 0x18563d);
            }
            old = b;
            prev = t;
        }
    }
}

void Island::rock(Vec3 p, float s)
{
    r.orb(p + Up * .32f * s, Vec3 { 1, .82f, .9f } * s, 0x788299, 7, 4, 0, p.x);
    r.orb(p + Vec3 { .61f, .17f, .55f } * s, Vec3 { .46f, .5f, .46f } * s, 0x56667f, 5, 4);
    if (distance(p, r.eye) < 21)
        r.orb(p + Vec3 { -.6f, .15f, .55f } * s, Vec3 { .48f, .32f, .43f } * s, 0x94a0a3, 5, 3);
}

void Island::crystal(Vec3 p, float s)
{
    r.orb(p + Up * .1f, Vec3 { .95f, .38f, .87f } * s, 0x495273, 7, 4);
    for (int i = -1; i <= 1; ++i) {
        Vec3 base = p + Vec3 { i * .33f, .16f, i * .21f } * s;
        Vec3 joint = base + Vec3 { i * .24f, (i ? .82f : 1.45f), i * .13f } * s;
        Vec3 tip = joint + normalized(joint - base) * s * .49f;
        float radius = (i ? .28f : .38f) * s;
        r.pole(base, joint, radius * .75f, radius, i ? 0x19d1e7 : 0x24f1fb, 5, .27f);
        r.pole(joint, tip, radius, 0, 0x99fcff, 5, .58f);
        r.sparkle(tip, 0x5cecff, .59f * s, 120, !i);
    }
}

void Island::fruit(Vec3 p, float s, bool gold)
{
    float bob = .095f * std::sin(time_ * 3.f + p.z);
    p += Up * ((.87f + bob) * s);
    auto color = gold ? 0xffb310 : 0xf62339;
    r.orb(p, Vec3 { .55f, .53f, .53f } * s, color, 12, 8, .19f);
    r.pole(p + Up * .41f * s, p + Vec3 { .08f, .78f, .02f } * s, .067f * s, .04f * s, 0x693c21, 6);
    Vec3 tip = p + Vec3 { .06f, .62f, 0 } * s;
    Vec3 leaf = tip + (r.side * .48f + Up * .2f) * s;
    r.face(tip, tip + (Up * .29f + r.side * .23f) * s, leaf, 0x85cd30, .4f);
    r.face(tip, tip + (r.side * .21f - Up * .045f) * s, leaf, 0x4ca834, .4f);
    Vec3 glint = p + normalized(r.eye - p) * (.45f * s) + Up * .24f * s - r.side * .18f * s;
    r.orb(glint, Vec3 { .075f, .092f, .07f } * s, 0xffefca, 6, 4, 1);
    r.sparkle(p, gold ? Gold : 0xff674a, 1.52f * s, 120);
    for (int j = 0; j < 3; ++j) {
        float angle = time_ * 1.4f + j * 2.09f;
        auto offset = (.77f * forward(angle) + Up * (.24f + .4f * std::sin(angle * 2))) * s;
        r.sparkle(p + offset, Gold, .34f * s, 132, true);
    }
}

void Island::fire(Vec3 p, float s)
{
    for (int i = 0; i < 9; ++i) {
        Vec3 q = p + .8f * s * forward(i * .698f);
        r.orb(q + Up * .14f, { .32f, .25f, .33f }, 0x5c5358, 5, 3);
    }
    for (int j = 0; j < 5; ++j) {
        auto off = forward(j * 1.257f) * s;
        r.pole(p + off * .69f + Up * .08f, p + .19f * off + Up * .72f, .14f, .14f, 0x8f4824, 6);
        Vec3 base = p + off * .28f + Up * .16f;
        Vec3 tip = base + Up * (.92f + .34f * std::sin(time_ * 8 + j)) + .18f * off;
        r.pole(base, tip, .29f * s, 0, 0xff5415, 5, 1);
        r.pole(base + .13f * off, tip - Up * .31f, .18f * s, 0, 0xffdf38, 6, 1);
        float t = std::fmod(time_ * .88f + j * .2f, 1.f);
        r.sparkle(tip + Up * t * 1.5f + off * (t * .5f), Gold, .18f, 185, true);
    }
    r.pole(p + Up * .21f, p + Up * (1.68f + .27f * std::sin(time_ * 10)), .45f, 0, 0xffcc42, 8, 1);
    r.sparkle(p + Up * .94f, 0xff963e, 3.3f, 211);
}

void Island::snake(const std::vector<Vec3>& body, float yaw, bool shield, bool hit)
{
    const Vec3 f = forward(yaw), x = right(yaw);
    const Vec3 head = body.front() + Up * (preview_ ? 0.f : .27f);
    const Color skin = hit ? 0xff9754 : suit_.scales;
    const Color belly = suit_.belly;
    constexpr int sides = 16;
    std::array<Vec3, sides> prev { }, ring { };
    // Parallel-transport the rings down the actual trail. A single connected
    // tapered skin bends with the terrain, including the arc of each leap.
    Vec3 lateral = x;
    for (size_t i = 0; i < body.size(); ++i) {
        Vec3 center = i == 0 ? head : body[i];
        Vec3 direction = normalized(body[i ? i - 1 : 0] - body[std::min(body.size() - 1, i + 1)]);
        Vec3 top = normalized(cross(lateral, direction));
        if (length(top) < .1f) top = Up;
        lateral = normalized(cross(direction, top));
        if (dot(top, Up) < -.05f) {
            lateral = -lateral;
            top = -top;
        }
        float ratio = float(i) / body.size();
        float radius = .435f * (1 - .26f * ratio) * std::min(1.f, (body.size() - 1 - i) * .24f);
        if (i < 2) radius = .42f;
        for (int k = 0; k < sides; ++k) {
            float t = k * 2 * Pi / sides;
            ring[k] = center + radius * (top * std::cos(t) + lateral * std::sin(t));
        }
        if (i > 0) {
            for (int k = 0; k < sides; ++k) {
                const int j = (k + 1) % sides;
                int arc = std::min(k, sides - k - 1);
                Color tone = arc >= 5 ? belly : arc >= 3 ? suit_.flank : skin;
                int stamp = i % 4;
                if ((stamp == 0 && arc <= 1) || (stamp == 1 && arc == 0) || (stamp == 2 && arc == 3))
                    tone = suit_.spots;
                if (stamp == 3 && arc == 0) tone = suit_.highlight;
                r.face(prev[k], prev[j], ring[j], tone, preview_ ? .67f : .16f + .1f * r.darkness);
                r.face(prev[k], ring[j], ring[k], tone, preview_ ? .67f : .16f + .1f * r.darkness);
            }
        }
        prev = ring;
    }
    auto local = [&](float across, float rise, float ahead) {
        return head + x * across + Up * rise + f * ahead;
    };
    auto ball = [&](Vec3 p, Vec3 size, Color color, float glow = .17f, int n = 14) {
        r.orb(p, size, color, n, n / 2,
            preview_ ? std::max(glow, .72f) : glow + (1 - glow) * .12f * r.darkness, yaw);
    };
    int detail = preview_ ? 32 : 18;
    ball(local(0, 0, 0), { .81f, .708f, .82f }, skin, .19f, detail);
    ball(local(0, -.22f, .33f), { .75f, .46f, .85f }, belly, .35f, detail);
    ball(local(0, -.05f, .49f), { .743f, .415f, .77f }, skin, .2f, detail);
    for (int sign : { -1, 1 }) {
        ball(local(.23f * sign, .102f, 1.168f), { .042f, .061f, .047f }, 0x25412b);
        float blink = std::fmod(time_ + .5f, 4.3f);
        float open = .12f + .88f * clamp01(std::abs(blink - 2.65f) * 13);
        Vec3 eye = local(.506f * sign, .344f, .394f);
        ball(eye - f * .105f, { .315f, .356f, .269f }, skin, .2f, detail);
        ball(eye, { .286f, .32f * open, .262f }, 0xfcfff3, .35f, detail);
        Vec3 pupil = eye + f * .112f + x * (.029f * sign);
        ball(pupil, { .235f, .3f * open, .219f }, 0x1b1c25, .28f, detail);
        if (open > .5f) {
            ball(pupil + Up * .124f + f * .182f + x * .058f, { .075f, .074f, .068f }, 0xffffff, 1);
            ball(pupil + f * .201f - Up * .044f - x * .08f, { .033f, .034f, .034f }, 0xfff5b9, 1);
        }
        ball(local(sign * .704f, -.085f, .61f), { .063f, .077f, .153f }, 0xff9481, .5f);
        ball(local(sign * .34f, .46f, -.46f), { .095f, .07f, .081f }, suit_.flank);
    }
    for (int i = -8; i < 8; ++i) {
        auto lip = [&](float k) {
            float u = .072f * k, v = -.234f + .0016f * k * k;
            float front = .49f + .77f * std::sqrt(std::max(0.f, 1 - sq(u / .743f) - sq((v + .05f) / .415f)));
            return local(u, v, front + .007f);
        };
        r.pole(lip(i), lip(i + 1), .017f, .017f, 0x431a27, 6);
    }
    float reach = preview_ ? .58f + .14f * std::sin(time_ * 4) : .24f + .31f * std::sin(time_ * 4);
    if (reach > 0) {
        Vec3 tail = local(0, -.24f, 1.12f),
             tip = local(.02f, -.26f + .042f * std::cos(time_ * 5), 1.18f + reach);
        r.pole(tail, tip, .05f, .039f, 0xfc3f65, 6, .37f);
        for (int sign : { -1, 1 })
            r.pole(tip, tip + f * .15f + x * (.091f * sign), .034f, .007f, 0xff3959, 5, .43f);
    }

    Vec3 neck = body[1] + (head - body[1]) * .12f;
    Vec3 scarf = normalized(head - body[1]);
    r.pole(neck - scarf * .12f, neck + scarf * .22f, .49f, .535f, mix(suit_.scarf, Ink, .28f), 16, .22f);
    r.pole(neck, neck + scarf * .19f, .534f, .555f, suit_.scarf, 16, .2f);
    ball(neck - x * .45f + Up * .05f, { .22f, .2f, .21f }, suit_.scarf, .2f);
    for (int sign : { -1, 1 }) {
        auto flap = [&](float t) {
            return neck - x * (.44f + t * (preview_ ? .98f : .47f)) - f * (t * 1.12f)
                + Up * (.04f + t * (.24f * sign + .26f) + .085f * std::sin(time_ * 5 - t * 6) * t);
        };
        for (int i = 0; i < 7; ++i) {
            Vec3 a = flap(i / 7.f), b = flap((i + 1) / 7.f);
            Vec3 w = Up * .106f + x * .054f;
            Vec3 w2 = i == 6 ? w * .19f : w;
            r.face(a - w, a + w, b + w2, mix(suit_.scarf, Ink, .1f), .24f);
            r.face(a - w, b - w2, b + w2, suit_.scarf, .22f);
        }
    }
    headpiece(r, head, yaw, suit_);
    drawForm(r, head, body, yaw, form_, ascended_, time_);
    if (shield) {
        for (int j = 0; j < 7; ++j) {
            auto a = j * .898f + time_ * 2.1f;
            auto p = head + forward(a) * 1.03f + Up * (.28f + .29f * std::sin(2 * a));
            r.orb(p, { .07f, .097f, .07f }, 0x92ffff, 5, 2, 1);
            r.sparkle(p, Aqua, .36f, 124);
        }
    }
}

void Island::wolf(const Wolf& w)
{
    Vec3 f = forward(w.yaw), x = right(w.yaw);
    float run = time_ * 10 + w.pos.x;
    Vec3 p = w.pos + Up * (.66f + .08f * std::sin(run * 2));
    auto part = [&](Vec3 center, Vec3 size, Color tint) { r.orb(center, size, tint, 7, 5, .14f, w.yaw); };
    part(p, { .45f, .46f, .95f }, 0x423855);
    part(p + f * .52f + Up * .18f, { .54f, .62f, .6f }, 0x766682);
    Vec3 face = p + f * .94f + Up * .41f;
    part(face, { .46f, .42f, .48f }, 0x433b57);
    part(face + f * .36f - Up * .16f, { .31f, .19f, .42f }, 0xc0b1ac);
    part(face + f * .71f - Up * .1f, { .17f, .13f, .19f }, Ink);
    for (int side : { -1, 1 }) {
        Vec3 ear = face + x * (.29f * side) + Up * .21f;
        r.pole(ear, ear + x * (.05f * side) + Up * .48f, .21f, 0, 0x352947, 4);
        Vec3 eye = face + f * .388f + x * (.248f * side) + Up * .054f;
        r.orb(eye, { .096f, .064f, .067f }, 0xff431c, 6, 3, 1);
        r.sparkle(eye, 0xff5422, .47f, 188);
        for (int leg : { -1, 1 }) {
            Vec3 root = p + x * (.25f * side) + f * (.53f * leg);
            Vec3 foot = root + f * (.26f * side * leg * std::sin(run));
            foot.y = w.pos.y + .08f + .14f * std::max(0.f, std::cos(run) * side * leg);
            r.pole(root, foot, .185f, .112f, 0x32283e, 5);
            part(foot, { .15f, .11f, .21f }, 0x221d36);
        }
    }
    auto tail = p - f * 1.45f + Up * .51f + x * (.17f * std::sin(run));
    r.pole(p - f * .66f, tail, .09f, .24f, 0x5c526d, 6);
    r.pole(tail, tail - f * .29f + Up * .16f, .24f, .01f, 0xb5a6bf, 6);
}

void Island::shadows(const Survival& game)
{
    for (const auto& node : game.nodes) {
        auto p = node.pos;
        if (!r.visible(p, 3)) continue;
        float s = node.size;
        if (node.kind == Kind::Tree) {
            r.disc(p + Vec3 { 1.33f, 0, -.58f } * s, 2.48f * s, 1.69f * s, 0x09273d, 42);
            r.disc(p + Vec3 { 1.4f, 0, -.65f } * s, 2.16f * s, 1.48f * s, 0x072942, 78);
            r.disc(p, .88f * s, .79f * s, 0x102137, 102);
        } else {
            float size = node.radius;
            r.disc(p + Vec3 { size * .31f, 0, 0 }, size * 1.16f, size, 0x142538, 94);
        }
    }
    if (!preview_) {
        for (auto p : game.body) {
            r.disc(p + Vec3 { .21f, 0, -.08f }, .67f, .59f, 0x14262d, 48);
            r.disc(p + Vec3 { .14f, 0, -.06f }, .57f, .48f, 0x14262d, 87);
        }
        for (const auto& w : game.wolves)
            r.disc(w.pos, 1, .7f, 0x171031, 126);
    }
    for (const auto& camp : game.fires) {
        for (int k = 0; k < 42; ++k) {
            auto q = camp.pos + forward(k * Pi / 21) * FireRadius;
            q.y = ground(q.x, q.z) + .103f;
            r.sparkle(q, Gold, .18f, 163, true);
        }
    }
}

void Island::effect(Event type, Vec3 pos, float t)
{
    auto color = type == Event::Hatch                 ? 0xd98fff
        : type == Event::Mine || type == Event::Glide ? Aqua
        : type == Event::Hit                          ? Coral
                                                      : Gold;
    bursts_.push_back({ pos, t, color });
}

void Island::particles()
{
    std::erase_if(bursts_, [&](const Burst& b) { return time_ - b.time > 1; });
    for (const auto& b : bursts_) {
        float t = time_ - b.time;
        for (int k = 0; k < 23; ++k) {
            auto center = b.p + forward(k * 2.4f) * (t * (1.2f + .45f * (k % 5)))
                + Up * t * (3.f + .68f * (k % 6) - 6 * t);
            r.sparkle(center, b.color, .25f * (1 - t), 190, true);
        }
    }
    // Falling petals and ice crystals stay in world space as the camera turns.
    for (int i = 0; i < 510; ++i) {
        float season = i % 2 ? 1.f : -1.f;
        Vec3 p { season * (12.f + std::fmod(i * 11.563f, 24.f)), 0, std::fmod(i * 23.19f, 63.f) - 31.5f };
        p.x += .74f * std::sin(time_ + i);
        p.y = ground(p.x, p.z) + 7 - std::fmod(time_ * (.59f + .17f * (i % 3)) + i * 2.146f, 7.f);
        if (!r.visible(p, .2f) || distance(p, r.eye) > 29) continue;
        if (season > 0)
            r.sparkle(p, 0xd8ffff, .119f, 142);
        else {
            Vec3 edge = forward(time_ * 3 + i) * .098f;
            r.face(p - edge, p + r.side * .082f + Up * .04f, p + edge, 0xffacca, .6f);
        }
    }
    for (int i = 0; i < 97; ++i) {
        Vec3 p = forward(i * 2.4f) * (6.f + i % 31) + Up * (1.85f + i % 4 + std::sin(time_ + i));
        if (r.visible(p, .3f))
            r.sparkle(p, 0xffff99, .19f + .06f * std::sin(time_ * 2 + i), int(74 + 131 * r.darkness), true);
    }
}

void Island::showcase()
{
    float sway = std::sin(time_ * 1.9f);
    std::vector<Vec3> body { { 1.64f + .075f * sway, 3.12f + .05f * sway, 11.62f }, { 1.77f, 2.65f, 11.26f },
        { 1.82f, 2.24f, 11.04f }, { 1.58f, 1.93f, 10.9f } };
    for (int i = 0; i <= 37; ++i) {
        float t = i * .24f;
        float rad = .98f + t * .082f;
        float x = 1.56f - rad * std::sin(t), z = 11.76f - rad * .75f * std::cos(t);
        body.push_back({ x, ground(x, z) + .4f + .29f * clamp01(1 - t / 6), z });
    }
    for (auto point : body)
        r.disc(point, .46f, .44f, 0x182a25, 68);
    snake(body, -2.37f + .067f * std::sin(time_), false, false);
    starGem(r, { -.15f, 2.67f + .06f * sway, 11.9f }, .46f, time_);
    drawNova(r, { .205f + .035f * sway, 3.83f + .05f * std::sin(2.3f * time_), 11.24f }, 2.53f, .76f, time_);
    crystal(onGround(3.3f, 12.1f), .73f);
}

void Island::draw(const Survival& game, float time, float yaw, float zoom, bool preview, std::size_t outfit,
    const PhotoLens* lens, int market, Form previewForm, bool ascended)
{
    suit_ = Outfits.at(outfit);
    form_ = preview ? previewForm : game.realm.form;
    ascended_ = preview ? ascended : game.realm.ascended;
    applyForm(suit_, form_, ascended_);
    time_ = time;
    preview_ = preview;
    float night = preview ? .82f : nightLevel(game.phase());
    float dusk = preview ? .74f : smooth((game.phase() - 31) / 10) * smooth((49 - game.phase()) / 7);
    auto f = forward(lens ? lens->yaw : yaw);
    Vec3 p = game.head();
    p.y = ground(p.x, p.z) + .61f + (p.y - ground(p.x, p.z) - .48f) * .28f;
    if (preview) {
        r.begin({ -.17f + .07f * std::sin(time * .3f), 3.34f, 16.55f }, { 0, 2.46f, 10.2f }, 46, night, dusk);
    } else if (market >= 0) {
        auto merchant = Towns[market].at(Lots[9].x, Lots[9].z);
        auto eye = merchant + Vec3 { 2.4f, 2.03f, 3.2f };
        auto target = merchant + Vec3 { -.99f, 1.41f, .74f };
        r.begin(eye, target, 58, night, dusk);
        r.light(eye);
    } else if (lens) {
        Vec3 target = game.head() + Up * .29f;
        Vec3 from = target - f * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
        from.y = std::max(from.y, std::max(.58f, ground(from.x, from.z) + .56f));
        r.begin(from, target, 52, night, dusk);
    } else {
        auto from = p - f * (8.65f * zoom) + Up * (4.75f * zoom);
        auto look = p + f * 4.55f;
        r.begin(from, look, 58, night, dusk);
    }
    if (preview)
        r.light({ 1.1f, 5.f, 17.36f });
    else
        for (const auto& camp : game.fires)
            r.light(camp.pos + Up);
    sky();
    landscape();
    shadows(game);
    foliage();
    if (preview)
        drawSettlement(r, 0, time, p, true);
    else
        for (int i = 0; i < 3; ++i) {
            if (r.visible(Towns[i].at() + Up * 4, 15.f))
                drawSettlement(r, i, time, market >= 0 ? r.eye : game.head(), false,
                    (game.realm.quests & (1u << i)) != 0);
        }
    for (const auto& node : game.nodes) {
        auto v = node.pos;
        if (!r.visible(v, 6)) continue;
        if (preview
            && (flatDistance(v, { 0, 0, 4 }) < 17 || node.kind == Kind::Apple || node.kind == Kind::Golden))
            continue;
        // Lower foreground props along the sightline. Measuring from the snake
        // keeps its head visible even while orbiting at different zoom levels.
        float size = node.size;
        if (lens) {
            // A low orbit can pass through a tree or an apple. Hide anything
            // touching the lens, then ease it back in outside the portrait.
            float separation = flatDistance(v, r.eye);
            float near = node.kind == Kind::Tree ? 2.4f : 1.2f;
            if (r.eye.y < v.y + (node.kind == Kind::Tree ? 7.f : 2.2f)) {
                if (separation < near) continue;
                size *= smooth((separation - near) / .9f);
            }
            float ahead = dot(v - game.head(), f);
            float side = std::abs(dot(v - game.head(), r.side));
            if (ahead < -.64f && side < 1.66f && lens->pitch < .48f) continue;
        }
        if (!preview && (node.kind == Kind::Tree || node.kind == Kind::Ore)) {
            float side = std::abs(dot(v - p, r.side));
            float ahead = dot(v - p, f);
            bool tall = node.kind == Kind::Tree;
            float clear = std::max((side - 1.f) / (tall ? 3.f : 1.f), (ahead + 2.25f) / 3.25f);
            // Shrink broad canopies close to the lens before they cover a charge warning.
            if (tall && !lens) {
                float cameraGap = flatDistance(v, r.eye);
                clear = std::min(clear, (cameraGap - 2.5f) / 3.8f);
            }
            size *= tall ? .13f + .87f * smooth(clear) : .41f + .59f * smooth(clear);
        }
        switch (node.kind) {
        case Kind::Tree:
            tree(v, size, styleAt(v));
            break;
        case Kind::Rock:
            rock(v, size);
            break;
        case Kind::Ore:
            crystal(v, size);
            break;
        default:
            fruit(v, size, node.kind == Kind::Golden);
            break;
        }
    }
    if (preview)
        showcase();
    else {
        for (const auto& enemy : game.realm.enemies)
            drawEnemy(r, enemy, time);
        drawPulse(r, game.realm);
        for (std::size_t i = 0; i < game.stars.size(); ++i)
            shrine(r, game.stars[i], time, (game.starMask & (1u << i)) != 0);
        for (const auto& w : game.wolves)
            wolf(w);
        for (const auto& camp : game.fires)
            fire(camp.pos, 1.f);
        if (market >= 0) {
            r.finish();
            return;
        }
        if (game.gliding()) wings(r, game.body[1], game.yaw, time, suit_.spots);
        if (game.hasCompanion()) {
            Vec3 pet = game.head() + right(game.yaw) * (game.gliding() ? 2.75f : 1.62f)
                + Up * (1.57f + .19f * std::sin(3 * time))
                - forward(game.yaw) * (.9f + .24f * std::cos(time));
            pet.y = std::max(pet.y, ground(pet.x, pet.z) + 1.f);
            drawNova(r, pet, game.yaw - .91f + .34f * std::sin(time * 1.7f), .89f, time);
        }
        snake(game.body, game.yaw, game.shield, game.hurt > 0 && std::sin(time * 24) > 0);
    }
    particles();
    r.finish();
}

} // namespace snakecraft::wild
