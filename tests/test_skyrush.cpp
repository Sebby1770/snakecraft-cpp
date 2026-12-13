#include "SkyRush.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;

void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void circuit(int course, bool fast)
{
    Survival g(1);
    SkyRush race;
    race.begin(g, course);
    const auto start = g.head();
    const float phase = g.phase();
    const float yaw = g.yaw;
    check(!race.finished() && !race.medal() && !race.passed && !race.elapsed, "fresh race");
    check(race.course == course && race.gates.size() >= 10, "course selected");
    check(g.realm.enemies.empty() && g.wolves.empty(), "safe launch");
    check(std::none_of(g.nodes.begin(), g.nodes.end(),
              [](const Node& n) { return n.kind == Kind::Apple || n.kind == Kind::Golden; }),
        "no survival pickups");
    check(distance(g.body.front(), g.body.back()) > 6, "trail starts behind head");
    check(dot(g.head() - g.body.back(), forward(g.yaw)) > 6, "tail follows starting heading");
    // Recompute steering from the next visible target ten times a second.
    // Even the tightest course must be finishable with steering alone.
    bool holdingSpace = false;
    for (int i = 0; i < 700 && !race.finished(); ++i) {
        int before = race.passed;
        auto delta = race.gates[before].center - g.head();
        float turn = std::remainder(std::atan2(delta.x, -delta.z) - g.yaw, 2 * Pi);
        float range = std::hypot(delta.x, delta.z);
        Input input;
        if (std::abs(turn) > .12f) input.turn = turn > 0 ? 1.f : -1.f;
        if (fast) {
            input.sprint = true;
            input.jump = !holdingSpace && !g.airborne() && g.stamina > 25 && range < 7 && range > 4;
            input.glide = holdingSpace = input.jump || g.airborne();
            input.dash = !g.dashCooldown && std::abs(turn) < .25f && range > 6;
        }
        race.step(g, .1f, input);
        check(race.passed == before || race.passed == before + 1, "count each gate once");
        if (race.passed != before) check(g.stamina > 96, "gate restores stamina");
    }
    check(race.finished() && race.passed == int(race.gates.size()), "all gates reachable");
    check(race.medal() >= (fast ? 3 : 1), "medal target reachable");
    check(fast ? race.perfect >= race.passed / 2 : race.perfect == 0, "only accurate aerial passes boost");
    check(g.phase() == phase && g.health == 100 && g.hunger == 100 && !g.starMask, "survival rules paused");

    const float time = race.elapsed;
    const auto finish = g.head();
    race.step(g, 10, { .sprint = true });
    check(race.elapsed == time && g.head() == finish && g.events.empty(), "finish freezes time and movement");
    race.begin(g, course);
    check(g.head() == start && g.yaw == yaw && !race.elapsed && !race.passed && !race.boost && !race.perfect
            && !race.medal() && !g.dashCooldown && !g.airborne(),
        "retry resets race and movement");
}

void checkpoints()
{
    Survival g(99);
    SkyRush race;
    race.begin(g, 0);
    auto start = g.head();
    race.step(g, std::numeric_limits<float>::infinity(), { });
    check(!race.elapsed && g.head() == start, "invalid timestep ignored");
    auto gate = race.gates.front();
    race.gates.front().center.x += 6;
    race.step(g, 3, { .sprint = true });
    check(!race.passed && g.head().z < race.gates[1].center.z, "missing a ring blocks later gates");
    race.begin(g, 0);
    race.step(g, 1.2f, { .sprint = true, .jump = true, .glide = true, .dash = true });
    check(race.passed == 1 && race.perfect == 1 && race.boost > 0, "swept pass during a long frame");
    check(g.head().z < gate.center.z && g.dashCooldown > 0, "launch boost and dash");
    race.step(g, .1f, { .brake = true });
    check(!race.boost && !g.gliding(), "braking cancels boost and glide");

    race.begin(g, 2);
    race.step(g, 80.f, { .brake = true, .mine = true, .craft = true, .build = true, .pulse = true });
    check(race.elapsed >= 80 && g.night() && g.wolves.empty() && g.realm.enemies.empty() && g.hunger == 100
            && g.health == 100 && !g.wood && !g.shield && g.events.empty(),
        "long race cannot trigger survival mechanics");
}

} // namespace

int main()
{
    try {
        for (int i = 0; i < int(RushCourses.size()); ++i) {
            const auto& c = RushCourses[i];
            check(c.medal(c.gold) == 3 && c.medal(c.silver) == 2 && c.medal(c.bronze) == 1
                    && c.medal(c.bronze + .1f) == 0 && !c.medal(0),
                "inclusive medal thresholds");
            circuit(i, false);
            circuit(i, true);
        }
        checkpoints();
    } catch (const std::exception& error) {
        std::cerr << "Sky Rush tests failed: " << error.what() << '\n';
        return 1;
    }
}
