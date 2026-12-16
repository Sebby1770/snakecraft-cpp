#include "Tidebound.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* why)
{
    if (!condition) throw std::runtime_error(why);
}

int cues(const Dive& d, TideEvent event)
{
    return int(std::count(d.events.begin(), d.events.end(), event));
}

void controls()
{
    Dive d;
    auto start = d.head();
    d.step(1, { });
    d.step(-1, { .rise = true });
    d.step(std::numeric_limits<float>::infinity(), { .fast = true });
    check(d.head() == start && !d.started && !d.seconds && d.air == d.capacity(),
        "wait for a control and a valid timestep");
    d.step(.25f, { .right = true, .fast = true, .rise = true });
    check(
        d.head().y > start.y && d.head().x > start.x && d.head().z < start.z, "turn and rise simultaneously");
    d.step(.25f, { .left = true, .fast = true, .guide = true });
    check(std::abs(d.yaw) < .001f, "manual turn overrides steering assist");
    d.step(.04f, { .dash = true, .ping = true });
    check(d.surge > 0 && d.pulse > 0 && cues(d, TideEvent::Boost) == 1 && cues(d, TideEvent::Sonar) == 1,
        "activate dash and sonar once per frame");
    auto source = d.origin;
    d.step(.12f, { .dash = true, .ping = true });
    check(
        d.origin == source && d.head() != source && !cues(d, TideEvent::Sonar) && !cues(d, TideEvent::Boost),
        "cooldowns and fixed sonar origin");
    for (int i = 0; i < 3; ++i)
        d.step(1, { .brake = true, .rise = true });
    check(d.head().y == 12 && d.speed < .001f, "hover at the surface");
    for (int i = 0; i < 9; ++i)
        d.step(1, { .fast = true, .sink = true });
    check(d.head().y == 1.4f && std::abs(std::hypot(d.head().x, d.head().z) - 32) < .001f,
        "clamp to seabed and perimeter");
    for (std::size_t i = 1; i < d.body.size(); ++i)
        check(std::abs(distance(d.body[i], d.body[i - 1]) - .44f) < .001f, "body links hold their length");
}

void hazards()
{
    for (int action = 0; action < 4; ++action) {
        Dive d(0, 0, false, action == 3);
        d.body.front() = d.jellies[0];
        d.step(.05f, { .brake = true, .dash = action == 1, .ping = action == 2 });
        if (!action) {
            check(d.stings == 1 && d.hurt > 0 && d.air < 80 && cues(d, TideEvent::Sting) == 1,
                "sting consumes air");
            d.step(.1f, { .brake = true });
            check(d.stings == 1 && !cues(d, TideEvent::Sting), "temporary protection from repeated stings");
        } else {
            check(!d.stings && d.air > 99, "dash, sonar and free swim prevent stings");
            check((d.stunned[0] > 0) == (action == 2), "only sonar stuns the jellyfish");
        }
    }
    for (bool surface : { false, true }) {
        Dive d;
        d.air = 35;
        d.body.front() = surface ? Vec3 { 0, 12, 21 } : d.vents[0] + Vec3 { 0, 4, 0 };
        d.step(.1f, { .brake = true });
        check(cues(d, TideEvent::Refill) == 1 && d.air > 35, "vents and surface both restore air");
        d.step(.1f, { .brake = true });
        check(!cues(d, TideEvent::Refill) && d.air > 44, "refill cue plays only once");
    }
    Dive d;
    int warnings = 0;
    for (int i = 0; i < 70 && d.state == DiveState::Swimming; ++i) {
        d.step(1, { .brake = true });
        warnings += cues(d, TideEvent::Low);
    }
    TideLog log;
    check(d.state == DiveState::Stranded && !d.air && warnings == 1 && cues(d, TideEvent::Out) == 1,
        "low air warning precedes defeat");
    auto end = d.head();
    d.step(1, { .fast = true });
    check(d.head() == end && d.events.empty() && !d.finish(log) && log == TideLog { },
        "stranded run cannot earn progress");
}

void pearls()
{
    unsigned collected = 0;
    for (int sea = 0; sea < 3; ++sea) {
        Dive d(sea, collected, false, true);
        check(d.seeking && d.nearestPearl() >= 0 && d.target() == d.treasure[d.nearestPearl()],
            "free swim targets the nearest missing pearl");
        int pickups = 0;
        for (int i = 0; i < 1200 && d.nearestPearl() >= 0; ++i) {
            d.step(.04f, { .guide = true });
            pickups += cues(d, TideEvent::Pearl);
            check(d.air == d.capacity() && d.state == DiveState::Swimming && !d.goal,
                "free swim is independent of the timed route");
        }
        collected |= 7u << (sea * 3);
        check(d.pearls == collected && pickups == 3 && d.nearestPearl() == -1, "three unique pearls per sea");
        check(d.capacity() == 135 && d.reach() == (sea ? 7 : 5), "capacity and sonar upgrades");
        TideLog log;
        check(!d.finish(log) && log == TideLog { }, "free swim cannot set a record");
        Dive replay(sea, collected);
        replay.body.front() = replay.treasure[0];
        replay.step(.01f, { .brake = true });
        check(replay.found(0) && !cues(replay, TideEvent::Pearl), "no duplicate pickup after restart");
    }
}

void campaign(bool fast)
{
    TideLog log;
    for (int course = 0; course < 4; ++course) {
        int sea = std::min(course, 2);
        Dive d(sea, fast ? 511 : 0, course == 3);
        check(!d.finish(log), "an unfinished dive cannot set a time");
        if (sea == 1) {
            for (int i = 0; i < 160; ++i)
                d.step(.03f, { .guide = true });
            check(!d.goal && d.gap() <= d.reach() && d.speed < .01f, "guide waits for sonar at the wreck");
        }
        TideEvent expected = sea == 0 ? TideEvent::Rescue : sea == 1 ? TideEvent::Echo : TideEvent::Ring;
        for (int frame = 0; frame < 2400 && d.state == DiveState::Swimming; ++frame) {
            int prev = d.goal;
            bool ping = sea == 1 && d.gap() < d.reach() && !d.cooldown;
            d.step(fast ? .016f : .034f, { .fast = fast, .guide = true, .ping = ping });
            check(d.goal - prev == cues(d, expected) && d.goal - prev <= 1,
                "ordered objectives have unique cues");
            if (prev != d.goal && sea == 1) check(d.pulse > 0, "sonar releases each echo");
            if (prev != d.goal && sea == 2) check(d.surge > 0, "rings boost the swimmer");
        }
        check(d.atExit() && d.state == DiveState::Clear && cues(d, TideEvent::Won) == 1,
            "complete every route with steering assist");
        auto end = d.head();
        d.step(.1f, { .dash = true });
        check(d.events.empty() && d.head() == end, "finish holds the last view");
        check(d.finish(log) && log.best[course] > 0 && log.unlocked == std::min(course + 1, 2),
            "record and unlock next dive");
        auto record = log;
        d.seconds += 1;
        check(!d.finish(log) && log == record, "slower runs preserve records");
        check(log.endings
                == (course < 2        ? 0u
                        : course == 2 ? 1u
                                      : 3u),
            "track both final routes independently");
    }
    check(Dive(2, 0, false).route != Dive(2, 0, true).route, "route choice changes the course");
}

struct Scratch {
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-tidebound-" + std::to_string(std::random_device { }()));
    Scratch() { check(fs::create_directory(dir), "create temporary folder"); }
    ~Scratch()
    {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

void saves()
{
    Scratch tmp;
    check(TideLog::load(tmp.dir) == TideLog { }, "missing journal starts fresh");
    TideLog saved { 511, 3, 2, false, { 1111, 2222, 3333, 4444 }, { 1500, 2300, 0 } };
    check(saved.save(tmp.dir) && TideLog::load(tmp.dir) == saved,
        "restore all records, collectibles and companion setting");
    auto invalid = saved;
    invalid.unlocked = -1;
    check(
        !invalid.save(tmp.dir) && TideLog::load(tmp.dir) == saved, "bad save cannot replace a good journal");
    check(!saved.save(tmp.dir / "missing"), "report an unwritable destination");
    for (auto row : { "2 511 3 2 1 10 20 30 40", "1 512 0 0 1 1 2 3 4", "1 1 4 2 1 1 2 3 4",
             "1 1 2 1 1 1 2 3 4", "1 1 0 3 1 1 2 3 4", "1 1 0 1 1 1 2 3 -4", "1 1 0 1 1 1 2 3 8640001",
             "1 1 0 1 1 1 2 3", "1 1 0 1 1 1 2 3 4 trailing" }) {
        std::ofstream(tmp.dir / "tidebound.txt") << row << " 0 0 0" << '\n';
        check(TideLog::load(tmp.dir) == TideLog { }, "reject malformed journal");
    }
    check(saved.save(tmp.dir) && TideLog::load(tmp.dir) == saved, "replace damaged journal");
}
} // namespace

int main()
{
    try {
        controls();
        hazards();
        pearls();
        campaign(false);
        campaign(true);
        saves();
    } catch (const std::exception& error) {
        std::cerr << "Tidebound tests failed: " << error.what() << '\n';
        return 1;
    }
}
