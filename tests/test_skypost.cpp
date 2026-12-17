#include "SkyPost.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

bool event(const SkyPost& race, SkyEvent cue)
{
    return std::find(race.flight.events.begin(), race.flight.events.end(), cue) != race.flight.events.end();
}

// Steer towards the green shortcut, then let the guide take the last turn.
// Only use information and controls available to players.
Pilot courier(const SkyPost& race)
{
    Pilot p { .fast = true, .guide = true, .shield = race.warning() > .52f };
    auto bearing = [&](Vec3 v) { return std::remainder(std::atan2(v.x, -v.z) - race.flight.yaw, 2 * Pi); };
    Vec3 delta = race.destination() - race.flight.head();
    p.dash = std::abs(bearing(delta)) < .26f && length(delta) > 17;
    if (race.ringActive) {
        Vec3 v = race.ring - race.flight.head();
        float turn = bearing(v);
        if (std::abs(turn) < 1.1f && length(v) > 2) {
            p.right = turn > .04f;
            p.left = turn < -.04f;
            p.rise = v.y > .7f;
            p.sink = v.y < -.7f;
        }
    }
    return p;
}

SkyPost fly(int index, bool shortcuts)
{
    SkyPost race(index);
    const auto& route = PostRoutes[index];
    check(race.flight.patrol && race.flight.enemies.empty() && race.flight.region == 0, "peaceful skies");
    check(!race.carrying() && !race.medal() && race.remaining() == route.limit, "ready at the post office");
    race.step(1, { });
    race.step(std::numeric_limits<float>::infinity(), { .guide = true });
    check(!race.flight.started && race.time() == 0, "wait for first control");
    int gates = 0, hits = 0, deliveries = 0;
    for (int frame = 0; frame < 6000 && race.state == PostState::Flying; ++frame) {
        int stop = race.done;
        check(race.flight.target == route.isles[stop], "next island");
        bool drop = race.carrying();
        race.step(1.f / 60, shortcuts ? courier(race) : Pilot { .guide = true });
        gates += event(race, SkyEvent::Gate);
        hits += event(race, SkyEvent::Hit);
        if (event(race, SkyEvent::Arrival)) {
            check(race.done == stop + 1 && race.carrying() != drop, "alternate pickups and deliveries");
            if (drop) ++deliveries;
        }
    }
    check(race.state == PostState::Finished && race.done == route.stops, "complete route before timeout");
    check(!race.carrying() && deliveries * 2 == route.stops && race.flight.target == 0, "deliver at home");
    check(!race.ringActive && !race.stormActive && !race.warning(), "clear markers at finish");
    check(gates == race.boosts && hits == race.strikes, "one event per gate or strike");
    check(race.time() == race.flight.elapsed + 2 * hits, "penalties count towards medal");
    if (shortcuts)
        check(gates > 0 && race.medal() == 3, "gold is reachable using the controls");
    else
        check(hits > 0 && race.medal() == 1, "guide can finish while missing shortcuts");
    float finish = race.time();
    race.step(.5f, { .fast = true });
    check(race.time() == finish && race.flight.events.empty(), "freeze clock and clear stale events");
    return race;
}

void hazards()
{
    SkyPost p;
    p.flight.body.front() = p.ring;
    p.step(.1f, { .brake = true, .dash = true });
    check(event(p, SkyEvent::Dash) && event(p, SkyEvent::Gate), "preserve events across substeps");
    check(p.flight.dash > .4f && !p.flight.boost && !p.ringActive, "ring extends dash and resets cooldown");
    p.step(.1f, { .brake = true });
    check(p.boosts == 1 && !event(p, SkyEvent::Gate), "ring cannot repeat");

    SkyPost storm(2);
    check(!storm.warning(), "storm starts outside warning range");
    storm.flight.body.front() = storm.storm - storm.direction * 18;
    check(storm.warning() > 0 && storm.warning() < 1, "warn before impact");
    storm.flight.body.front() = storm.storm;
    SkyPost safe = storm;
    storm.step(.1f, { .brake = true });
    check(event(storm, SkyEvent::Hit) && !storm.stormActive && storm.strikes == 1, "one strike");
    storm.step(.1f, { .brake = true });
    check(storm.strikes == 1, "storm dissipates");
    safe.step(.1f, { .brake = true, .shield = true });
    check(
        event(safe, SkyEvent::Reflected) && !safe.stormActive && safe.strikes == 0, "shield disperses storm");
}

void records()
{
    struct TempDir {
        fs::path path =
            fs::temp_directory_path() / ("post-tests-" + std::to_string(std::random_device { }()));
        TempDir() { check(fs::create_directory(path), "create temporary folder"); }
        ~TempDir() { fs::remove_all(path); }
    } tmp;
    PostRecords records;
    check(!PostRecords::load(tmp.path), "no existing times");
    for (int i = 0; i < 3; ++i) {
        SkyPost late(i);
        check(!records.record(late), "no time for unfinished delivery");
        for (int n = 0; n < 90; ++n)
            late.step(1.f, { .brake = true });
        check(late.state == PostState::Timeout && !late.remaining() && !late.medal() && !records.record(late),
            "timeout gives no record");
        auto guided = fly(i, false);
        auto fast = fly(i, true);
        check(records.record(guided) && records.record(fast) && !records.record(guided)
                && !records.record(fast),
            "replace only with a faster finish");
        check(records.best[i] == fast.time() && records.save(tmp.path), "save best time");
        auto restored = PostRecords::load(tmp.path);
        check(restored && restored->best == records.best, "exact round trip");
    }
    auto broken = records;
    broken.best[0] = std::numeric_limits<float>::quiet_NaN();
    check(!broken.save(tmp.path) && PostRecords::load(tmp.path).value().best == records.best,
        "bad data cannot replace a record");
    for (auto bad : { "SKYPOST 2 0 0 0", "SKYPOST 1 -1 0 0", "SKYPOST 1 1 2", "SKYPOST 1 1 2 999",
             "SKYPOST 1 0 0 0 junk", "SKYHOLD 1 0 0 0", "SKYPOST 1 nan 0 0" }) {
        std::ofstream(tmp.path / "skypost.txt") << bad;
        check(!PostRecords::load(tmp.path), "reject malformed record");
    }
}
} // namespace

int main()
{
    try {
        hazards();
        records();
    } catch (const std::exception& error) {
        std::cerr << "Sky Post test failed: " << error.what() << '\n';
        return 1;
    }
}
