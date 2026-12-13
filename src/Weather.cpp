#include "Weather.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace snakecraft::wild {
namespace {
float ramp(float t)
{
    t = clamp01(t);
    return t * t * (3.f - 2.f * t);
}

// Centre the rainbow opposite the setting sun. Red is the wider arc.
void rainbow(Raster& r, float intensity)
{
    if (intensity <= 0) return;
    auto axis = normalized(Vec3 { -33, -15 + 8 * r.dusk, 111 });
    auto right = normalized(cross(Up, axis));
    auto high = cross(axis, right);
    constexpr std::array<Color, 7> hues = { 0xff807c, 0xffb555, 0xffed83, 0x6dffa8, 0x5bf0ff, 0x6482ff,
        0xc885ff };
    auto point = [&](int index, int band) {
        float a = (index - 40) * (Pi / 80);
        float theta = (42.6f - .45f * band) * Pi / 180;
        auto ray = axis * std::cos(theta) + (right * std::sin(a) + high * std::cos(a)) * std::sin(theta);
        return r.eye + ray * 85;
    };
    for (int i = 0; i < 80; ++i) {
        auto a = point(i, 0), b = point(i + 1, 0);
        if (!r.visible(a, 12) || a.y < 0) continue;
        float strength = intensity * ramp((a.y - r.eye.y) / 12.f);
        if (strength <= .015f) continue;
        auto base = mix(r.horizon, mix(0x65c6ee, 0xe18faa, r.dusk), ramp((a.y - r.eye.y) / 23.f));
        for (int k = 0; k < int(hues.size()); ++k) {
            auto c = point(i + 1, k + 1), d = point(i, k + 1);
            Color hue = mix(base, hues[k], strength * .79f);
            r.face(a, b, c, hue, 1);
            r.face(c, d, a, hue, 1);
            a = d;
            b = c;
        }
    }
}

// Tile a small field around the eye in world space. The same drop can be
// followed down to its ripple as the camera turns or crosses a tile border.
void shower(Raster& r, float time, float strength)
{
    if (strength <= 0) return;
    constexpr float step = 1.33f;
    int x0 = int(std::floor(r.eye.x / step)), z0 = int(std::floor(r.eye.z / step));
    for (int j = z0 - 12; j <= z0 + 12; ++j)
        for (int i = x0 - 12; i <= x0 + 12; ++i) {
            std::uint32_t hash = std::uint32_t(i) * 0x985f12d1u ^ std::uint32_t(j) * 0xb5297a4du;
            hash = (hash ^ (hash >> 16)) * 0x68e31da4u;
            float seed = (hash >> 16) / 65536.f;
            float t = time * (.86f + .44f * seed) + seed;
            float cycle = std::floor(t);
            float age = t - cycle;
            float x = step * (i + .5f + .43f * std::sin(seed * 94.f + cycle * 5.1f));
            float z = step * (j + .5f + .43f * std::cos(seed * 61.f + cycle * 3.7f));
            auto splash = Vec3 { x, ground(x, z) + .083f, z };
            float d = distance(splash, r.eye);
            if (d > 18 || !r.visible(splash + Up * 4, 6)) continue;
            float impact = strength * ramp((18 - d) / 4.f);
            if (age < .8f) {
                auto drift = Vec3 { -1.35f, 9, .41f };
                auto p = splash + drift * (1 - age / .8f);
                float depth = dot(p - r.eye, r.aim);
                if (depth < 3.4f || !r.visible(p, .45f)) continue;
                auto width = r.side * std::min(.015f, depth * .00144f) * impact;
                auto tail = drift * ((.022f + .018f * seed) * impact);
                r.face(p - width, p + width, p + tail, seed > .5f ? 0xb9ecff : 0xdceeff, .83f);
            } else if (d < 13.f && x * x + z * z < 37 * 37) {
                float phase = (age - .8f) * 5;
                float radius = phase * .225f;
                float thickness = .034f * impact * (1 - phase);
                if (phase < .44f) {
                    auto tip = splash + Up * (.11f * std::sin(phase * 7.f));
                    auto rim = r.side * thickness;
                    r.face(splash - rim, splash + rim, tip, 0xcdeeff, .8f);
                }
                auto prev = splash + forward(0) * radius;
                for (int k = 1; k <= 8; ++k) {
                    auto f = forward(k * Pi / 4);
                    auto v = splash + f * radius;
                    r.face(prev, v, v + f * thickness, 0xcdeeff, .8f);
                    prev = v;
                }
            }
        }
}

void flock(Raster& r, float t)
{
    for (int group = 0; group < 3; ++group) {
        float yaw = (group - .14f) * 2 * Pi / 3 + t * .075f;
        auto f = right(yaw), x = forward(yaw);
        auto leader = x * 42 + Up * (11.2f + 1.1f * std::sin(t * .83f));
        if (!r.visible(leader, 10)) continue;
        for (int i = -3; i <= 3; ++i) {
            auto p = leader + x * (i * 1.73f) - f * (std::abs(i) * 1.93f)
                + Up * (.37f * std::sin(i * 1.4f + t * 2.6f));
            r.face(p + f * .51f, p - f * .42f + x * .14f, p - f * .42f - x * .14f, 0xfff7e0, .68f);
            for (float sign : { -1.f, 1.f }) {
                float beat = std::sin(t * 6.4f + i);
                auto elbow = p + x * (.51f * sign) + Up * (.19f + .24f * beat);
                auto tip = p + x * (.93f * sign) + Up * (.65f * beat) - f * .29f;
                r.face(p + f * .15f, p - f * .33f, elbow, 0x536596);
                r.face(elbow, p - f * .33f, tip, 0x233a60);
            }
        }
    }
}

// A cetacean glides above the treeline after dusk. The wave travels down
// the spine and grows toward the flukes, with the tail trailing each stroke.
void moonwhale(Raster& r, float angle, float time, float light)
{
    Vec3 f = right(angle), x = forward(angle);
    // Rise above Crownspire, then dip back toward the treetops.
    float swoop = 10.f * ramp(1.f - std::abs(angle) / .54f);
    auto p = x * 51 + Up * (12.3f + swoop + 1.05f * std::sin(time * .94f) + 46.f * (1 - light));
    if (!r.visible(p, 13)) return;
    float beat = time * 1.95f;
    auto spine = [&](float along) {
        float tail = clamp01(-along / 10);
        return p + f * along
            + Up * (.078f * along + (.44f + 2.74f * tail * tail) * std::sin(beat + .23f * along));
    };
    struct Section {
        float along, width, height;
    };
    constexpr std::array<Section, 12> shape = { { { 5.64f, .03f, .03f }, { 5.21f, 1.46f, 1.16f },
        { 4.18f, 2.31f, 1.83f }, { 3.08f, 2.68f, 2.26f }, { 1.55f, 2.78f, 2.39f }, { 0, 2.64f, 2.26f },
        { -1.52f, 2.29f, 1.97f }, { -3.41f, 1.67f, 1.47f }, { -5.16f, 1.08f, .94f }, { -6.63f, .61f, .58f },
        { -8.17f, .49f, .45f }, { -9.88f, .56f, .28f } } };
    constexpr int sides = 18;
    Vec3 prev[sides + 1] { };
    for (int i = 0; i < int(shape.size()); ++i) {
        auto section = shape[i];
        auto at = spine(section.along);
        Vec3 last { }, old { };
        for (int k = 0; k <= sides; ++k) {
            float a = k * 2.f * Pi / sides;
            auto point = at + x * (std::cos(a) * section.width) + Up * (std::sin(a) * section.height);
            if (k && i) {
                float h = std::sin(a - Pi / sides);
                auto tone = h < -.45f ? mix(0x6faddf, 0xd4fff8, -h) : mix(0x483195, 0x3acaf0, h);
                if (k == 11 || k == 17) tone = 0x8dfaff;
                r.face(last, old, point, tone, .79f);
                r.face(point, old, prev[k], tone, .79f);
                if ((k == 9 || k == 1) && i > 5) {
                    r.sparkle(point, 0x44e4ff, 1.4f, 127, true);
                }
            }
            old = prev[k];
            prev[k] = last = point;
        }
    }
    for (float sign : { -1.f, 1.f }) {
        auto side = x * sign;
        auto eye = spine(3.09f) + side * 2.64f;
        r.orb(eye, { .39f, .39f, .39f }, 0x07143c, 7, 4, .65f);
        r.orb(eye + side * .36f + Up * .12f, { .12f, .12f, .12f }, Ivory, 5, 3, 1);
        r.sparkle(eye + side * .4f, Aqua, .86f, 120, true);
        for (int i = 4; i < 9; ++i) {
            auto arc = shape[i];
            auto spot = spine(arc.along) + side * (.91f * arc.width) + Up * (.42f * arc.height);
            r.orb(spot, { .103f, .103f, .103f }, 0xffebab, 5, 3, 1);
            r.sparkle(spot, Gold, .7f, 110, true);
        }
        auto root = spine(.69f) + side * 2.24f - Up * .63f;
        auto bend = root + side * 2.48f - f * 1.87f + Up * (.76f * std::sin(beat));
        auto tip = bend + side * 1.27f - f * 2.5f + Up * (1.9f * std::sin(beat - .54f));
        auto back = spine(-1.37f) + side * 2.06f - Up * .62f;
        r.face(root, back, bend, 0x427eee, .85f);
        r.face(bend, back, tip, 0x65b4ef, .94f);
        r.face(bend, bend - f * .42f, tip, 0x98ffff, 1);
        auto joint = spine(-8.22f), tail = spine(-9.88f);
        auto wing = joint + side * 2.33f - f * .31f;
        auto edge = spine(-11.4f) + side * 3.6f + Up * .92f;
        r.face(joint, wing, tail, 0x52bdea, .79f);
        r.face(wing, tail, edge, 0xb391ff, .82f);
        r.face(wing, wing - f * .38f, edge, 0xc4ffff, 1);
        r.sparkle(edge, Aqua, 1.94f, 166, true);
        for (int i = 0; i < 12; ++i) {
            float age = std::fmod(i / 12.f + time * .39f, 1.f);
            auto dust = edge - f * (age * 7.f) + Up * std::sin(age * 6 + i);
            r.sparkle(dust, i % 2 ? Aqua : Ivory, .8f, int((1 - age) * 171), true);
        }
    }
    auto crest = spine(.23f) + Up * 2.18f;
    r.face(crest + f, crest - f * 1.64f, crest - f + Up * 1.35f, 0x69cbff, .78f);
}
}

void drawWeather(Raster& r, const Survival& game, float time)
{
    float phase = game.phase();
    if (phase < 44) {
        float wet = ramp((phase - 25.f) / 2.f) * ramp((40.f - phase) / 3.f);
        if (time > 0) {
            flock(r, time);
            shower(r, time, wet);
        }
        rainbow(r, wet * ramp((phase - 27.f) / 3.f));
    }
    if (phase > 48 && phase < 73) {
        float presence = ramp((phase - 48) / 4) * ramp((73 - phase) / 4);
        float angle = time > 0 ? (phase - 61.f) * .106f : 0.f;
        moonwhale(r, angle, time, presence);
    }
}
} // namespace snakecraft::wild
