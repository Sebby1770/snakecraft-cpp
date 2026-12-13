#include "SkyRush.hpp"

#include <algorithm>
#include <cmath>
#include <span>

namespace snakecraft::wild {
namespace {

// X/Z control points. The first is the launch pad, the rest are rings.
// Every route can be completed on foot. Tangent directions at bends put
// the next gate in view as the player starts to turn.
struct Point {
    float x, z;
    Vec3 at() const { return { x, 0, z }; }
};

constexpr Point Meadow[] = { { 0, 23 }, { 0, 13 }, { 0, 3 }, { 0, -7 }, { 9, -10 }, { 18, -10 }, { 23, -17 },
    { 18, -26 }, { 8, -29 }, { -2, -32 }, { -13, -28 } };
constexpr Point Orchard[] = { { 7, 14 }, { -1, 21 }, { -10, 26 }, { -19, 25 }, { -25, 19 }, { -27, 10 },
    { -20, 6 }, { -12, 9 }, { -8, 1 }, { -11, -9 }, { -17, -17 }, { -24, -19 }, { -31, -13 }, { -34, -3 },
    { -32, 6 } };
constexpr Point Ridge[] = { { -9, -2 }, { -11, -12 }, { -16, -20 }, { -13, -28 }, { -4, -32 }, { 6, -31 },
    { 10, -23 }, { 15, -15 }, { 23, -18 }, { 30, -14 }, { 34, -5 }, { 33, 5 }, { 32, 14 }, { 25, 23 },
    { 15, 26 }, { 11, 18 }, { 7, 10 }, { -2, 10 }, { -7, 19 }, { -6, 29 }, { 3, 34 } };

struct Route {
    std::span<const Point> points;
    float radius, daylight;
    unsigned seed;
};
constexpr std::array<Route, RushCourses.size()> Routes { {
    { Meadow, 3.1f, 12, 1770 },
    { Orchard, 2.8f, 40, 7529 },
    { Ridge, 2.55f, 57, 4489 },
} };

float heading(Vec3 dir)
{
    return std::atan2(dir.x, -dir.z);
}

bool nearTrack(Vec3 p, Vec3 a, Vec3 b, float clearance)
{
    p.y = 0;
    Vec3 segment = b - a;
    float t = std::clamp(dot(p - a, segment) / dot(segment, segment), 0.f, 1.f);
    return distance(p, a + segment * t) < clearance;
}

} // namespace

int SkyRush::gateCount(int courseIndex)
{
    if (courseIndex < 0 || courseIndex >= int(Routes.size())) return 0;
    return int(Routes[courseIndex].points.size()) - 1;
}

void SkyRush::begin(Survival& game, int courseIndex)
{
    *this = SkyRush { };
    course = std::clamp(courseIndex, 0, int(Routes.size()) - 1);
    const auto& route = Routes[course];
    const auto points = route.points;
    game = Survival(route.seed);
    game.elapsed = route.daylight;
    game.realm.enemies.clear();
    // Keep the survival collectibles outside reach without hatching Nova.
    game.stars.fill({ 0, 0, Radius * 3 });
    auto start = points[0].at();
    auto direction = normalized(points[1].at() - start);
    game.yaw = heading(direction);
    game.body.front() = { start.x, ground(start.x, start.z) + HeadRadius, start.z };
    // Use the launch lane for the entire starting tail, not only the head.
    auto behind = start - direction * 9;
    std::erase_if(game.nodes, [&](const Node& node) {
        if (node.kind == Kind::Apple || node.kind == Kind::Golden) return true;
        float clearance = route.radius + node.radius + .75f;
        Vec3 prev = behind;
        for (auto point : points) {
            if (nearTrack(node.pos, prev, point.at(), clearance)) return true;
            prev = point.at();
        }
        return false;
    });
    Vec3 oldStart = game.trail_.front();
    Vec3 side { -direction.z, 0, direction.x };
    for (auto& point : game.trail_) {
        auto local = point - oldStart;
        point = start + side * local.x - direction * local.z;
    }
    game.followTrail(0);

    for (std::size_t i = 1; i < points.size(); ++i) {
        auto p = points[i].at();
        auto tangent = normalized(p - points[i - 1].at());
        if (i + 1 < points.size()) tangent += normalized(points[i + 1].at() - p);
        p.y = ground(p.x, p.z) + 2.15f;
        gates.push_back({ p, route.radius, heading(tangent) });
    }
}

void SkyRush::step(Survival& game, float seconds, Input input)
{
    game.events.clear();
    if (gates.empty() || finished() || !std::isfinite(seconds) || seconds <= 0) return;
    input.turn = std::clamp(input.turn, -1.f, 1.f);
    // Test the head against the ring during every movement step. At full dash
    // the head travels less than its radius per step, even on a slow frame.
    seconds = std::min(seconds, 300.f);
    const int steps = int(std::ceil(seconds * 120.f));
    const float dt = seconds / steps;
    for (int i = 0; i < steps && !finished(); ++i) {
        clock_ += dt;
        elapsed = float(clock_);
        if (input.brake) boost = 0;
        if (boost > 0) {
            game.speed = std::max(11.5f, game.speed);
            boost = std::max(0.f, boost - dt);
        }

        // Use the normal movement, steering, dash and collision response. In
        // trials the only cost of crashing is lost time. Survival stays paused.
        game.hurt = 1;
        game.move(dt, input);
        game.hurt = 0;
        game.messageTime = 0;
        input.jump = input.dash = false;

        const auto& gate = gates[passed];
        const Vec3 offset = game.head() - gate.center;
        const float along = dot(offset, forward(gate.yaw));
        if (std::abs(along) > HeadRadius) continue;
        const float radial = dot(offset, offset) - along * along;
        if (radial > gate.radius * gate.radius) continue;
        ++passed;
        game.stamina = 100;
        if (game.airborne() && radial <= 1.35f * 1.35f) {
            ++perfect;
            boost = .4f;
        }
    }
}

} // namespace snakecraft::wild
