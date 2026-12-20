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
void arc(Raster& r, float globe, Vec3 n, float radius, float height, Color hue, float start,
    float fraction, float width, bool dashed = false)
{
    Vec3 x = flat(X, n), z = cross(x, n);
    float a = radius / globe;
    auto point = [&](int i) {
        float u = start + fraction * i * (2 * Pi / 48);
        return (n * std::cos(a) + (x * std::cos(u) + z * std::sin(u)) * std::sin(a)) * (globe + height);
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
    float globe = planetRadius(g.world);
    float radius = g.goalRadius();
    Vec3 center = n * (globe + .13f);
    auto f = flat(r.eye - center, n);
    Color c = boss ? 0xff766d : Gold;
    arc(r, globe, n, radius, .12f, c, .44f * t, 1, .06f, true);
    for (int j = 0; j < g.players; ++j) {
        auto& s = g.snakes[j];
        if (s.binding == i) {
            arc(r, globe, n, radius, .53f, j ? Rose : Light, 0, s.progress, .105f);
        }
    }
    if (boss) {
        float wind = clamp01(1.25f - g.waveTimer);
        // Look up as the camera rises for the loop, keeping the eyes and charge visible.
        float pitch = clamp01(dot(normalized(r.eye - center), n)) * .52f;
        Vec3 gaze = normalized(f + n * pitch), up = normalized(n - f * pitch);
        starGuardian(r, center + n * (1.3f + .38f * std::sin(t * 2.1f)), up, gaze, g.world, .92f, t, wind);
        for (int j = 0; j < 3; ++j) {
            float a = t * .7f + j * 2 * Pi / 3;
            Vec3 p = normalized(
                n * globe + flat(X, n) * (2.4f * std::cos(a)) + cross(n, flat(X, n)) * (2.4f * std::sin(a)));
            p *= globe + .6f;
            Color hue = j < g.locks ? Light : Coral;
            r.pole(center + n * 1.9f, p, .045f, .045f, hue, 6, .92f);
            r.orb(p, { .24f, .24f, .24f }, hue, 7, 4, 1);
            r.sparkle(p, hue, .65f, 203, true);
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

void wake(Raster& r, const std::vector<Vec3>& path, Color hue, float t)
{
    // Streamers follow the actual bends in the trail, even in a tight turn.
    int count = std::min(16, int(path.size()) - 1);
    for (float side : { -1.f, 1.f }) {
        Vec3 prev;
        for (int j = 1; j < count; ++j) {
            float u = float(j) / count;
            Vec3 n = normalized(path[j]), edge = normalized(cross(path[j - 1] - path[j + 1], n));
            auto p = path[j] + edge * (side * (.66f + .45f * u)) + n * (.17f + .08f * std::sin(5 * t - j));
            if (j > 1) r.pole(prev, p, .07f * (1 - u), .065f * (1 - u), hue, 4, 1);
            if (j % 3 == 0) r.sparkle(p, hue, .36f, int(217 * (1 - u)), true);
            prev = p;
        }
    }
}

void lightning(Raster& r, float globe, float weather)
{
    // A single pair of branching bolts descends over the two-second warning.
    // The approaching tips telegraph the strike without a full-screen flash.
    float progress = clamp01((weather - 5) * .5f);
    for (float side : { -1.f, 1.f }) {
        Vec3 end = normalized(Vec3 { side * .38f, 1, -.15f }) * (globe + .08f);
        auto stroke = [&](float f) {
            float kink = .72f * std::sin(32 * f) * std::sin(f * Pi);
            return end + Vec3 { side * (3 * (1 - f) + kink), 12 * (1 - f), -.36f * std::sin(19 * f) };
        };
        Vec3 a = stroke(0);
        for (int j = 1; j <= 12; ++j) {
            float u = std::min(progress, j / 12.f);
            auto b = stroke(u);
            float width = .043f + .048f * progress;
            r.pole(a, b, width, width, Ivory, 4, 1);
            r.sparkle(b, 0x8c98ff, .86f, int(184 * progress), true);
            if (j == 6 || j == 9)
                r.pole(b, b - Up * 1.32f + X * (side * 1.19f), width, .002f, Light, 4, 1);
            if (u >= progress) break;
            a = b;
        }
    }
}

// The epilogue shares a lighthouse. Moored, it welcomes the six companions.
// Released, it sails beside Sol and trails falling petals from its roots.
void farfieldEnding(Raster& r, Vec3 stage, float t, bool flying)
{
    Vec3 deck = flying ? Vec3 { -4.55f, 5.62f + .31f * std::sin(t), 28 }
                       : Vec3 { 0, 3.87f, 28 };
    deck += stage;
    float width = flying ? 3.43f : 8.97f;
    auto rim = [&](int i, float y, float scale) {
        float a = i * Pi / 12;
        return deck + Vec3 { width * std::cos(a) * scale, y, 1.35f * std::sin(a) * scale };
    };
    for (int i = 0; i < 24; ++i) {
        auto a = rim(i, 0, 1), b = rim(i + 1, 0, 1);
        auto c = rim(i, -.33f, .96f), d = rim(i + 1, -.33f, .96f);
        r.face(deck, a, b, 0xffda9a, .53f);
        r.face(a, b, c, 0x6befad, .51f);
        r.face(b, c, d, 0x299e86, .61f);
        r.pole(c, d, .055f, .055f, Gold, 5, .91f);
        r.face(c, d, deck - Up * 2.05f, i % 2 ? 0x734e86 : 0x563767, .54f);
        if (i % 2) continue;
        float h = std::fmod(t * .31f + i * .267f, 1.f);
        r.sparkle(c + Vec3 { -h, -2.19f * h, 0 }, Rose, .26f, int(221 * (1 - h)), true);
    }

    float size = flying ? .69f : 1;
    auto tower = [&](float y, float h, float base, float tip, Color color) {
        r.pole(deck + Up * (y * size), deck + Up * ((y + h) * size), base * size, tip * size, color, 10,
            .78f);
    };
    tower(0, 1.75f, .78f, .47f, Ivory);
    tower(.36f, .36f, .73f, .67f, Coral);
    tower(1.31f, .34f, .578f, .514f, 0x5456b1);
    tower(1.73f, .19f, .77f, .89f, Gold);
    tower(3.36f, .69f, .91f, .07f, 0xe75660);
    tower(4.04f, .5f, .084f, .016f, Gold);
    r.sparkle(deck + Up * (4.51f * size), Gold, .53f, 226, true);
    starGem(r, deck + Up * (2.62f * size), .65f * size, t);
    for (float side : { -1.f, 1.f }) {
        Vec3 base = deck + X * (.67f * side * size);
        r.pole(base + Up * (1.9f * size), base + Up * (3.36f * size), .05f, .05f, Gold, 6, .88f);
        for (int j = 0; j < 3; ++j) {
            Vec3 root = deck + Vec3 { side * (width - .52f - j * .43f), 0, -.64f };
            float h = .5f + .31f * j;
            r.pole(root, root + Up * h, .072f, .021f, 0x453565);
            r.orb(root + Up * h, { .46f, .53f, .43f }, j % 2 ? 0xf07baa : 0xffc28e, 8, 5, .69f);
        }
    }

    if (flying) {
        starGuardian(r, stage + Vec3 { 4.15f, 4.54f, 24 }, Up, normalized(Vec3 { -.36f, 0, 1 }), 11, 1.22f,
            t, 0);
        for (int i = 0; i < SectorSize; ++i) {
            float u = float(i) / (SectorSize - 1);
            auto p = Vec3 { -2.93f + 10 * u, 4.44f - .43f * std::sin(Pi * u) + .12f * std::cos(t + i), 29 };
            starGem(r, p + stage, .28f, t + i);
        }
    } else {
        for (int i = 0; i < SectorSize; ++i) {
            float x = (i < 3 ? i - 3 : i - 2) * 2.37f;
            Vec3 foot = deck + Vec3 { x, 0, .38f };
            starCub(r, foot, Up, normalized(Vec3 { -.046f * x, 0, 1 }), SectorSize + i, 1.35f, t + i, 1);
            starGem(r, foot + Up * (3.56f + .4f * std::sin(2 * t + i)), .365f, t + i);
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
        arc(r, GlobeRadius, n, 3.3f * GlobeRadius / planetRadius(course.world), .4f, color, .43f * t, 1,
            .095f, true);
        r.pole(n * 12, n * 14, .16f, .1f, color, 6, 1);
        starGem(r, n * 14.63f, .85f, t);
    }
    auto home = frame(Up);
    if (home.z > -.1f) {
        arc(r, GlobeRadius, home, 1.9f, .45f, Lime, 0, 1, .11f);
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
        int w = view == StarView::Win ? g.world : std::clamp(index, 0, PlanetCount - 1);
        float yaw = .125f * t;
        Vec3 look = title ? Vec3 { -11, 2, 0 } : Vec3 { -12, 0, 0 };
        if (view == StarView::Intro || view == StarView::Win || view == StarView::Suns
            || view == StarView::Lanterns)
            look = { 0, 2, 0 };
        Vec3 eye { 0, 5, 40 };
        // Move the stage with the camera. The planet stays in its orbit behind
        // the cast, keeping faces legible against each world's landmarks.
        Vec3 stage;
        if (view == StarView::Crew)
            stage = { -17, 14, 16 };
        else if (view == StarView::Intro)
            stage = { 0, 3, 42 };
        else if (view == StarView::Win
            || (w >= SectorSize && (view == StarView::Suns || view == StarView::Lanterns)))
            stage = { 0, 16, 0 };
        r.beginCosmos(eye + stage, look + stage, title ? 47 : 49, w, t);
        drawPlanet(
            r, w, right(yaw), Up, -forward(yaw), t, title ? 3 : std::popcount(g.book.rescued[w]), true);
        if (title) {
            starGuardian(r, { -.3f, 5.4f + .37f * sway, 19 }, normalized(Vec3 { 0, 1, .32f }),
                normalized(Vec3 { -.42f, -.32f, 1 }), w >= SectorSize ? PlanetCount - 1 : SectorSize - 1,
                1.36f, t, .06f);
            std::vector<Vec3> trail;
            Vec3 p { -.9f, 4.15f + .07f * sway, 33.19f };
            for (int j = 0; j < 39; ++j) {
                float u = j * .38f;
                trail.push_back(p
                    + Vec3 {
                        .75f * u + .48f * std::sin(u), -.45f * std::sin(1.3f * u) - .11f * u, -.8f * u });
            }
            snake(trail, -2.62f, false, false);
            starCub(r, { 1.62f, 3.65f + .09f * sway, 34.36f }, Up, normalized(Vec3 { -.6f, 0, 1 }),
                w >= SectorSize ? SectorSize : 0, .66f, t, 1);
            for (int i = 0; i < 3; ++i)
                starGem(r, { -3.1f + .75f * i, 3.3f + .54f * i + .14f * sway, 32.f - i * .42f },
                    .19f + .065f * i, t + i);
        } else if (view == StarView::Crew) {
            starCub(r, stage + Vec3 { 0, .25f + .24f * sway, 28.5f }, Up, normalized(Vec3 { -.28f, 0, 1 }),
                w, 2.85f, t, 1);
        } else if (view == StarView::Intro) {
            std::vector<Vec3> trail;
            for (int j = 0; j < 36; ++j) {
                float u = .4f * j;
                trail.push_back(stage + Vec3 { -2.01f - .81f * u,
                    5.43f + .15f * std::sin(t * 2 - u) - .14f * u, 34.32f - .69f * u });
            }
            snake(trail, 2.27f, false, false);
            starCub(r, stage + Vec3 { 4.18f, 3.65f + .17f * sway, 28 }, Up, normalized(Vec3 { -.51f, 0, 1 }),
                w, 2.1f, t, 1);
        } else if (view == StarView::Win) {
            starGuardian(r, stage + Vec3 { -3.86f, 5.42f + .36f * sway, 23 }, Up,
                normalized(Vec3 { .34f, 0, 1 }), w, 1.19f, t, 0);
            starCub(r, stage + Vec3 { 3.78f, 3.8f + .15f * sway, 27 }, Up, normalized(Vec3 { -.4f, 0, 1 }),
                w, 1.84f, t, 1);
        } else if (w >= SectorSize && (view == StarView::Suns || view == StarView::Lanterns)) {
            farfieldEnding(r, stage, t, view == StarView::Suns);
        } else if (view == StarView::Suns || view == StarView::Lanterns) {
            bool sky = view == StarView::Suns;
            if (sky) starGuardian(r, { 0, 4.7f + .32f * sway, 24 }, Up, Z, w, 1.33f, t, 0);
            for (int i = 0; i < SectorSize; ++i) {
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
    // Planets share a radius-12 terrain mesh. Keep all physics, camera and actor
    // measurements in metres, then project them at the mesh's scale.
    const float globe = planetRadius(g.world);
    const float scale = GlobeRadius / globe;
    float wrap = s.framing;
    Vec3 offset = (frame(s.focus) - Up) * (globe * wrap * .84f);
    Vec3 eye = Vec3 { 0, globe + 10.7f + wrap * 8, 14.1f - wrap * 5 } + offset;
    Vec3 look = Vec3 { 0, globe - 2, -4.f + wrap * 3 } + offset;
    if (lens) {
        look = { 0, globe + .8f, 0 };
        eye = look - forward(lens->yaw) * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
    }
    r.beginCosmos(eye * scale, look * scale, lens ? 48 : g.players == 2 ? 66 : 59, g.world, t);
    drawPlanet(r, g.world, frame(X), frame(Up), frame(Z), t, g.count(), false);
    r.modelScale(scale);
    const bool campaign = !g.rally() && !g.circuit();
    if (campaign && (g.world == 10 || g.world == 11) && g.weather > 5) lightning(r, globe, g.weather);
    const bool magnet = campaign && (g.world == 7 || g.world == 11 || g.book.friendId == 7);

    for (auto& star : g.sparks) {
        auto n = frame(star.p);
        if (n.y < -.1f || star.respawn) continue;
        auto p = n * (globe + 1 + .12f * std::sin(t * 2 + n.z * 15));
        if (!r.visible(p, .9f)) continue;
        starGem(r, p, .48f, t + 3 * p.z);
        if (magnet) {
            for (int j = 0; j < g.players; ++j) {
                auto& pilot = g.snakes[j];
                if (!pilot.pulse || distance(pilot.p, star.p) * globe >= 9.f) continue;
                auto away = flat(n - frame(pilot.p), n);
                for (int k = 1; k <= 5; ++k)
                    r.sparkle(p + away * (.32f * k), Gold, .33f, 235 - 36 * k, true);
                break;
            }
        }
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
            float a = scale * (.122f + .063f * std::fmod(j + t * 2, 18.f));
            if (a > angle - .1f * scale) continue;
            auto p = (Up * std::cos(a) + dir * std::sin(a)) * (globe + .8f);
            r.sparkle(p, index ? Rose : Light, .24f, 205, true);
        }
    }
    for (auto& h : g.hunters) {
        Vec3 n = frame(h.p);
        if (n.y < -.2f) continue;
        auto p = n * (globe + .8f + .21f * std::sin(t * 3 + n.x));
        float charge = h.stun ? 0 : clamp01(1 - h.timer);
        starHunter(r, p, n, flat(frame(h.heading), n), g.world, 1, t, charge);
        if (h.stun) arc(r, globe, n, 1.2f, 2.4f, Gold, t, 1, .04f, true);
        if (charge > 0) {
            auto goal = frame(g.snakes[h.player].p);
            for (int j = 1; j < 24; ++j) {
                auto dir = normalized(n * (24 - j) + goal * j);
                r.sparkle(dir * (globe + 1.06f), Coral, .16f, int(223 * charge));
            }
        }
    }
    for (auto& bolt : g.meteors) {
        auto p = frame(bolt.p) * (globe + .86f);
        r.orb(p, { .24f, .24f, .24f }, 0xff6c38, 8, 5, 1);
        r.pole(p, p - frame(bolt.heading) * 1.52f, .21f, .02f, Coral, 5, 1);
        r.sparkle(p, 0xff3229, 1, 222, true);
    }
    if (g.wave) arc(r, globe, frame(g.origin), g.wave, .54f, 0xff5333, 0, 1, .16f);
    if (g.burst) {
        Vec3 n = frame(g.flash);
        for (int i = 0; i < 48; ++i) {
            float a = i * 2.4f;
            auto dir = flat(X, n) * std::cos(a) + cross(n, flat(X, n)) * std::sin(a);
            auto p = n * (globe + .8f + (1 - g.burst) * (i % 7)) + dir * ((1.1f - g.burst) * (i % 5 + 1));
            r.sparkle(p, i % 2 ? Gold : Aqua, .42f, int(245 * g.burst), true);
        }
    }
    for (int j = 0; j < g.players; ++j) {
        const auto& snakelet = g.snakes[j];
        auto n = frame(snakelet.p);
        auto color = j ? Rose : Light;
        if (snakelet.pulse > 0) {
            arc(r, globe, n, 4.15f, .58f, color, t, 1, .11f);
            arc(r, globe, n, 4.15f * std::min(1.f, snakelet.pulse), 1.12f, color, -t, 1, .06f, true);
        }
        if (snakelet.down) {
            arc(r, globe, n, 2, .28f, Coral, t, 1, .09f);
            r.sparkle(n * (globe + 1.8f), Coral, 1.f, 255, true);
        }
        if (n.y < -.12f) continue;
        std::vector<Vec3> path;
        for (auto v : snakelet.body) {
            auto b = frame(v);
            if (b.y < -.06f && path.size() > 4) break;
            path.push_back(b * (globe + .43f));
        }
        if (campaign && !snakelet.down && snakelet.binding < 0 && snakelet.speed > 4) {
            bool surfing = snakelet.powered && (g.world == 6 || g.book.friendId == 6);
            bool gust = snakelet.pulse && (g.world == 9 || g.world == 11 || g.book.friendId == 9);
            if (surfing || gust) wake(r, path, gust ? Light : Gold, t);
        }
        auto facing = frame(snakelet.heading);
        suit_ = Outfits.at(j ? (outfit == 2 ? 1 : 2) : outfit);
        snake(
            path, std::atan2(facing.x, -facing.z), snakelet.powered || snakelet.pulse > 0, snakelet.hurt > 0);
        if (j == index && g.book.friendId >= 0 && !g.rally()) {
            auto p = normalized(n * globe + cross(facing, n) * 2.35f - facing * .82f);
            starCub(r, p * (globe + .77f + .18f * sway), p, flat(facing * .8f + Z * .49f, p),
                g.book.friendId, .67f, t, 1);
        }
    }
    r.modelScale(1);
    r.finish(g.players == 1 ? 0 : index + 1);
}
} // namespace snakecraft::wild
