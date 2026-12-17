#include "PostArt.hpp"
#include "SkyPost.hpp"

namespace snakecraft::wild {
namespace {
constexpr Color Azure = 0x178aff, Scarlet = 0xf3354d, Mint = 0x32ff9c;

void wingedLetter(Raster& r, Vec3 p, float t, float scale)
{
    auto x = r.side * scale, y = r.up * scale, z = -r.aim * scale;
    auto a = p - x * 1.46f + y, b = p + x * 1.46f + y, c = p + x * 1.46f - y, d = p - x * 1.46f - y;
    auto seal = p - y * .18f + z * .07f;
    r.face(a, b, seal, 0x81e7ff, .87f);
    r.face(b, c, seal, Azure, .82f);
    r.face(c, d, seal, 0x47c8ff, .9f);
    r.face(d, a, seal, 0x156be4, .93f);
    const auto edge = [&](Vec3 start, Vec3 end) {
        r.pole(start, end, .062f * scale, .062f * scale, Ivory, 5, .84f);
    };
    edge(a, b);
    edge(b, c);
    edge(c, d);
    edge(d, a);
    edge(a, seal);
    edge(b, seal);
    r.pole(seal, seal + z * .13f, .36f * scale, .31f * scale, Gold, 10, .89f);
    r.pole(seal + z * .13f, seal + z * .17f, .26f * scale, .26f * scale, Scarlet, 10, .75f);
    r.sparkle(seal + z * .18f, Gold, .21f * scale, 205, true);
    for (float s : { -1.f, 1.f }) {
        for (int i = 0; i < 3; ++i) {
            auto base = p + x * (1.43f * s) + y * (.68f - i * .48f);
            auto tip = base + x * ((1.56f - .28f * i) * s)
                + y * (.83f - .27f * i + .32f * std::sin(t * 5 - i * .42f));
            auto bend = (base + tip) * .5f - y * .46f + z * .14f;
            r.face(base, tip, bend, 0xfffdf4, .94f);
            r.face(base - y * .56f, base, bend, 0xb3eaff, .85f);
            r.face(base - y * .56f, tip, bend, 0x6cc8f4, .67f);
        }
    }
}

void postbox(Raster& r, Vec3 p, float t)
{
    Vec3 f = normalized(Vec3 { r.eye.x - p.x, 0, r.eye.z - p.z }), x = cross(Up, f);
    const auto band = [&](float y, float h, float a, float b, Color color) {
        r.pole(p + Up * y, p + Up * (y + h), a, b, color, 16, .49f);
    };
    band(-1.9f, .28f, 1.28f, 1.17f, 0x322248);
    band(-1.62f, .14f, 1.19f, 1.12f, Gold);
    band(-1.48f, 2.61f, 1.05f, 1.05f, Scarlet);
    band(.97f, .17f, 1.11f, 1.21f, 0x9b1946);
    band(1.14f, .15f, 1.28f, 1.28f, Gold);
    band(1.29f, .24f, 1.27f, .96f, Scarlet);
    r.orb(p + Up * 1.45f, { .98f, .56f, .98f }, Scarlet, 14, 6, .43f);
    r.orb(p + Up * 2, { .21f, .24f, .21f }, Gold, 8, 4, .61f);
    auto slot = p + f * 1.07f + Up * .5f;
    r.pole(slot - .73f * x, slot + .73f * x, .234f, .234f, Gold, 8, .7f);
    slot += f * .136f;
    r.pole(slot - .63f * x, slot + .63f * x, .143f, .143f, Ink, 8, .93f);
    auto badge = p + f * 1.04f - Up * .52f;
    r.pole(badge - f * .14f, badge + f * .11f, .56f, .52f, Gold, 10, .71f);
    r.pole(badge + f * .11f, badge + f * .16f, .45f, .44f, 0x922149, 10, .72f);
    auto crown = badge + f * .18f;
    for (int i = -1; i <= 1; ++i)
        r.face(crown - x * .23f - Up * .18f, crown + x * .23f - Up * .18f,
            crown + x * (i * .32f) + Up * (i ? .15f : .31f), Ivory, .95f);
    auto flag = p + x * .93f + f * .52f;
    r.pole(flag, flag + Up * 2.91f, .075f, .063f, 0x532555, 7);
    r.orb(flag + Up * 2.91f, { .14f, .14f, .14f }, Gold, 7, 4);
    auto tip = flag + Up * 2.36f + x * 1.4f + f * (.24f * std::sin(4 * t));
    r.face(flag + Up * 1.93f, flag + Up * 2.8f, tip, Scarlet, .89f);
    r.face(flag + Up * 1.93f, tip, tip - Up * .18f, Gold, .93f);
}

void landing(Raster& r, const SkyPost& post, float t)
{
    Vec3 center = post.destination();
    if (!r.visible(center, 6)) return;
    Color color = post.carrying() ? Gold : Aqua;
    auto p = center + Up * (.23f * std::sin(t * 2.73f));
    if (post.carrying())
        postbox(r, p, t);
    else
        wingedLetter(r, p, t, 1.06f);
    r.sparkle(p, color, 4.33f, 105);
    for (int i = 0; i < 32; ++i) {
        float a = t * .78f + i * Pi / 16;
        auto radial = forward(a);
        auto point = center + radial * SkyPost::StopRadius;
        auto next = center + forward(a + .187f) * SkyPost::StopRadius;
        r.face(point, next, point - radial * (i % 4 ? .26f : .83f), i % 4 ? color : Ivory, .95f);
        if (i % 4 == 0) {
            r.sparkle(point, color, .98f, 202, true);
            r.pole(point, point + Up * .58f, .15f, .01f, color, 5, 1);
            r.pole(point, point - Up * .58f, .15f, .01f, color, 5, 1);
        }
        float u = std::fmod(.39f * t + i * .619f, 1.f);
        r.sparkle(point + Up * (u * 8 - 4), color, .19f + .28f * u, 172, i % 6 == 0);
    }
}

void slipstream(Raster& r, const SkyPost& post, float t)
{
    auto p = post.ring;
    if (!r.visible(p, 5)) return;
    auto f = normalized(post.direction), x = normalized(cross(f, Up)), y = cross(x, f);
    auto radial = [&](float a) { return x * std::cos(a) + y * std::sin(a); };
    constexpr float radius = SkyPost::RingRadius;
    for (int i = 0; i < 32; ++i) {
        float a = t * .92f + i * Pi / 16;
        auto n = radial(a), m = radial(a + Pi / 16);
        auto start = p + n * radius, end = p + m * radius;
        r.pole(start, end, .141f, .141f, i % 8 ? Mint : Ivory, 5, .86f);
        if (i % 4) continue;
        r.sparkle(start, Mint, .89f, 203, true);
        Vec3 point = start + n * .77f;
        r.face(point, start + radial(a + Pi / 2) * .28f, start, 0x04b577, .7f);
        r.face(point, start - radial(a + Pi / 2) * .28f, start, Ivory, 1);
        float u = std::fmod(1.33f * t + i * .177f, 1.f);
        r.sparkle(start + f * (u * 3 - 1.5f), Mint, .36f, 148);
    }
}

void thunder(Raster& r, const SkyPost& post, float t)
{
    auto p = post.storm;
    constexpr float radius = SkyPost::StormRadius;
    if (!r.visible(p, radius + 1)) return;
    Color arc = mix(0xde89ff, 0xff4065, post.warning());
    // Keep the route visible as the camera passes through a spent cloud.
    float scale = clamp01((distance(r.eye, p) - 3.f) * .36f);
    if (scale < .03f) return;
    for (int i = 0; i < 8; ++i) {
        float a = i * Pi / 4 + t * .51f;
        Vec3 q = p + (forward(a) * 1.63f + Up * (std::sin(a * 3) * 1.14f)) * scale;
        r.orb(q, Vec3 { 1.74f, 1.63f, 1.69f } * scale, i % 2 ? 0x492170 : 0x843cb4, 8, 5, .31f);
    }
    r.orb(p, { 2.46f * scale, 2.85f * scale, 2.46f * scale }, 0x481666, 10, 5, .48f);
    // Electric field arcs follow the collision boundary.
    for (int i = 0; i < 6; ++i) {
        float angle = i * Pi / 3 - t * .42f;
        auto at = [&](int j) {
            float phi = j * Pi / 12 - Pi / 2;
            float kink = .17f * std::sin(std::floor(t * 10) + j * 4.1f + i);
            return p + (forward(angle + kink) * std::cos(phi) + Up * std::sin(phi)) * radius * scale;
        };
        auto prev = at(0);
        for (int j = 1; j <= 12; ++j) {
            auto q = at(j);
            Color tint = (int(t * 12) + i * 3 + j) % 9 < 2 ? Ivory : arc;
            r.pole(prev, q, .063f * scale, .055f * scale, tint, 4, 1);
            if ((j + i) % 5 == 0) r.sparkle(q, arc, 1.09f * scale, 181, true);
            prev = q;
        }
    }
    auto toward = normalized(r.eye - p);
    auto front = p + toward * (3.66f * scale);
    auto x = normalized(cross(r.up, toward)) * scale, y = cross(toward, x);
    r.face(
        front + y * 2.12f + x * .85f, front - x * 1.04f - y * .18f, front + x * .33f - y * .18f, 0xfff295, 1);
    r.face(front - y * 2.12f - x * .85f, front + x * 1.04f + y * .18f, front - x * .33f + y * .18f, Ivory, 1);
    r.sparkle(front, arc, 2.74f * scale, 153);
}
} // namespace

void drawPost(Raster& r, const SkyPost& post, float t)
{
    if (post.state != PostState::Flying) return;
    if (post.stormActive) thunder(r, post, t);
    if (post.ringActive) slipstream(r, post, t);
    landing(r, post, t);
    if (post.carrying() && post.flight.body.size() > 5) {
        auto p = post.flight.body[5] + Up * (.88f + .075f * std::sin(t * 4));
        wingedLetter(r, p, t, .28f);
    }
}
} // namespace snakecraft::wild
