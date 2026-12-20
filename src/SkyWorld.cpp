#include "Archipelago.hpp"
#include "Island.hpp"
#include "PostArt.hpp"
#include "SkyBeasts.hpp"
#include "SkyTown.hpp"
#include "Skyhold.hpp"

namespace snakecraft::wild {
namespace {
constexpr Color colors[] { 0xf5c647, 0xff8eb0, 0xfb7b32, 0x58deee, 0x37d890, 0xf7bc4a, 0xd050fa, 0xd3464e,
    0x457aff, 0x9474ff };
void box(Raster& r, Vec3 p, Vec3 size, float yaw, Color color, float glow = .24f)
{
    Vec3 x = right(yaw) * size.x, f = forward(yaw) * size.z, h = Up * size.y;
    auto quad = [&](Vec3 center, Vec3 a, Vec3 b) {
        r.face(center - a - b, center + a - b, center + a + b, color, glow);
        r.face(center - a - b, center + a + b, center - a + b, color, glow);
    };
    for (int sign : { -1, 1 }) {
        quad(p + x * sign, h, f);
        quad(p + h * sign, x, f);
        quad(p + f * sign, x, h);
    }
}
void cargo(Raster& r, Vec3 p, bool gem, bool chest, float t)
{
    if (!r.visible(p, 1.6f) || distance(p, r.eye) < 1.52f) return;
    p.y += .16f * std::sin(2 * t + p.x);
    auto hue = chest ? Gold : gem ? Aqua : 0xffa45b;
    r.sparkle(p, hue, 1.03f, 138);
    if (distance(p, r.eye) > 42) {
        r.orb(p, { .5f, .55f, .5f }, hue, 5, 3, .87f);
        return;
    }
    float angle = .58f * t + p.z;
    if (gem) {
        for (int i = 0; i < 6; ++i) {
            auto a = p + forward(angle + i * Pi / 3) * .54f;
            auto b = p + forward(angle + (i + 1) * Pi / 3) * .54f;
            r.face(a, b, p + Up * .84f, i % 2 ? 0x59fff8 : 0xf1ffff, .74f);
            r.face(a, b, p - Up * .77f, i % 2 ? 0x158dff : 0x6c69ff, .63f);
        }
        r.sparkle(p + Up * .69f, Ivory, .37f, 185, true);
        return;
    }
    auto x = right(angle), f = forward(angle);
    float width = chest ? .79f : .54f;
    auto rim = chest ? Gold : 0xf5c173;
    box(r, p, { width, .46f, .49f }, angle, chest ? 0x7c2f3a : 0xb16023);
    for (int sign : { -1, 1 }) {
        box(r, p + Up * (sign * .43f), { width + .03f, .065f, .54f }, angle, rim);
        box(r, p + x * (sign * (width - .105f)), { .07f, .47f, .53f }, angle, rim);
        if (!chest) {
            r.pole(p + f * (sign * .52f) - Up * .35f - x * .36f, p + f * (sign * .52f) + Up * .35f + x * .36f,
                .065f, .065f, rim, 5);
        } else {
            box(r, p + Up * .17f, { width + .03f, .046f, .54f }, angle, rim);
            box(r, p + f * (sign * .55f) + Up * .1f, { .14f, .14f, .055f }, angle, Gold);
        }
    }
    if (chest) starGem(r, p + Up * .94f, .44f, t);
}

void gate(Raster& r, Vec3 pos, Vec3 side, float t, bool active)
{
    if (!r.visible(pos, 3.5f)) return;
    for (int i = 0; i < 32; ++i) {
        auto pt = [&](float j) {
            float a = j * Pi / 16 + t * .41f;
            return pos + 2.96f * (side * std::sin(a) + Up * std::cos(a));
        };
        auto tint = active ? (i % 4 ? 0xffb12c : Ivory) : (i % 4 ? 0x51ade9 : Aqua);
        r.pole(pt(i), pt(i + 1), active ? .107f : .055f, active ? .109f : .056f, tint, 5, .98f);
        if (active && !(i % 4)) {
            r.orb(pt(i), { .17f, .17f, .17f }, Ivory, 7, 4, 1);
            r.sparkle(pt(i), Gold, .65f, 172, true);
        }
    }
}

void villager(Raster& r, Vec3 p, int i, float t)
{
    if (!r.visible(p + Up, 2) || distance(p, r.eye) < 1.55f) return;
    float yaw = std::atan2(r.eye.x - p.x, p.z - r.eye.z);
    Vec3 f = forward(yaw), x = right(yaw);
    auto color = colors[i];
    auto scarf = colors[(i + 3) % 9];
    auto head = p + Up * (1.42f + .083f * std::sin(t * 2 + i));
    r.disc(p, .92f, .8f, 0x301d59, 130);
    if (distance(p, r.eye) > 32) {
        r.pole(p, head, .54f, .32f, color, 6);
        r.orb(head, { .64f, .54f, .58f }, color, 8, 4);
        return;
    }
    r.orb(p + Up * .28f, { .81f, .32f, .71f }, color, 12, 6);
    r.pole(p + Up * .34f, head, .44f, .28f, color, 9);
    r.pole(head - Up * .39f, head - Up * .23f, .45f, .42f, scarf, 10, .45f);
    r.orb(head, { .64f, .55f, .57f }, color, 12, 7, .41f, yaw);
    r.orb(head + f * .31f - Up * .13f, { .58f, .28f, .49f }, 0xffeba1, 10, 6, .43f, yaw);
    r.orb(head + f * .33f, { .58f, .26f, .51f }, color, 10, 6, .43f, yaw);
    for (int s : { -1, 1 }) {
        auto eye = head + f * .42f + Up * .25f + x * (s * .37f);
        r.orb(eye, { .19f, .21f, .21f }, Ivory, 9, 5, .56f);
        r.orb(eye + f * .061f, { .161f, .184f, .18f }, 0x0d153a, 9, 5, .5f);
        r.orb(eye + f * .224f + Up * .069f, { .057f, .057f, .057f }, Ivory, 6, 3, 1);
        r.orb(head + f * .812f + x * (s * .14f) + Up * .045f, { .032f, .039f, .036f }, Ink, 6, 3);
    }
    auto cap = head + Up * .51f;
    r.pole(cap - Up * .105f, cap, .59f, .5f, scarf, 12, .4f);
    r.pole(cap, cap + Up * (i % 2 ? .43f : .22f), .43f, i % 2 ? .045f : .43f, scarf, 10, .4f);
    r.orb(cap + f * .47f, { .084f, .084f, .084f }, Gold, 6, 3, 1);
}
void residents(Raster& r, const Skyhold& s, float time)
{
    auto home = Isles[0].pos;
    if (distance(home, r.eye) > 61) return;
    villager(r, home + Vec3 { 2, .1f, -4 }, 0, time);
    for (int i = 1; i <= 8; ++i) {
        if (!s.log.safe(i)) continue;
        Vec3 p = home
            + forward(Pi / 4 * i + .13f * std::sin(time * .48f + i)) * (5.3f + .48f * std::sin(time + i));
        villager(r, p, i, time);
    }
}
void magic(Raster& r, const Skyhold& s, float t)
{
    for (auto& shot : s.shots) {
        Vec3 p = shot.p;
        auto shade = shot.hostile ? 0xff3229 : 0x35eeff;
        r.orb(p, { .27f, .27f, .27f }, shade, 9, 5, 1);
        r.pole(
            p, p - normalized(shot.velocity) * 1.62f, .24f, .014f, shot.hostile ? 0xff8417 : 0x2f97ff, 7, 1);
        r.sparkle(p, shade, .96f, 231, true);
    }
    if (s.flash > 0)
        for (int i = 0; i < 38; ++i) {
            auto dir = normalized(forward(2.4f * i) + Up * (std::sin(i * 1.3f) * 1.46f));
            auto p = s.burst + dir * (1 - s.flash) * (.56f + float(i % 5));
            r.sparkle(p, i % 2 ? Gold : Aqua, .42f, int(220 * s.flash), true);
        }
    if (s.shield > 0)
        for (int j = 0; j < 3; ++j)
            for (int i = 0; i < 32; ++i) {
                float a = i * Pi / 16 + t * 3;
                Vec3 dir = forward(t + j * Pi / 3) * std::cos(a) + Up * std::sin(a);
                r.sparkle(s.head() + dir * 2.32f, Aqua, .3f, 140, i % 6 == 0);
            }
}

void patrols(Raster& r, const Skyhold& s, float t)
{
    for (auto& e : s.enemies) {
        if (distance(e.p, r.eye) < (e.dragon() ? 3 : 1.35f)) continue;
        if (e.dragon())
            skyDragon(r, e.p, e.yaw, 1.2f, t, e.warning());
        else
            skyRaider(r, e.p, e.yaw, 1.14f, t, e.warning(), e.type);
        if (e.hurt > 0) r.sparkle(e.p - r.aim * 1.05f, Gold, 1.7f, int(225 * e.hurt / .16f), true);
        if (e.warning() > .02f) {
            auto at = e.p + forward(e.yaw) * (e.dragon() ? 3.25f : 1.15f) + Up * (e.dragon() ? .96f : 0.f);
            r.sparkle(at, 0xff3f21, e.warning() * 2, 206, true);
            for (int i = 0; i < 13; ++i) {
                auto p = at + (s.head() - at) * (i / 14.f);
                r.sparkle(p, Coral, .14f, int(185 * e.warning()));
            }
        }
    }
}

void markers(Raster& r, const Skyhold& s, float t)
{
    for (int i = 0; i < 10; ++i) {
        auto p = Isles[i].pos;
        if (!r.visible(p + Up * 5, 24)) continue;
        float d = distance(r.eye, p);
        if (!s.log.safe(i) && (Trials[i] == SkyTrial::Battle || i == 9)) {
            if (d < 85) {
                for (int j = 0; j < 20; ++j)
                    r.sparkle(p + Up * (j * .64f), Coral, 1.14f, 86);
            }
        }
        if (d > 54) continue;
        if (!s.log.safe(i) && i != 9) {
            int first = s.log.progress[i];
            if (Trials[i] == SkyTrial::Rings) {
                for (int k = first; k < s.count(i); ++k) {
                    auto point = s.marker(i, k);
                    auto prev = k ? s.marker(i, k - 1) : s.head();
                    auto side = normalized(cross(point - prev, Up));
                    if (length(side) < .1f) side = right(s.yaw);
                    gate(r, point, side, t, k == first);
                }
            } else if (Trials[i] == SkyTrial::Sparks) {
                for (int k = first; k < s.count(i); ++k)
                    starGem(r, s.marker(i, k), k == first ? 1.1f : .55f, t + k);
            }
            villager(r, p + Up * .08f, i, t);
        }
        for (int j = i * 3; j < i * 3 + 3; ++j)
            if (!s.log.respawn[j]) cargo(r, Skyhold::crate(j), j % 3 == 2, false, t);
        if (!(s.log.chests & (1u << i))) cargo(r, Skyhold::chest(i), false, true, t);
    }
    auto delta = s.destination() - s.head();
    if (length(delta) < 3) return;
    auto dir = normalized(delta);
    for (int i = 0; i < 17; ++i) {
        float u = std::fmod(i + t * 1.8f, 17.f);
        if (u + 3 > length(delta)) continue;
        auto p = s.head() + dir * (2.3f + u) + Up * (.64f + .14f * std::sin(2 * t - u));
        r.sparkle(p, Gold, .28f, 167, true);
    }
}
} // namespace

void Island::skyWorld(const Skyhold& s, float t, float yaw, std::size_t outfit, SkyView view,
    const PhotoLens* lens, int site, const SkyPost* post)
{
    preview_ = view == SkyView::Title;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    time_ = t;
    float sway = std::sin(.76f * t);
    auto home = Isles.front().pos;
    if (preview_) {
        Vec3 eye { .1f * sway, 16, 46 }, look { 0, 14.62f, 36 };
        r.beginSky(eye, look, 46, 0, .18f, t);
        drawArchipelago(r, t, eye);
        drawTown(r, t, eye, { 2, 2, 1, 2, 1, 2 }, Fleet);
        float bob = .18f * std::sin(t * 1.5f);
        skyDragon(r, { 6.27f + .31f * sway, 16.44f + bob, 29 }, -2.39f, 1.03f, t, .02f);
        Vec3 p { 1.08f, 15.36f + .11f * std::sin(t * 1.7f), 39.93f };
        std::vector<Vec3> trail;
        for (int i = 0; i < 18; ++i) {
            float u = .43f * i;
            trail.push_back(p
                + Vec3 { .62f * u + .33f * std::sin(u * 1.35f) * std::sin(1.35f * t - u),
                    -.32f * std::sin(1.5f * u) - .15f * u, -.83f * u });
        }
        wings(r, trail[2], -2.58f, t, Aqua);
        snake(trail, -2.58f, false, false);
        r.finish();
        return;
    }
    bool overview = view == SkyView::Village || view == SkyView::Harbor;
    if (overview) {
        Vec3 eye { 14.f + 1.42f * sway, 22, 41 }, aim { -10, 3, 12 };
        if (view == SkyView::Harbor) {
            eye = { -10 + 1.38f * sway, 13, 41 };
            aim = { -10, 5.8f, 11 };
        }
        r.beginSky(eye, aim, 53, s.night(), s.dusk(), t);
        drawArchipelago(r, t, eye);
        drawTown(r, t, eye, s.log.levels, s.log.freed);
        residents(r, s, t);
        if (view == SkyView::Harbor) {
            skyDragon(r, { -5, 12 + .38f * sway, 26 }, -2.34f, 1.16f, t, .08f, true);
        } else if (site >= 0 && site < 6) {
            constexpr Vec3 lots[] = { { -8, 0, -6 }, { -11, 0, 1 }, { -7, 0, 8 }, { 8, 0, -6 }, { 11, 0, 1 },
                { 7, 0, 8 } };
            Vec3 center = home + lots[site] + Up * .26f;
            for (int i = 0; i < 42; ++i) {
                auto q = center + forward(i * 2 * Pi / 42 + t * .7f) * 3.6f;
                r.sparkle(q, Gold, .43f, 186, i % 3 == 0);
            }
            starGem(r, center + Up * (s.log.levels[site] ? 8.3f : 2.f), .84f, t);
        }
        r.finish();
        return;
    }

    if (view == SkyView::Ending) {
        r.beginSky({ 0, 14, 41 }, { 0, 13, 25 }, 46, 0, .8f, t);
        drawArchipelago(r, t, r.eye);
        drawTown(r, t, r.eye, s.log.levels, s.log.freed);
        skyDragon(r, { 1.38f, 13.4f + .24f * sway, 28 }, -2.6f, 1.19f, t, 0, true);
        skyDragon(r, { -4, 14 + .15f * sway, 30 }, 2.26f, .58f, t, 0, false);
        for (int i = 0; i < 66; ++i) {
            float u = std::fmod(i * .618f + t * .31f, 1.f);
            r.sparkle({ 14 * std::sin(2.4f * i), 9.f + u * 11, 28 + 3 * sway * std::cos(3.2f * i) }, Gold,
                .48f, 162, true);
        }
        r.finish();
        return;
    }
    auto p = s.head();
    auto f = forward(yaw);
    auto eye = p - f * 10.f + Up * (4.25f - .09f * s.lift);
    auto aim = p + f * 7.3f + Up * (1.04f + .15f * s.lift);
    if (lens) {
        aim = p + Up * .25f;
        eye = aim - forward(lens->yaw) * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
    }
    eye.y = std::max(eye.y, Skyhold::floor(eye));
    r.beginSky(eye, aim, lens ? 50.f : 60.f + (t > 0 ? 15 * s.dash : 0), s.night(), s.dusk(), t);
    drawArchipelago(r, t, p);
    drawTown(r, t, p, s.log.levels, s.log.freed);
    residents(r, s, t);
    if (!s.patrol) markers(r, s, t);
    patrols(r, s, t);
    magic(r, s, t);
    if (post) drawPost(r, *post, t);
    if (s.log.levels[4] || s.log.endings) {
        auto baby = p + right(s.yaw) * 3.32f + Up * (1.63f + .21f * sway) - forward(s.yaw) * .47f;
        skyDragon(r, baby, s.yaw - .7f, .34f, t, .03f, true);
    }
    for (auto& island : Isles)
        if (distance(Vec3 { p.x, island.pos.y, p.z }, island.pos) < island.radius - 1)
            r.disc({ p.x, island.pos.y + .06f, p.z }, 1.75f, 1.35f, Ink, 99);
    auto trail = s.body;
    for (int i = 1; i < int(trail.size()); ++i) {
        if (distance(trail[i], eye) < 1.65f && i > 6) {
            trail.resize(i);
            break;
        }
        Vec3 across = normalized(cross(trail[i - 1] - trail[i], Up));
        trail[i] += across * (.036f * std::min(i, 18) * std::sin(i * .62f - t * 3.8f));
    }
    wings(r, trail[2], s.yaw, t, s.shield ? Gold : Aqua);
    snake(trail, s.yaw, s.shield > 0, s.hurt > .75f);
    r.finish();
}
} // namespace snakecraft::wild
