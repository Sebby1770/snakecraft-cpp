#include "Island.hpp"
#include "PlanetCode.hpp"
#include "Planets.hpp"
#include "StarBeasts.hpp"
#include "Starcoil.hpp"
#include <bit>

namespace snakecraft::wild {
namespace {
constexpr Vec3 X { 1, 0, 0 }, Z { 0, 0, 1 };
constexpr Color Light = 0x74fff3, Rose = 0xff70c0;
Vec3 flat(Vec3 a, Vec3 normal)
{
    Vec3 v = a - normal * dot(a, normal);
    if (length(v) < .0001f) v = cross(normal, std::abs(normal.x) < .9f ? X : Z);
    return normalized(v);
}
struct Basis {
    Vec3 right, vertical, back;
    Vec3 operator()(Vec3 p) const { return { dot(right, p), dot(vertical, p), dot(back, p) }; }
};
void arc(Raster& r, Vec3 n, float radius, float height, Color hue, float start, float fraction, float width,
    bool dashed = false)
{
    Vec3 x = flat(X, n), z = cross(x, n);
    float a = radius / GlobeRadius;
    auto point = [&](int i) {
        float u = start + fraction * i * (2 * Pi / 48);
        return (n * std::cos(a) + (x * std::cos(u) + z * std::sin(u)) * std::sin(a)) * (GlobeRadius + height);
    };
    auto prev = point(0);
    for (int j = 1; j <= 48; ++j) {
        auto p = point(j);
        if (!dashed || j % 3) r.pole(prev, p, width, width, hue, 5, .94f);
        if (j % 8 == 0) r.sparkle(p, hue, .37f, 145, true);
        prev = p;
    }
}
void pod(Raster& r, Vec3 n, int i, const Starcoil& g, float t)
{
    if (n.y < -.52f) return;
    bool boss = g.boss();
    float radius = g.goalRadius();
    Vec3 center = n * (GlobeRadius + .13f);
    auto f = flat(r.eye - center, n);
    Color c = boss ? 0xff766d : Gold;
    arc(r, n, radius, .12f, c, .44f * t, 1, .06f, true);
    for (int j = 0; j < g.players; ++j) {
        auto& s = g.snakes[j];
        if (s.binding == i) {
            arc(r, n, radius, .53f, j ? Rose : Light, 0, s.progress, .105f);
        }
    }
    if (boss) {
        float wind = clamp01(1.25f - g.waveTimer);
        starGuardian(r, center + n * (1.3f + .38f * std::sin(t * 2.1f)), n, f, g.world, .92f, t, wind);
        for (int j = 0; j < 3; ++j) {
            float a = t * .7f + j * 2 * Pi / 3;
            Vec3 p = normalized(
                n * 12 + flat(X, n) * (2.4f * std::cos(a)) + cross(n, flat(X, n)) * (2.4f * std::sin(a)));
            Color hue = j < g.locks ? Light : Coral;
            r.pole(center + n * 1.9f, p * 12.6f, .045f, .045f, hue, 6, .92f);
            r.orb(p * 12.6f, { .24f, .24f, .24f }, hue, 7, 4, 1);
            r.sparkle(p * 12.6f, hue, .65f, 203, true);
        }
    } else {
        if (!g.rally())
            starCub(r, center, n, f, g.world, 1.07f, t, 0);
        else
            starGem(r, center + n * (1.6f + .23f * std::sin(t * 2)), 1.25f, t);
        for (int j = 0; j < 16; ++j) {
            float a = j * Pi / 8 + t;
            auto p = center + (f * std::cos(a) + cross(n, f) * std::sin(a)) * 1.54f
                + n * std::fmod(t + j * .318f, 3.3f);
            r.sparkle(p, Gold, .23f, 175, true);
        }
    }
}
}

void Island::previewCourse(const PlanetCode& course, int cursor, int nest, float t)
{
    Vec3 normal = PlanetCode::normal(cursor);
    Vec3 north = flat(Up, normal);
    Basis frame { cross(north, normal), north, normal };
    r.beginCosmos({ 0, 0, 44 }, { -12.7f, 0, 0 }, 47, course.world, t);
    drawPlanet(r, course.world, frame(X), frame(Up), frame(Z), t, 3, true);
    for (int j = 0; j < 3; ++j) {
        auto n = frame(course.site(j));
        if (n.z < -.16f) continue;
        auto color = j == nest ? Gold : Aqua;
        arc(r, n, 3.3f, .4f, color, .43f * t, 1, .095f, true);
        r.pole(n * 12, n * 14, .16f, .1f, color, 6, 1);
        starGem(r, n * 14.63f, .85f, t);
    }
    auto home = frame(Up);
    if (home.z > -.1f) {
        arc(r, home, 1.9f, .45f, Lime, 0, 1, .11f);
        r.pole(home * 12, home * 15, .12f, .1f, Ivory, 6, .77f);
        auto pole = home * 15;
        r.face(pole, pole - home * 1.2f, pole + X * 1.9f - home * .6f, Lime, .84f);
    }
    r.finish();
}

void Island::starWorld(
    const Starcoil& g, float t, std::size_t outfit, StarView view, int index, const PhotoLens* lens)
{
    time_ = t;
    preview_ = view != StarView::Play;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    const float sway = std::sin(t * 1.6f);
    if (preview_) {
        bool title = view == StarView::Cover;
        int w = view == StarView::Win ? g.world : std::clamp(index, 0, 5);
        float yaw = .125f * t;
        Vec3 look = title ? Vec3 { -11, 2, 0 } : Vec3 { -12, 0, 0 };
        if (view == StarView::Intro || view == StarView::Win || view == StarView::Suns
            || view == StarView::Lanterns)
            look = { 0, 2, 0 };
        Vec3 eye { 0, 5, 40 };
        r.beginCosmos(eye, look, title ? 47 : 49, w, t);
        drawPlanet(
            r, w, right(yaw), Up, -forward(yaw), t, title ? 3 : std::popcount(g.book.rescued[w]), true);
        if (title) {
            starGuardian(r, { -.3f, 5.4f + .37f * sway, 19 }, normalized(Vec3 { 0, 1, .32f }),
                normalized(Vec3 { -.42f, -.32f, 1 }), 5, 1.36f, t, .06f);
            std::vector<Vec3> trail;
            Vec3 p { -.69f, 3.34f + .07f * sway, 33.64f };
            for (int j = 0; j < 39; ++j) {
                float u = j * .38f;
                trail.push_back(p
                    + Vec3 {
                        .75f * u + .48f * std::sin(u), -.45f * std::sin(1.3f * u) - .11f * u, -.8f * u });
            }
            snake(trail, -2.62f, false, false);
            starCub(r, { 2.25f, 1.62f + .16f * sway, 31.76f }, Up, normalized(Vec3 { -.6f, 0, 1 }), 0, 1.01f,
                t, 1);
            for (int i = 0; i < 3; ++i)
                starGem(r, { -3.1f + .75f * i, 3.3f + .54f * i + .14f * sway, 32.f - i * .42f },
                    .19f + .065f * i, t + i);
        } else if (view == StarView::Crew) {
            starCub(
                r, { 0, -.25f + .24f * sway, 28.5f }, Up, normalized(Vec3 { -.28f, 0, 1 }), w, 2.85f, t, 1);
        } else if (view == StarView::Intro) {
            std::vector<Vec3> trail;
            for (int j = 0; j < 26; ++j) {
                float u = .4f * j;
                trail.push_back(
                    { -1.73f - .81f * u, 5.43f + .15f * std::sin(t * 2 - u) - .14f * u, 34.32f - .69f * u });
            }
            snake(trail, 2.27f, false, false);
            starCub(
                r, { 2.85f, 3.65f + .17f * sway, 28 }, Up, normalized(Vec3 { -.51f, 0, 1 }), w, 2.1f, t, 1);
        } else if (view == StarView::Win) {
            starGuardian(
                r, { -2.6f, 5.42f + .36f * sway, 23 }, Up, normalized(Vec3 { .34f, 0, 1 }), w, 1.19f, t, 0);
            starCub(
                r, { 3.78f, 3.8f + .15f * sway, 27 }, Up, normalized(Vec3 { -.4f, 0, 1 }), w, 1.84f, t, 1);
        } else if (view == StarView::Suns || view == StarView::Lanterns) {
            bool sky = view == StarView::Suns;
            if (sky) starGuardian(r, { 0, 4.7f + .32f * sway, 24 }, Up, Z, w, 1.33f, t, 0);
            for (int i = 0; i < 6; ++i) {
                float x = (i - 2.5f) * 2.78f, y = 7.8f + .42f * std::sin(2 * t + i);
                if (!sky)
                    starCub(
                        r, { x, 3.9f, 28 }, Up, normalized(Vec3 { -.055f * x, 0, 1 }), i, 1.23f, t + i, 1);
                starGem(r, { x, sky ? y + .72f : y, 28 }, sky ? .65f : .43f, t + i);
            }
        }
        r.finish();
        return;
    }

    const auto& s = g.snakes[index];
    const Basis frame { normalized(cross(s.camera, s.p)), s.p, -s.camera };
    float wrap = s.framing;
    Vec3 offset = (frame(s.focus) - Up) * (GlobeRadius * wrap * .84f);
    Vec3 eye = Vec3 { 0, 22.7f + wrap * 8, 14.1f - wrap * 5 } + offset;
    Vec3 look = Vec3 { 0, 10, -4.f + wrap * 3 } + offset;
    if (lens) {
        look = { 0, 12.8f, 0 };
        eye = look - forward(lens->yaw) * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
    }
    r.beginCosmos(eye, look, lens ? 48 : g.players == 2 ? 66 : 59, g.world, t);
    drawPlanet(r, g.world, frame(X), frame(Up), frame(Z), t, g.count(), false);

    for (auto& star : g.sparks) {
        auto n = frame(star.p);
        if (n.y < -.1f || star.respawn) continue;
        auto p = n * (13.f + .12f * std::sin(t * 2 + n.z * 15));
        if (r.visible(p, .9f)) starGem(r, p, .48f, t + 3 * p.z);
    }
    if (g.boss())
        pod(r, frame(g.goal(index)), s.target, g, t);
    else
        for (int j = 0; j < 3; ++j)
            if (!(g.rescued & (1u << j))) pod(r, frame(g.sites[j]), j, g, t);

    if (!lens && s.binding < 0) {
        auto dest = frame(g.goal(index));
        Vec3 dir = flat(dest, Up);
        float angle = std::acos(std::clamp(dest.y, -1.f, 1.f));
        for (int j = 0; j < 18; ++j) {
            float a = .122f + .063f * std::fmod(j + t * 2, 18.f);
            if (a > angle - .1f) break;
            auto p = (Up * std::cos(a) + dir * std::sin(a)) * 12.8f;
            r.sparkle(p, index ? Rose : Light, .24f, 205, true);
        }
    }
    for (auto& h : g.hunters) {
        Vec3 n = frame(h.p);
        if (n.y < -.2f) continue;
        auto p = n * (12.8f + .21f * std::sin(t * 3 + n.x));
        float charge = h.stun ? 0 : clamp01(1 - h.timer);
        starHunter(r, p, n, flat(frame(h.heading), n), g.world, 1, t, charge);
        if (h.stun) arc(r, n, 1.2f, 2.4f, Gold, t, 1, .04f, true);
        if (charge > 0) {
            auto goal = frame(g.snakes[h.player].p);
            for (int j = 1; j < 24; ++j) {
                auto dir = normalized(n * (24 - j) + goal * j);
                r.sparkle(dir * 13.06f, Coral, .16f, int(223 * charge));
            }
        }
    }
    for (auto& bolt : g.meteors) {
        auto p = frame(bolt.p) * 12.86f;
        r.orb(p, { .24f, .24f, .24f }, 0xff6c38, 8, 5, 1);
        r.pole(p, p - frame(bolt.heading) * 1.52f, .21f, .02f, Coral, 5, 1);
        r.sparkle(p, 0xff3229, 1, 222, true);
    }
    if (g.wave) arc(r, frame(g.origin), g.wave, .54f, 0xff5333, 0, 1, .16f);
    if (g.burst) {
        Vec3 n = frame(g.flash);
        for (int i = 0; i < 48; ++i) {
            float a = i * 2.4f;
            auto dir = flat(X, n) * std::cos(a) + cross(n, flat(X, n)) * std::sin(a);
            auto p = n * (12.8f + (1 - g.burst) * (i % 7)) + dir * ((1.1f - g.burst) * (i % 5 + 1));
            r.sparkle(p, i % 2 ? Gold : Aqua, .42f, int(245 * g.burst), true);
        }
    }
    for (int j = 0; j < g.players; ++j) {
        const auto& snakelet = g.snakes[j];
        auto n = frame(snakelet.p);
        auto color = j ? Rose : Light;
        if (snakelet.pulse > 0) {
            arc(r, n, 4.15f, .58f, color, t, 1, .11f);
            arc(r, n, 4.15f * std::min(1.f, snakelet.pulse), 1.12f, color, -t, 1, .06f, true);
        }
        if (snakelet.down) {
            arc(r, n, 2, .28f, Coral, t, 1, .09f);
            r.sparkle(n * 13.8f, Coral, 1.f, 255, true);
        }
        if (n.y < -.12f) continue;
        std::vector<Vec3> path;
        for (auto v : snakelet.body) {
            auto b = frame(v);
            if (b.y < -.06f && path.size() > 4) break;
            path.push_back(b * 12.43f);
        }
        auto facing = frame(snakelet.heading);
        suit_ = Outfits.at(j ? (outfit == 2 ? 1 : 2) : outfit);
        snake(
            path, std::atan2(facing.x, -facing.z), snakelet.powered || snakelet.pulse > 0, snakelet.hurt > 0);
        if (j == index && g.book.friendId >= 0 && !g.rally()) {
            auto p = normalized(n * 12.f + cross(facing, n) * 2.35f - facing * .82f);
            starCub(r, p * (12.77f + .18f * sway), p, flat(facing * .8f + Z * .49f, p), g.book.friendId, .67f,
                t, 1);
        }
    }
    r.finish(g.players == 1 ? 0 : index + 1);
}
} // namespace snakecraft::wild
