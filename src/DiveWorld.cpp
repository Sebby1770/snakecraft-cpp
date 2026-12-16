#include "Island.hpp"
#include "Reef.hpp"
#include "SeaLife.hpp"
#include "Tidebound.hpp"

namespace snakecraft::wild {
namespace {
void bubble(Raster& r, Vec3 at, float radius)
{
    if (!r.visible(at, radius)) return;
    // The interior stays clear so that schools of fish are visible through the bubbles.
    auto point = [&](float angle) {
        return at + radius * (r.side * std::cos(angle) + r.up * std::sin(angle));
    };
    for (int j = 0; j < 12; ++j) {
        float a = j * Pi / 6;
        float width = (j == 4 ? .089f : .036f) * radius;
        r.pole(point(a), point(a + Pi / 6), width, width, j == 4 || j == 10 ? 0xf4ffff : 0x6de8ff, 3, .9f);
    }
    r.sparkle(point(2.31f), 0xd6ffff, radius * .56f, 158, true);
}

void halo(Raster& r, Vec3 pos, Vec3 side, float radius, Color color, float time, bool solid)
{
    constexpr int n = 36;
    for (int i = 0; i < n; ++i) {
        float a = 2 * Pi * i / n + time;
        auto pt = [&](float t) { return pos + (side * std::sin(t) + Up * std::cos(t)) * radius; };
        if (solid) {
            auto b = a + 2 * Pi / n;
            r.pole(pt(a), pt(b), .085f, .085f, i % 3 ? color : Ivory, 6, .96f);
            if (!(i % 3)) r.orb(pt(a), { .135f, .135f, .135f }, Gold, 6, 4, 1);
        }
        if (!(i % 2)) r.sparkle(pt(a), color, .36f, 152, i % 6 == 0);
    }
}

void chime(Raster& r, Vec3 p, float time, bool lit)
{
    auto color = lit ? Gold : 0xb78bf9;
    auto v = p + Up * (.13f * std::sin(2 * time));
    r.pole(v - Up * .1f, v + Up * .58f, .61f, .37f, color, 12, .64f);
    r.pole(v - Up * .29f, v - Up * .1f, .75f, .61f, 0xffba44, 12, .6f);
    r.pole(v - Up * .37f, v - Up * .29f, .77f, .76f, 0xfff6a4, 12, .77f);
    r.orb(v + Up * .56f, { .37f, .29f, .37f }, color, 12, 6, .65f);
    r.orb(v - Up * .44f, { .2f, .21f, .2f }, 0xff8442, 8, 5, .8f);
    r.pole(v + Up * .82f, p + Up * 1.42f, .045f, .021f, Aqua, 5, .73f);
    r.sparkle(v + Up * .25f, color, 1.45f, 154);
}

void treasures(Raster& r, const Dive& d, float t)
{
    for (int i = 0; i < 3; ++i) {
        if (d.found(i)) continue;
        Vec3 p = d.treasure[i] + Up * (.17f * std::sin(t * 2 + i));
        if (!r.visible(p, 1)) continue;
        for (int j = -4; j <= 4; ++j) {
            Vec3 dir = forward(j * .38f + t * .53f);
            Vec3 tip = p + dir * .72f - Up * .33f;
            r.pole(p - Up * .69f, tip, .058f, .13f, j % 2 ? 0xd95492 : 0xffadc8, 6, .74f);
            r.orb(tip, { .126f, .085f, .128f }, 0xffe3bb, 7, 4, .85f);
        }
        r.orb(p, { .38f, .38f, .38f }, 0xffd7fe, 16, 8, .88f);
        r.sparkle(p, 0xff9aed, 1.28f, 148);
        r.sparkle(p + Up * .24f - r.side * .17f - r.aim * .27f, 0xffffff, .51f, 225, true);
    }
}

void guideLight(Raster& r, const Dive& d, float t)
{
    auto v = d.target() - d.head();
    float dist = length(v);
    if (dist < 3.1f) return;
    v = normalized(v);
    for (int i = 0; i < 14; ++i) {
        float u = std::fmod(t * 1.65f + i, 14.f);
        float l = 1.7f + u * .72f;
        if (l >= dist - 1) continue;
        auto p = d.head() + v * l + Up * (.29f + .11f * std::sin(t * 3 - u));
        Color c = d.seeking ? 0xffb6fa : 0xffe389;
        r.orb(p, { .055f, .055f, .055f }, c, 5, 3, 1);
        r.sparkle(p, c, .27f, 156, i % 3 == 0);
    }
}

// Bellhaven sails on the flat centre of the manta's back. The outskirts
// pitch with the strokes of her fins, while the centre of town stays level.
void homecoming(Raster& r, bool high, float t)
{
    Vec3 origin { .54f * std::sin(.64f * t), 5.42f + .16f * std::sin(t * 1.73f), 2.5f };
    float yaw = -2.23f + .06f * std::sin(.4f * t);
    auto side = right(yaw), f = forward(yaw);
    seaManta(r, origin, yaw, 3.18f, t);
    for (int i = -2; i <= 2; ++i) {
        for (int j = -1; j <= 1; ++j) {
            if (std::abs(i) + std::abs(j) > 2) continue;
            float u = std::abs(i) * .116f;
            auto base = origin + side * (i * 1.06f) + f * (j * 1.21f)
                + Up * (.64f + u * 3.44f * std::sin(1.76f * t - 1.44f * u));
            int floors = i == 0 && j == 0 ? 4 : (i + j) % 2 ? 2 : 1;
            auto rise = [&](float h, float lower, float upper, Color c, float glow = .46f) {
                auto top = base + Up * h;
                r.pole(base, top, lower, upper, c, 8, glow);
                base = top;
            };
            rise(.48f, .63f, .59f, 0x23215e);
            for (int floor = 0; floor < floors; ++floor) {
                rise(.08f, .62f, .54f, Gold, .94f);
                for (int k = 0; k < 8; ++k) {
                    auto light = base + forward(k * Pi / 4) * .47f + Up * .31f;
                    r.orb(light, { .086f, .18f, .086f }, 0xffef96, 5, 4, 1);
                    r.sparkle(light, Gold, .29f, 121);
                }
                rise(.65f, .49f, .47f, 0x583390);
            }
            rise(.14f, .48f, .67f, 0xffaa58, .91f);
            rise(.65f, .67f, .08f, (i + j) % 2 ? 0x05cbbc : 0x38acff, .77f);
            rise(.28f, .065f, .02f, Gold);
            r.sparkle(base, 0xffeda1, .46f, 179, true);
        }
    }
    for (int i = 0; i < 3; ++i)
        seaTurtle(r, { 4.16f + 1.7f * i, 5.58f + .41f * i + .25f * std::sin(t * 2 + i), 7.f - .68f * i },
            -1.89f, .78f, t, i);
    for (int i = 0; i < 65; ++i) {
        float a = i * 2.4f + t * .3f;
        float h = std::fmod(i * .617f + t * .18f, 1.f);
        Vec3 p = origin + forward(a) * (4.2f + .12f * i) + Up * ((high ? 6 : -3) + h * 3);
        r.sparkle(p, high ? Gold : 0xffbefb, .43f, 154, true);
    }
}

// Two warm brass eyepieces sit around the eyes, leaving the expression visible.
void goggles(Raster& r, Vec3 head, float yaw)
{
    auto x = right(yaw), f = forward(yaw);
    for (int side : { -1, 1 }) {
        Vec3 center = head + x * (.505f * side) + f * .526f + Up * .342f;
        auto rim = [&](float angle) {
            return center + x * (.316f * std::sin(angle)) + Up * (.344f * std::cos(angle));
        };
        for (int i = 0; i < 24; ++i) {
            float a = i * Pi / 12;
            auto p = rim(a), q = rim(a + Pi / 12);
            r.pole(p - f * .054f, q - f * .054f, .066f, .066f, 0x142747, 6, .35f);
            r.pole(p, q, .036f, .036f, i % 12 < 3 ? 0xffedad : 0xffaa2d, 7, .76f);
        }
        auto strap = [&](float u) {
            return head + x * (side * .805f * std::sin(u)) + f * (.862f * std::cos(u)) + Up * .16f;
        };
        for (int i = 0; i < 13; ++i) {
            float a = 1.22f + i * .15f;
            r.pole(strap(a), strap(a + .15f), .08f, .08f, i == 4 ? Gold : 0x1c2950, 7, .33f);
        }
    }
    auto bridge = head + f * .53f + Up * .345f;
    r.pole(bridge - x * .183f, bridge + x * .183f, .05f, .05f, Gold, 7, .63f);
}
}

void Island::ocean(
    const Dive& d, float t, float yaw, std::size_t outfit, DiveView view, const PhotoLens* lens)
{
    bool title = view == DiveView::Title;
    bool chart = view == DiveView::Chart || view == DiveView::Arcade;
    int z = title ? 0 : d.zone;
    suit_ = Outfits.at(outfit);
    form_ = Form::Hatchling;
    ascended_ = false;
    time_ = t;
    preview_ = view != DiveView::Swim;
    if (preview_) {
        float sway = std::sin(t * .85f);
        float bob = std::sin(t * 1.72f);
        Vec3 from { .12f * sway, 5.66f, 18.f };
        Vec3 look { 0, 5.27f, 11.f };
        if (chart) {
            from = z == 1 ? Vec3 { 1, 6, 13 } : Vec3 { -3, 5, 11 };
            look = z == 1 ? Vec3 { -16, 4, 0 } : Vec3 { -4, 4, -9 };
        }
        if (z == 2 && view == DiveView::End) {
            r.beginOcean({ 0, 8.5f, 22.f }, { 0, 4.02f, 2 }, 48, d.high ? 0 : 2, t);
            homecoming(r, d.high, t);
            r.finish();
            return;
        }
        r.beginOcean(from, look, chart ? 56 : 44, z, t);
        drawReef(r, z, t, from, title);
        drawShoals(r, z, t, from);
        if (chart) {
            auto p = from + r.aim * 7 + r.side * 2 - Up * .9f;
            if (view == DiveView::Arcade) {
                auto direction = normalized(-r.aim - r.side * 1.3f);
                seaShark(r, p + Up * .8f, std::atan2(direction.x, -direction.z), 1.3f, t, .5f + .5f * sway);
            } else if (z == 0)
                seaTurtle(r, p, -2.42f, 1.39f, t);
            else if (z == 1)
                seaJelly(r, p + r.side * 1.3f, 1.26f, t);
            else if (z == 2)
                seaManta(r, p + r.aim * 2, -2.64f, 1.23f, t);
        } else {
            float facing = -2.56f + .06f * sway;
            Vec3 head { title ? 1.21f : -1.25f, (title ? 5.58f : 5.78f) + .105f * bob, 12.7f };
            if (!title) facing = 2.32f + .1f * sway;
            float sign = title ? 1 : -1;
            std::vector<Vec3> trail;
            for (int i = 0; i < 24; ++i) {
                float s = i * .39f;
                trail.push_back(head
                    + Vec3 { sign * (.61f * s + .54f * std::sin(s * 1.36f) * std::sin(t * 1.7f - s * .68f)),
                        -.46f * std::sin(s * 1.33f) - .06f * s, -.81f * s });
            }
            snake(trail, facing, false, false);
            if (suit_.trim == Trim::Plain) goggles(r, head, facing);
            Vec3 friendPos = title ? Vec3 { 2.18f, 4.09f, 11.82f } : Vec3 { 1.55f, 5.65f, 12.44f };
            friendPos.y += .14f * std::sin(1.67f * t + 1);
            int speaker = z == 0 && view == DiveView::End ? 2 : z == 1 ? 1 : 0;
            seaTurtle(r, friendPos, -2.39f + .13f * sway, title ? .94f : 1.32f, t, speaker);
            if (z == 1) chime(r, { -.04f, 5.52f, 10.67f }, t, true);
            if (!title && z == 2) {
                for (int i : { -1, 1 })
                    seaTurtle(r, { i * 3.41f, 5.14f, 11.41f }, -2.94f, .72f, t, i < 0 ? 1 : 2);
            }
            if (z != 1) seaManta(r, { 1.85f + 1.03f * sway, 9.25f + .25f * bob, -.9f }, -1.86f, 1.53f, t);
            for (int i = 0; i < 7; ++i) {
                float u = std::fmod(i * .27f + t * .26f, 1.f);
                bubble(
                    r, head + Vec3 { -.87f * sign - .68f * u, .52f + 1.58f * u, -.38f }, .045f + .057f * u);
            }
        }
        r.finish();
        return;
    }
    Vec3 p = d.head(), f = forward(yaw);
    Vec3 from = p - f * 7.6f + Up * (2.78f - .12f * d.lift);
    Vec3 look = p + f * 4.5f + Up * (1.46f + .14f * d.lift);
    if (lens) {
        look = p + Up * .29f;
        from = look - forward(lens->yaw) * (lens->distance * std::cos(lens->pitch))
            + Up * (lens->distance * std::sin(lens->pitch));
    }
    from.y = std::clamp(from.y, .86f, 13.68f);
    r.beginOcean(from, look, lens ? 50 : 58 + (t > 0 ? d.surge * 16 : 0), z, t);
    drawReef(r, z, t, p);
    drawShoals(r, z, t, p);
    if (d.hunt) {
        const auto& h = *d.hunt;
        for (auto v : h.fruit) {
            fruit(v - Up * 1.02f, 1.19f, true);
            r.sparkle(v, Gold, 1.34f, 129);
        }
        if (distance(h.shark, r.eye) > 1.8f) {
            seaShark(r, h.shark, h.yaw, 1, t, h.anger);
            if (h.stunned) halo(r, h.shark, r.side, 1.65f, Aqua, 2 * t, false);
            if (h.anger > 0 && !h.stunned)
                r.sparkle(h.shark + forward(h.yaw) * 1.35f, Coral, 2.f, int(213 * h.anger));
        }
    } else
        treasures(r, d, t);
    if (!d.hunt)
        for (auto v : d.vents) {
            if (!r.visible(v + Up * 6, 7)) continue;
            for (int i = 0; i < 14; ++i) {
                float u = std::fmod(t * .19f + i / 14.f, 1.f);
                auto center = v + Up * (u * 13.85f) + forward(t + i * 2.4f) * (.34f + u * .48f);
                if (distance(center, r.eye) < 1) continue;
                bubble(r, center, .12f + .15f * u);
            }
        }
    for (int i = 0; i < d.jellyCount(); ++i) {
        Vec3 at = d.jellies[i];
        if (!r.visible(at, 2.3f) || distance(at, r.eye) < 1.52f) continue;
        seaJelly(r, at, d.stunned[i] ? .51f : 1.f, t);
        if (d.stunned[i]) halo(r, at, r.side, .96f, Aqua, t, false);
    }
    if (!d.hunt)
        for (int i = 0; i < 3; ++i) {
            bool waiting = !d.freeSwim && z == 0 && i >= d.goal;
            if (!waiting && i && (z || d.freeSwim)) continue;
            Vec3 at = d.friends[i] + Up * (.14f * std::sin(2 * t + i));
            if (!r.visible(at, 1.8f) || distance(at, r.eye) < 1.2f) continue;
            auto v = p - at;
            seaTurtle(r, at, waiting ? std::atan2(v.x, -v.z) : d.yaw - .3f, waiting ? 1.05f : .67f, t, i);
        }
    if (!d.hunt && !d.freeSwim) {
        if (z == 1) {
            for (int i = d.goal; i < int(d.route.size()); ++i)
                if (r.visible(d.route[i], 1.5f)) chime(r, d.route[i], t, i == d.goal);
        }
        if (z == 2 || (z == 0 && d.atExit())) {
            for (int i = d.goal; i < std::min(int(d.route.size()), d.goal + 3); ++i) {
                auto incoming = d.route[i] - (i ? d.route[i - 1] : Vec3 { 0, 5, 21 });
                auto side = normalized(cross(incoming, Up));
                halo(r, d.route[i], side, 2.38f, i == d.goal ? Gold : Aqua, t * .51f, true);
            }
        }
        if (z == 2) {
            auto dest = d.route[d.goal];
            seaManta(r, dest + Up * 2.9f, std::atan2(dest.x - p.x, p.z - dest.z), 1.1f, t);
        }
    }
    if (!lens && (!d.freeSwim || d.seeking)) guideLight(r, d, t);
    if (d.pulse) {
        float radius = d.reach() * (1 - d.pulse / .8f);
        for (int i = 0; i < 54; ++i) {
            auto v = forward(i * Pi / 27);
            r.sparkle(d.origin + v * radius, Aqua, .34f, 195);
            r.sparkle(d.origin + (Up * v.x + r.side * v.z) * radius, 0xafffff, .26f, 168);
        }
    }
    if (d.flash) {
        for (int i = 0; i < 27; ++i) {
            Vec3 at = d.glow + (forward(i * 2.4f) + Up * ((i % 7 - 3) * .35f)) * ((1 - d.flash) * 2.73f);
            r.sparkle(at, i % 2 ? Gold : Ivory, .36f, int(214 * d.flash), true);
        }
    }
    auto trail = d.body;
    // Keep the camera clear when the snake dives sharply or grows in Riptide.
    if (!lens)
        for (std::size_t i = 6; i < trail.size(); ++i)
            if (distance(trail[i], from) < 1.7f) {
                trail.resize(i);
                break;
            }
    for (int i = 1; i < int(trail.size()); ++i) {
        // Ease the trailing links downward if they cross the sightline to the head.
        if (!lens && i > 5) {
            Vec3 sight = normalized(p - from);
            float along = dot(trail[i] - from, sight);
            if (along > 0 && along < distance(p, from)) {
                float gap = distance(trail[i], from + sight * along);
                trail[i].y -= clamp01(1.3f - gap) * std::min(1.f, .17f * (i - 5));
            }
        }
        auto dir = normalized(cross(trail[i - 1] - trail[i], Up));
        trail[i] += dir * (.036f * std::min(i, 18) * std::sin(.63f * i - t * (d.surge ? 6 : 3.5f)));
        if (d.pearls == 511 || d.surge)
            r.sparkle(
                trail[i] + dir * (.4f * (i % 2 ? 1 : -1)), d.pearls == 511 ? Gold : Aqua, .31f, 162, true);
    }
    snake(trail, d.yaw, d.surge > 0, d.hurt > 1.83f);
    if (suit_.trim == Trim::Plain) goggles(r, p + Up * .27f, d.yaw);
    r.finish();
}
} // namespace snakecraft::wild
