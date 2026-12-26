#include "Island.hpp"
#include "Lumina.hpp"
#include "Wyrms.hpp"
#include "DragonSkies.hpp"
#include "Evercoil.hpp"
#include "RangeLand.hpp"
#include "Sanctuary.hpp"
#include "WildSpirits.hpp"
#include "WildSkies.hpp"
#include "Evolution.hpp"
#include "RangeScape.hpp"
#include "RangeTowns.hpp"
#include "SkyBeasts.hpp"
#include "StarBeasts.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {
constexpr Color Pink = 0xff8ccc;
Vec3 surface(Vec3 p, float height)
{
    p.y = landHeight(p.x, p.z) + height;
    return p;
}

void ripple(Raster& r, Vec3 p, float radius, Color color, bool flat)
{
    Vec3 last;
    for (int i = 0; i <= 48; ++i) {
        auto v = p + forward(i * Pi / 24) * radius;
        if (!flat) v = surface(v, .23f);
        if (i) r.pole(last, v, .095f, .095f, color, 5, 1);
        if (i % 4 == 0) r.sparkle(v, color, .82f, 185);
        last = v;
    }
}

// A pair of interlocking astrolabe rings marks each optional high-altitude relic.
void astrolabe(Raster& r, Vec3 at, float t)
{
    Vec3 o = surface(at, 20);
    if (!r.visible(o, 14)) return;
    starGem(r, o, 3.5f, t);
    r.sparkle(o, Gold, 6, 240, true);
    for (int j : { -1, 1 }) {
        Vec3 dir = right(.34f * t + j * .76f);
        Vec3 last;
        for (int i = 0; i <= 40; ++i) {
            float a = i * Pi / 20;
            auto p = o + 9 * (dir * std::cos(a) + Up * std::sin(a));
            if (i) r.pole(last, p, .28f, .28f, j > 0 ? Gold : Aqua, 6, .95f);
            if (i % 5 == 0) {
                r.orb(p, { .63f, .63f, .63f }, Ivory, 6, 4, 1);
                r.sparkle(p, Aqua, 2, 175, true);
            }
            last = p;
        }
    }
    for (int i = 0; i < 12; ++i) {
        float s = std::fmod(i / 12.f + .14f * t, 1.f);
        auto p = o + forward(1.3f * t + i * 1.61f) * 4 - Up * (19 * (1 - s));
        r.sparkle(p, Gold, .4f + s, 185, true);
    }
}

void trailLights(Raster& r, const RangeSnake& player, float time)
{
    Vec3 vector = rangeDelta(player.p, player.target.p);
    vector.y = 0;
    float distance = length(vector);
    if (distance < 7) return;
    auto dir = normalized(vector);
    auto side = cross(dir, Up);
    float left = std::min(distance - 2, 120.f);
    for (float d = 5; d < left; d += d < 25 ? 4 : 8) {
        auto tip = surface(player.p + dir * d, .26f + player.lift * clamp01(1 - d / 92));
        if (player.target.kind == RangeGoal::Song) tip.y += 21 * clamp01(d / 92);
        if (!r.visible(tip, 2)) continue;
        auto c = std::sin(d * .43f - time * 4) > .38f ? Ivory : Gold;
        for (int sign : { -1, 1 }) {
            auto foot = tip - dir * .75f + side * (.48f * sign);
            r.pole(foot, tip, .07f, .125f, c, 5, 1);
        }
        r.sparkle(tip, c, .5f, 152);
    }
    auto at = player.p + vector;
    if (player.target.kind == RangeGoal::Song) return;
    if (distance < 360) {
        Vec3 p = surface(at, 0);
        float h = 7 + .15f * distance;
        if (!r.visible(p + Up * (h / 2), h)) return;
        float width = std::max(.07f, distance * .0018f);
        if (distance > 35 || player.target.kind == RangeGoal::Pin)
            r.pole(p + Up * .15f, p + Up * h, width, width * .3f, 0xffea8b, 6, 1);
        for (int i = 0; i < 14; ++i) {
            float u = std::fmod(i * .07143f + .38f * time, 1.f);
            r.sparkle(p + Up * (h * u) + forward(i + time) * (2.f * u), Gold, .3f + width, 185, true);
        }
    }
}
// The guide flies the route at the pace required for a gold medal.
// Both players see their own pace and their own next gate.
void raceView(Raster& r, const RangeSnake& s, int region, float t, bool restored)
{
    int n = s.target.index;
    float run = (s.target.index ? s.race : 0) * 100.f / goldTime(region);
    float total = 0;
    std::array<Vec3, GateCount> points;
    for (int j = 0; j < GateCount; ++j) {
        points[j] = nearRange(songGate(region, j), s.p);
        if (j) total += length(Vec3 { points[j].x - points[j - 1].x, 0, points[j].z - points[j - 1].z });
        if (j < n || j > n + 3 || length(points[j] - s.p) > 520 || !r.visible(points[j], 18)) continue;
        drawSongGate(r, points[j], gateNormal(region, j), GateRadius, region, t, j == n, j == GateCount - 1);
    }
    float at = clamp01(run) * total;
    for (int j = 1; j < GateCount; ++j) {
        Vec3 d = points[j] - points[j - 1];
        float span = rangeDistance(points[j], points[j - 1]);
        if (at > span && j < GateCount - 1) {
            at -= span;
            continue;
        }
        auto center = points[j - 1] + d * (at / span);
        float yaw = std::atan2(d.x, -d.z);
        if (!n || run >= 1) yaw = t * .32f;
        center.y = std::max(center.y, landHeight(center.x, center.z) + 20) + 12 + 1.6f * std::sin(t * 1.9f);
        center += right(yaw) * 13;
        if (r.visible(center, 15) && length(center - s.p) < 540)
            drawSpirit(r, center, yaw, 17, region, t, restored);
        break;
    }
}

void awaken(Raster& r, const RangeSnake& s, Vec3 at, Color tone, float t)
{
    if (s.aspect(0)) {
        auto side = right(s.yaw), f = forward(s.yaw);
        for (int sign : { -1, 1 }) {
            auto base = at + side * (.35f * sign) + Up * .68f;
            for (int j = 0; j < 3; ++j) {
                auto branch = base + side * (.18f * sign) + Up * (j == 2 ? .36f : .23f) - f * .12f;
                r.pole(base, branch, .087f, .045f, Gold, 6, .72f);
                auto bud = branch + side * (sign * -.1f) + Up * .21f;
                r.pole(branch, bud, .058f, .02f, Gold, 5, .7f);
                r.orb(bud, { .085f, .139f, .085f }, j == 1 ? Pink : Ivory, 5, 3, .8f);
                if (j == 2) r.sparkle(bud, Gold, .45f, 192);
                base = branch;
            }
        }
    }
    if (s.dash || s.flash) {
        float length = s.dash ? 9 : 4;
        for (int sign : { -1, 1 })
            for (int j = 0; j < 8; ++j) {
                float phase = std::fmod(t * 2 + j / 8.f, 1.f);
                auto p = at - forward(s.yaw) * (phase * length) + right(s.yaw) * (sign * (1.f + phase * 1.5f))
                    + Up * (.52f + .43f * std::sin(phase * 12));
                r.sparkle(p, j % 2 ? tone : Ivory, .5f, 205, true);
                if (s.dash) r.pole(p, p - forward(s.yaw) * 1.1f, .036f, .009f, tone, 4, 1);
            }
    }
}
// Lay tapered streamers along the real flight path, including turns,
// dives and crossings of the seam between the outermost regions.
void windTrails(Raster& r, const std::vector<Vec3>& body, float t, Color hue, bool rainbow)
{
    int count = std::min(36, int(body.size()) - 1);
    for (int side : { -1, 1 }) {
        Vec3 last;
        for (int i = 4; i < count; ++i) {
            float u = (i - 4.f) / (count - 4.f);
            auto across = normalized(cross(body[i - 1] - body[i + 1], Up));
            auto q = body[i] + across * (side * (3.24f + .6f * std::sin(u * 6 - t * 3)))
                + Up * (1.2f + .3f * std::sin(u * 7 + t * 4));
            auto color = rainbow ? RegionColor[(i / 3) % RegionCount] : mix(hue, Ivory, u);
            if (i > 4) r.pole(last, q, .084f * (1 - u), .078f * (1 - u), color, 4, .87f);
            if (i % 4 == 0) r.sparkle(q, color, .36f, int(185 * (1 - u)), true);
            last = q;
        }
    }
}
} // namespace

void Island::songView(const Evercoil& world, float t, int region)
{
    Vec3 city = cityAt(region);
    float yaw = .095f * std::sin(t * .28f);
    Vec3 eye = city + Vec3 { 0, 98, 141 };
    float night = (region == 5 || region == 10 || region == 7) ? .86f : .15f;
    r.beginRange(eye, eye + forward(yaw) * 50 - Up * 7, 49, night, .43f, t);
    wildSkies(r, eye, t, night, .43f, t != 0);
    drawRangeLand(r, t, eye);
    drawRangeTowns(r, eye, t, world);
    auto center = eye + r.aim * 30 - r.side * 9 + r.up * (.18f + std::sin(t * 1.55f) * .48f);
    drawSpirit(
        r, center, yaw + Pi + .61f + .22f * std::sin(t * .67f), 24, region, t, world.best[region] != 0);
    r.finish();
}
void Island::havenView(const Evercoil& world, float t)
{
    auto center = surface(Haven, 0);
    auto eye = center + Vec3 { 20.f + 9.f * std::sin(t * .17f), 65, 111 };
    r.beginRange(eye, center + Vec3 { 32, 6, 0 }, 50, .13f, .32f, t);
    wildSkies(r, center, t, .13f, .32f, t != 0);
    drawRangeLand(r, t, center);
    drawSanctuary(r, center, t, world);
    r.finish();
}

void Island::rangeCover(const Evercoil& world, float t, std::size_t outfit, int region)
{
    time_ = t;
    preview_ = true;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    drawPanorama(r, world, region, t, true, 0, 0);
    auto eye = r.eye;
    float turn = std::atan2(r.aim.x, -r.aim.z);
    // Place the cast in the foreground of the animated overlook.
    auto position = [&](float x, float y, float z) { return eye + r.side * x + r.up * y + r.aim * z; };
    drawSpirit(
        r, position(2.68f, 4.23f + .26f * std::sin(t * 1.7f), 21), turn + Pi + .6f, 10.8f, region, t, true);
    auto head = position(.99f, -.58f + .08f * std::sin(t * 1.66f), 5.55f);
    std::vector<Vec3> path;
    for (int j = 0; j < 57; ++j) {
        float u = j * .32f;
        path.push_back(head + r.side * (.63f * u + .33f * std::sin(u * 1.3f)) + r.aim * (.95f * u)
            + Up * (.34f * (std::sin(1.3f * u - t) + std::sin(t)) + .12f * u));
    }
    float yaw = turn - 2.46f;
    wings(r, path[4], yaw, t, Aqua);
    snake(path, yaw, false, false);
    starCub(r, position(4.32f, -1.9f + .1f * std::sin(1.65f * t), 7.5f), Up,
        normalized(-r.aim - r.side * .75f), region, 1.04f, t, .7f);
    for (int i = 0; i < 5; ++i) {
        float a = i * .47f - .42f;
        auto p = position(.2f - 1.85f * std::cos(a), .74f + 1.26f * std::sin(a), 8.4f + .54f * i);
        starGem(r, p, .16f + .055f * i, t + i);
    }
    r.finish();
}

void Island::panorama(const Evercoil& world, float t, int region, int hour, int film)
{
    drawPanorama(r, world, region, t, false, hour, film);
    r.finish();
}

void Island::rangeScene(const Evercoil& g, float t, std::size_t outfit, int i, float yaw, float zoom,
    const PhotoLens* lens, int hour, int film)
{
    time_ = t;
    preview_ = false;
    form_ = Form::Hatchling;
    ascended_ = false;
    const auto& player = g.snakes[i];
    auto p = player.p;
    float fly = clamp01(player.lift / 18);
    float high = clamp01((player.lift - CruiseHeight) / (SummitHeight - CruiseHeight));
    // Frame the skyline as the pilot slows beside a lookout. Ease back to
    // the chase view with distance, speed or altitude, including in co-op.
    auto pad = lookoutAt(g.region(i));
    float vista = lens || player.target.kind != RangeGoal::Pin || rangeDistance(pad, player.target.p) >= 10
        ? 0.f
        : clamp01((35 - rangeDistance(pad, p)) / 28) * clamp01((25 - player.speed) / 21) * (1 - fly);
    vista *= vista * (3 - 2 * vista);
    float night = clamp01((-.31f - std::cos(g.elapsed * 2 * Pi / 360)) * 2.15f);
    float dusk = std::pow(std::abs(std::sin(g.elapsed * 2 * Pi / 360)), 9.f);
    lightPreset(hour, night, dusk);
    auto f = forward(lens ? lens->yaw : yaw);
    float distance = lens ? lens->distance * std::cos(lens->pitch) : zoom * (8.55f + fly * 5.4f + high * 2);
    float height = lens ? lens->distance * std::sin(lens->pitch) : zoom * (4.45f + fly * 4.65f + high * 4.5f);
    if (!lens) {
        distance += (16 - distance) * vista;
        height += (8 - height) * vista;
        // The head can touch down while the tail is still in the air.
        // Follow the slope of the trailing links through the landing, so
        // the chase camera never descends straight through the snake.
        float rise = 0;
        for (auto link : player.body) {
            auto d = link - p;
            float behind = -dot(d, f);
            float weight = clamp01(behind / 3) * clamp01((distance + 4 - behind) / 4)
                * clamp01((5 - std::abs(dot(d, right(yaw)))) / 3);
            rise = std::max(rise, (d.y - height * .39f) * weight);
        }
        height += std::min(6.f, rise);
    }
    Vec3 eye = p - f * distance + Up * height;
    // Lift the camera over crests, including when crossing the wrapped edges.
    for (int n = 1; n <= 8; ++n) {
        float u = n * .125f;
        auto q = p + (eye - p) * u;
        float floor = landHeight(q.x, q.z) + .25f + u * .94f;
        eye.y += std::max(0.f, (floor - q.y) / u);
    }
    Vec3 look = p + Up * .39f;
    if (!lens) {
        auto ahead = p + f * (5.2f + fly * 5);
        float slope = std::clamp(landHeight(ahead.x, ahead.z) - landHeight(p.x, p.z), -1.9f, 2.6f);
        look = ahead + Up * (.35f + slope * (1 - fly) - 1.5f * fly - 3 * high);
        look.y += (eye.y + 1 - look.y) * vista;
    }
    float fov = lens ? 52 : (g.players == 2 ? 69 : 60) + 6 * fly;
    r.beginRange(eye, look, fov + (78 - fov) * vista, night, dusk, t, g.players == 2);
    r.grade(film);
    wildSkies(r, p, t, night, dusk, t != 0);
    dragonSkies(r, p, t, -1, 1, t != 0);
    drawRangeLand(r, t, p);
    drawWonders(r, g, p, t);
    drawSanctuary(r, p, t, g);
    bool racing = player.target.kind == RangeGoal::Song;
    if (racing)
        raceView(r, player, player.target.region, t, g.best[player.target.region] != 0);
    else {
        int zone = g.region(i);
        float a = t * .083f + zone * .63f;
        auto center = nearRange(cityAt(zone), p) + forward(a) * 126;
        center.y = landHeight(center.x, center.z) + 51 + 5 * std::sin(2 * a);
        if (length(center - p) < 580 && r.visible(center, 35))
            drawSpirit(r, center, a + Pi / 2, 43, zone, t, g.best[zone] != 0);
    }
    // The same dragons seen in the book patrol their home regions. Their
    // broken collars stay gone after a rescue, on both sides of a seam.
    for (int k = 0; k < DragonCount; ++k) {
        auto home = nearRange(cityAt(Dragons[k].region), p);
        float angle = t * .117f + 1.5f * k;
        auto head = home + right(angle) * 260 + Up * (88 + 11 * std::sin(angle * 3));
        if (length(head - p) < 760 && r.visible(head, 114))
            drawWyrm(r, head, angle + Pi, 73, k, t, 0, g.dragonStars[k] > 0);
    }
    drawRangeTowns(r, p, t, g);
    if (!lens) trailLights(r, player, t);
    for (int region = 0; region < RegionCount; ++region) {
        if (g.relics & (1u << region)) continue;
        auto q = nearRange(relicAt(region), p);
        if (std::abs(q.x - p.x) < 510 && std::abs(q.z - p.z) < 510) astrolabe(r, q, t);
    }
    for (auto& star : g.sparks) {
        if (star.respawn) continue;
        auto v = nearRange(star.p, p);
        if (std::abs(v.x - p.x) > 110 || std::abs(v.z - p.z) > 110 || !r.visible(v, 1.4f)) continue;
        v.y += .19f * std::sin(t * 2.4f + v.x);
        starGem(r, v, .59f, t + v.z);
    }
    for (auto& hunter : g.hunters) {
        if (hunter.respawn) continue;
        auto q = nearRange(hunter.p, p);
        if (length(q - p) > 130 || !r.visible(q, 4)) continue;
        starHunter(r, q, Up, forward(hunter.yaw), hunter.region, 1.18f, t, hunter.charge);
        if (hunter.charge > .45f) {
            r.sparkle(q + Up, Coral, 1.6f, 222, true);
            ripple(r, surface(q, 0), 2.5f, Coral, false);
        }
    }
    if (g.bossActive() || g.won) {
        auto q = nearRange(g.boss, p);
        if (length(q - p) < 500) {
            if (g.won) q += Up * 25 + forward(t * .28f) * 21;
            float angle = g.won ? t * .28f + Pi / 2 : std::atan2(p.x - q.x, q.z - p.z);
            skyDragon(r, q + Up * std::sin(1.76f * t), angle, 2.4f, t,
                g.won ? 0 : 1 - clamp01(g.bossTimer / 3), g.won);
            if (!g.won) {
                if (g.bossHurt > 0) r.sparkle(q, Gold, 9, 224, true);
                ripple(r, q, g.pulseRange(), Gold, false);
                if (g.bossTimer < 1.5f) ripple(r, p, 2 + g.bossTimer * 4, Coral, false);
            }
        }
    }
    for (int j = 0; j < g.players; ++j) {
        const auto& s = g.snakes[j];
        Vec3 at = nearRange(s.p, p);
        if (length(at - p) > 210) continue;
        Vec3 offset = at - s.p;
        std::vector<Vec3> body;
        body.reserve(s.body.size());
        for (auto v : s.body)
            body.push_back(v + offset);
        suit_ = Outfits.at(j ? (outfit == 2 ? 1 : 2) : outfit);
        form_ = s.aspect(1) ? Form::Tempest
            : s.aspect(2)   ? Form::Glacier
            : s.aspect(3)   ? Form::Ember
                            : Form::Hatchling;
        ascended_ = s.spirit >= 0 && g.songs() == RegionCount;
        applyForm(suit_, form_, ascended_);
        auto color = s.spirit >= 0 && (g.chorus & (1u << s.spirit)) ? Gold
            : s.spirit >= 0                                         ? RegionColor[s.spirit]
                                                                    : (j ? Pink : Aqua);
        int dragon = g.dragonForm[j];
        bool transformed = g.dragonFlying(j);
        if (transformed) color = Dragons[dragon].color;
        awaken(r, s, at, color, t);
        if (s.down > 0) r.sparkle(at + Up, Gold, 2.2f, 209, true);
        if (s.lift > .6f) {
            bool rainbow = std::popcount(g.wonders) == RegionCount;
            if (!transformed) wings(r, body[std::min<std::size_t>(3, body.size() - 1)], s.yaw, t, color);
            if (rainbow || s.lift > CruiseHeight) windTrails(r, body, t, color, rainbow);
        }
        for (std::size_t n = 0; n < body.size(); n += 2) {
            auto q = surface(body[n], .065f);
            r.disc(q, .58f, .52f, 0x101934, n ? 59 : 117);
        }
        if (s.pulse > 0) {
            float size = std::max(.7f, g.pulseRange() * (1.f - s.pulse / 1.15f));
            ripple(r, at, size, color, s.lift > 2);
        }
        if (transformed) {
            if(s.pulse>0)dragonBreath(r,at,s.yaw,dragon,t,clamp01(s.pulse/.8f));
            drawWyrm(r, at, s.yaw, 7.4f, dragon, t, clamp01(s.hurt * 2.5f), true, &body);
        } else {
            snake(body, s.yaw, s.pulse > 0, s.hurt > 0);
        }
        if (dragon >= 0 && std::abs(s.lift - 2) < 1.7f) {
            for (int n = 0; n < 12; ++n) {
                auto point = at + right(t * 3 + n * Pi / 6) * (1.2f + .7f * std::abs(s.lift - 2))
                    + Up * std::sin(t + n);
                r.sparkle(point, color, .41f, 167, true);
            }
        }
        if (s.spirit >= 0 && !racing) {
            auto pet = at - forward(s.yaw) * 1.6f - right(s.yaw) * 2.15f
                + Up * (1.18f + .23f * std::sin(2.22f * t));
            pet.y = std::max(pet.y, landHeight(pet.x, pet.z) + 1);
            drawSpirit(r, pet, s.yaw - .38f, 1.97f, s.spirit, t, true);
        }
        // The local cub flies beside you after the first rescue in its region.
        int region = g.region(j);
        if (g.rescued[region]) {
            auto companion = at - forward(s.yaw) * 1.88f + right(s.yaw) * 1.38f;
            companion.y = std::max(companion.y, landHeight(companion.x, companion.z) + .4f);
            starCub(r, companion + Up * (.38f + .16f * std::sin(3 * t)), Up, forward(s.yaw + .35f), region,
                .66f, t, .3f);
        }
    }
    r.finish(g.players == 1 ? 0 : i + 1);
}
} // namespace snakecraft::wild
