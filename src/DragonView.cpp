#include "Island.hpp"
#include "Evercoil.hpp"
#include "DragonSkies.hpp"
#include "WildSkies.hpp"
#include "RangeScape.hpp"
#include "RangeTowns.hpp"
#include "Wyrms.hpp"
#include "Lumina.hpp"

namespace snakecraft::wild {
namespace {
constexpr Vec3 North { 0, 0, -1 }, East { 1, 0, 0 };
constexpr Color Ruby = 0xff3159, Lemon = 0xffd237, Violet = 0x48316f, Frost = 0xfff6d5;
constexpr float LaneGap = 5.8f;

void heaven(Raster& r, const Evercoil& g, Vec3 eye, Vec3 look, float fov, float t, int kind, bool motion,
    bool landscape)
{
    constexpr float nights[] { .22f, .13f, .9f, .76f };
    constexpr float dusk[] { .98f, .05f, .17f, .48f };
    auto night = nights[kind], sunset = dusk[kind];
    r.beginRange(eye, look, fov, night, sunset, t);
    wildSkies(r, eye, t, night, sunset, motion);
    dragonSkies(r, eye, t, kind, 1, motion);
    if (landscape) {
        drawRangeLand(r, t, eye);
        drawRangeTowns(r, eye, t, g);
    }
}
void ring(Raster& r, Vec3 at, Vec3 a, Vec3 b, float size, float width, Color tint)
{
    auto prev = at + a * size;
    for (int n = 1; n <= 32; ++n) {
        float u = n * Pi / 16;
        auto p = at + (a * std::cos(u) + b * std::sin(u)) * size;
        r.pole(prev, p, width, width, tint, 5, .86f);
        prev = p;
    }
}
// Airborne navigation lights remain fixed to their lane. At zero depth the
// centre of the token is level with the nose of the collecting snake.
Vec3 laneAt(Vec3 base, float lane, float depth = 0)
{
    return base + East * ((lane - 2) * LaneGap) + North * depth;
}
void currents(Raster& r, Vec3 base, float t, Color hue)
{
    for (int i = 0; i < LaneCount; ++i) {
        auto p = laneAt(base, i) - Up * 1.18f;
        ring(r, p, East, North, 2.17f, .061f, 0x9aefff);
        for (int k = 0; k < 10; ++k) {
            float d = std::fmod(19 * t + 7 * k, 70.f);
            auto at = p + North * (70 - d);
            float scale = .68f + .42f * std::sin(d * .04f);
            auto color = mix(hue, Frost, .5f);
            for (int sign : { -1, 1 })
                r.pole(at + East * (sign * .52f * scale), at + North * (scale * .68f), .04f, .105f, color, 4,
                    .75f);
        }
    }
    for (int i = 0; i <= LaneCount; ++i) {
        auto p = laneAt(base, i - .5f) - Up * 1.45f;
        bool rim = i == 0 || i == LaneCount;
        float width = rim ? .094f : .029f;
        r.pole(p - North * 6, p + North * 71, width, width, rim ? Lemon : 0x91dde6, 5, .73f);
        if (!rim) continue;
        for (int j = 0; j < 8; ++j) {
            float d = 70 - std::fmod(35 * t + 10 * j, 80.f);
            auto q = p + North * d;
            r.pole(q, q + Up * 2.8f, .16f, .11f, Violet, 6);
            r.orb(q + Up * 2.8f, { .27f, .47f, .27f }, Lemon, 6, 4, .94f);
            r.sparkle(q + Up * 2.8f, Lemon, 1.1f, 180, true);
        }
    }
}
void threat(Raster& r, Vec3 p, float t, int kind)
{
    r.orb(p, { 1.34f, 1.34f, 1.34f }, 0x351634, 10, 7, .21f);
    auto red = kind == 2 ? 0xff44a9 : Ruby;
    for (int i = 0; i < 8; ++i) {
        float a = t * 1.7f + i * Pi / 4;
        auto v = Up * std::sin(a) + East * std::cos(a);
        r.pole(p + v * 1.08f, p + v * 2.12f, .46f, 0, red, 5, .86f);
    }
    for (int k : { -1, 1 }) {
        auto start = p - North * 1.42f;
        auto v = Up + East * float(k);
        r.pole(start - v * .79f, start + v * .79f, .2f, .2f, red, 5, 1);
        r.pole(start - v * .61f - North * .16f, start + v * .61f - North * .16f, .076f, .076f, Frost, 5, 1);
        r.pole(p + East * (k * .83f), p + North * 6, .29f, .01f, red, 4, .75f);
    }
    r.sparkle(p - North * 1.55f, red, 2.3f, 142);
}
void drawDrop(Raster& r, const SkyDrop& drop, Vec3 base, float t, int kind)
{
    float depth = drop.remaining * 27;
    auto at = laneAt(base, drop.lane, depth) + Up * (.46f + .15f * std::sin(t * 4 + drop.lane));
    if (drop.type == SkyObject::Spike)
        threat(r, at, t, kind);
    else if (drop.type == SkyObject::Star) {
        starGem(r, at, 1.82f, t * .45f);
        ring(r, at, East, Up, 2, .078f, Lemon);
        for (int j = 0; j < 7; ++j) {
            auto v = at + North * (j * .69f) + Up * (.46f * std::sin(j + t * 5));
            r.sparkle(v, Lemon, .5f, 176, true);
        }
    } else {
        constexpr Color green = 0x35ffac;
        r.orb(at, { 1.62f, 1.62f, 1.62f }, 0x127752, 10, 7, .49f);
        for (auto v : { Up, East })
            r.pole(at - v * 1.04f - North * 1.65f, at + v * 1.04f - North * 1.65f, .33f, .33f, Frost, 6, 1);
        ring(r, at, East, Up, 1.94f, .14f, green);
        r.sparkle(at - North * 2, green, 2, 180);
    }
    auto color = drop.type == SkyObject::Spike ? Ruby : drop.type == SkyObject::Star ? Lemon : Lime;
    auto point = laneAt(base, drop.lane) - Up * 1.07f;
    if (drop.remaining < 1.19f) ring(r, point, East, North, 1.f + drop.remaining, .084f, color);
}
void flightBursts(Raster& r, const DragonFlight& game, Vec3 origin, Vec3 head)
{
    for (auto e : game.effects) {
        auto p = laneAt(origin, e.lane);
        float u = clamp01(e.age / .7f);
        if (e.cue == ClashCue::Bolt) {
            for (int j = 0; j < 9; ++j) {
                float phase = clamp01(e.age * 4 - .027f * j);
                if (phase >= 1) continue;
                auto q = p + (head - p) * phase + Up * (9 * std::sin(phase * Pi));
                r.sparkle(q, j % 2 ? Lemon : Aqua, 2.6f - .19f * j, 213, !j);
                if (j) r.pole(q, q + (head - p) * .037f, .25f, .19f, Lemon, 6, .95f);
            }
            r.sparkle(head - North * 6, Lemon, 14 * (1 - u), 215, true);
        } else {
            Color c = e.cue == ClashCue::Star ? Lemon
                : e.cue == ClashCue::Impact   ? Ruby
                : e.cue == ClashCue::Heart    ? Lime
                                              : Aqua;
            if (u >= 1) continue;
            for (int j = 0; j < 14; ++j) {
                float a = j * 2.4f;
                auto point = p + (East * std::cos(a) + Up * std::sin(a)) * u * 4 + Up * (3 * u - 2 * u * u);
                r.sparkle(point, c, .5f, int(213 * (1 - u)), true);
            }
        }
    }
}
} // namespace

void Island::dragonGallery(
    const Evercoil& world, float t, int kind, bool reunion, bool cover, std::size_t outfit)
{
    time_ = t;
    form_ = Form::Hatchling;
    ascended_ = false;
    preview_ = true;
    suit_ = Outfits.at(outfit);
    Vec3 eye = cityAt(Dragons[kind].region) + Vec3 { 0, 132, 160 };
    float turn = .135f * std::sin(t * .29f);
    auto look = eye + forward(turn) * 50 - Up * (cover ? 7.f : 10.f);
    heaven(r, world, eye, look, 49, t, kind, t != 0, true);
    auto spot = [&](float x, float y, float z) { return eye + r.aim * z + r.side * x + r.up * y; };
    if (reunion) {
        for (int k = 0; k < DragonCount; ++k) {
            // Stagger the four keepers so all faces and wings remain in
            // frame through the dive, including in reduced motion.
            float side = k < 2 ? -1.f : 1.f;
            bool outer = k == 0 || k == 3;
            auto formation = [&](float time) {
                float a = .88f * time + k * 1.3f;
                float depth = (outer ? 88.f : 66.f) + 6 * std::sin(a);
                float x = side * (outer ? .537f : .18f) + .025f * std::sin(a * 1.17f);
                float y = (outer ? .132f : -.034f) + .076f * std::sin(a * .93f);
                return spot(x * depth, y * depth, depth);
            };
            auto at = formation(t);
            float yaw = turn + Pi + side * .31f + .28f * std::sin(t * .66f + k);
            drawWyrm(r, at, yaw, outer ? 27.f : 22.f, k, t, 0, true);
            for (int j = 1; j <= 22; ++j) {
                auto q = formation(t - j * .073f) + r.aim * (j * 1.52f) - Up * (.32f * j);
                r.sparkle(q, Dragons[k].color, .85f, 209 - 8 * j, true);
            }
        }
    } else {
        float swing = (cover ? .55f : 1.f) * std::sin(.71f * t);
        bool freed = world.dragonStars[kind] != 0;
        auto head = spot(cover ? 16.5f : 12.8f, (cover ? 6.75f : 1.8f) + swing * 1.05f, 38);
        float yaw = turn + Pi + (cover ? .76f : .94f) + .17f * std::sin(.47f * t);
        drawWyrm(r, head, yaw, cover ? 51 : 48, kind, t, 0, freed);
        if (cover) {
            auto nose = spot(1.01f, -.96f + .076f * std::sin(t * 1.65f), 6.15f);
            std::vector<Vec3> path;
            for (int j = 0; j < 48; ++j) {
                float u = j * .33f;
                path.push_back(nose + r.side * (u * .73f + .35f * std::sin(u * .93f)) + r.aim * (u * 1.06f)
                    + Up * (.31f * (std::sin(1.3f * u - t) + std::sin(t)) + .03f * u));
            }
            wings(r, path[4], turn - 2.5f, t, Aqua);
            snake(path, turn - 2.5f, false, false);
            for (int j = 0; j < 5; ++j) {
                float a = .42f * j + 1.44f;
                auto v = spot(
                    1.25f + 2.63f * std::cos(a), .29f + 1.95f * std::sin(a) + .11f * swing, 8.65f + j * .29f);
                starGem(r, v, .31f - .038f * j, t + j);
            }
        }
    }
    r.finish();
}
int Island::dragonLane(SDL_Point point) const
{
    // Intersect the tap with the plane of the approaching stars. A lane
    // projects to a straight line even while the camera is bobbing.
    float y = nearLane_.y - farLane_.y;
    float u = y > 0 ? clamp01((nearLane_.y - point.y) / y) : 0;
    float gap = nearLane_.x + (farLane_.x - nearLane_.x) * u - ScreenW / 2;
    if (gap <= 0) gap = 205;
    return std::clamp(int(std::round((point.x - ScreenW / 2) / gap)) + 2, 0, LaneCount - 1);
}
void Island::dragonBattle(
    const Evercoil& world, const DragonFlight& fight, float t, std::size_t outfit, bool motion)
{
    preview_ = false;
    form_ = Form::Hatchling;
    ascended_ = false;
    time_ = t;
    auto kind = fight.kind;
    auto hue = Dragons[kind].color;
    auto start = cityAt(Dragons[kind].region);
    float travel = motion ? fight.time * 48.f : 0;
    auto base = wrapRange(start + Vec3 { 0, 162, 275 - travel });
    auto eye = base - North * 21 + Up * 10.8f;
    auto look = eye + North * 55 - Up * 10.6f;
    if (motion) eye += Up * (.29f * std::sin(.94f * t));
    heaven(r, world, eye, look, 53, t, kind, motion, true);
    auto head = base + North * 69 + Up * (9 + 1.9f * std::sin(2 * t)) + East * (8 * std::sin(t * .69f));
    drawWyrm(r, head, Pi + .22f * std::sin(t * 1.24f), 62, kind, t, clamp01(fight.hit * 2), false);
    nearLane_ = r.project(laneAt(base, 3) + Up * .46f);
    farLane_ = r.project(laneAt(base, 3, CrossingTime * 27) + Up * .46f);
    currents(r, base, t, hue);
    for (const auto& item : fight.drops)
        drawDrop(r, item, base, t, kind);
    for (int i = 0; i < fight.players; ++i) {
        const auto& pilot = fight.pilots[i];
        auto player = laneAt(base, pilot.x);
        if (fight.players == 2) {
            float overlap = clamp01(1 - std::abs(fight.pilots[1].x - fight.pilots[0].x));
            player += East * ((i ? 1 : -1) * 1.32f * overlap) + Up * (i * overlap);
        }
        auto color = i ? 0xff72c5 : Aqua;
        suit_ = Outfits.at(i ? (outfit == 2 ? 1 : 2) : outfit);
        std::vector<Vec3> path;
        for (int j = 0; j <= 22; ++j) {
            float u = j * .43f;
            path.push_back(player - North * u
                - East * (pilot.bank * (1.9f * u / (u + 1)) + .32f * std::sin(u - t * 4))
                + Up * (.28f * std::sin(t * 4 - u) + .06f * u));
        }
        bool shield = pilot.shield > 0;
        float yaw = pilot.bank * .51f;
        wings(r, path[3], yaw, t, color);
        snake(path, yaw, shield, pilot.hurt > .56f);
        if (shield) {
            ring(r, player, East, Up, 2.55f, .08f, color);
            ring(r, player, right(t * 4), Up, 2.53f, .066f, Frost);
            r.sparkle(player + Up * 2.45f, color, 1.f, 234, true);
        }
        if (pilot.glow > 0) r.sparkle(player + Up, Lemon, 2.1f, int(pilot.glow * 355), true);
        for (int j = 0; j < pilot.charge; ++j) {
            auto q = player + East * (j - (pilot.charge - 1) * .5f) * .99f + Up * 1.92f;
            starGem(r, q, .5f, t);
        }
    }
    flightBursts(r, fight, base, head);
    r.finish();
}
} // namespace snakecraft::wild
