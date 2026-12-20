#include "Evercoil.hpp"
#include "RangeLand.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using namespace snakecraft::wild;
constexpr RangeKeys North { .fast = true };
constexpr RangeKeys Halt { .brake = true };
constexpr RangeKeys Guide { .fast = true, .guide = true };
constexpr RangeKeys Pulse { .brake = true, .pulse = true };

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}
int count(const Evercoil& g, RangeEvent e)
{
    return int(
        std::count_if(g.events.begin(), g.events.end(), [e](auto notice) { return notice.type == e; }));
}
struct Folder {
    fs::path dir = fs::temp_directory_path() / ("evercoil-" + std::to_string(std::random_device { }()));
    Folder() { check(fs::create_directory(dir), "create test profile"); }
    ~Folder()
    {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

void controls()
{
    Evercoil g;
    auto& s = g.snakes[0];
    check(g.players == 1 && s.p.x == FirstTrail.x && s.p.z == FirstTrail.z, "start outside Bloomhaven");
    check(s.target.kind == RangeGoal::Nest && rangeDistance(s.p, s.target.p) == 25, "first nest lies ahead");
    g.step(.5f, { });
    g.step(-1, { Guide });
    g.step(std::numeric_limits<float>::quiet_NaN(), { Guide });
    check(!g.started && !g.elapsed, "wait for input");
    g.step(.5f, { { { .right = true, .soar = true } } });
    check(s.yaw > 0 && s.lift > 5 && s.energy < 100, "climb freely");
    g.step(1, { Halt });
    check(!s.lift && !s.speed, "brake to land");
    g.step(.1f, { Pulse });
    check(s.pulse > 0 && count(g, RangeEvent::Pulse) == 1, "one pulse for many fixed ticks");
    g.step(.2f, { Pulse });
    check(!count(g, RangeEvent::Pulse), "wait for pulse recharge");
    g.cycle(0);
    check(s.target.region == 1, "cycle unlit regions");
    g.select(0, 0);
    check(s.target.region == 0, "select specific region");
    g.mark(0, { -1, 0, RangeDepth + 7 });
    check(s.target.kind == RangeGoal::Pin && s.target.p.x == RangeWidth - 1 && s.target.p.z == 7,
        "waypoint wraps at both seams");
    auto target = s.target.p;
    g.mark(0, { std::numeric_limits<float>::infinity(), 0, 0 });
    g.select(-1, 0);
    g.select(0, RegionCount);
    check(s.target.p == target, "ignore invalid map input");

    Evercoil base;
    auto quick = base;
    quick.level[1] = 3;
    for (auto* game : { &base, &quick }) {
        game->snakes[0].yaw = Pi;
        game->step(1, { North });
    }
    check(quick.snakes[0].speed > base.snakes[0].speed && quick.snakes[0].energy > base.snakes[0].energy,
        "Windrider increases speed and reduces drain");
}

void crossing()
{
    Evercoil g;
    auto& s = g.snakes[0];
    // Keep the same controls down for an entire circuit of the globe.
    bool crossed = false, swam = false;
    float travelled = 0;
    for (int k = 0; k < 2500 && travelled < RangeDepth + 10; ++k) {
        Vec3 before = s.p;
        g.step(.1f, { North });
        if (s.p.z > before.z + RangeDepth / 2) crossed = true;
        travelled += rangeDistance(before, s.p);
        check(rangeDistance(before, s.p) < 6 && s.body[0] == s.p, "continuous motion across north seam");
        for (std::size_t j = 1; j < s.body.size(); ++j)
            check(distance(s.body[j], s.body[j - 1]) < .8f, "no split trail on boundary");
    }
    check(crossed && travelled >= RangeDepth && std::popcount(g.visited) >= 3, "circumnavigate north-south");
    g.mark(0, { s.p.x + 470, 0, s.p.z });
    for (int k = 0; k < 400 && !s.arrived; ++k) {
        g.step(.1f, { Guide });
        if (landWater(s.p.x, s.p.z)) {
            swam = true;
            check(std::abs(s.p.y - s.lift - .5f) < .01f, "cross water at sea level");
        }
    }
    check(s.arrived && swam, "reach the opposite bank");
}

void beacons()
{
    Evercoil g;
    auto& s = g.snakes[0];
    auto base = s.body.size();
    g.step(1.f, { North });
    int collected = count(g, RangeEvent::Collect);
    g.step(.3f, { North });
    check(g.cubs() == 1 && g.rescued[0] == 1 && s.body.size() == base + 2, "first rescue on starting route");
    check(g.dust >= 8 && collected + count(g, RangeEvent::Collect) >= 3, "follow the stardust trail");
    g.towardTown(0, 0);
    for (int k = 0; k < 100 && !s.arrived; ++k)
        g.step(.1f, { Guide });
    g.step(.6f, { Guide });
    check(g.town(0) == 0 && s.arrived && s.speed == 0, "guide stops inside town");
    int dust = g.dust;
    check(g.upgrade(0, 0) && g.dust == dust - 6 && s.hp == 8 && g.maxHp() == 8, "health purchase");
    check(!g.upgrade(0, 0) && !g.upgrade(1, 1) && !g.upgrade(0, 3), "validate transaction before spending");
    g.dust = 108;
    for (int slot = 0; slot < 3; ++slot) {
        for (int n = g.level[slot]; n < 3; ++n)
            check(g.price(slot) == 6 * (n + 1) && g.upgrade(0, slot), "rank prices and purchases");
        check(!g.upgrade(0, slot), "rank cap");
    }
    check(g.maxHp() == 12 && g.pulseTime() < 1.7f && g.pulseRange() == 42, "shop effects");
    g.mark(0, beaconAt(0));
    for (int k = 0; k < 400 && !s.arrived; ++k)
        g.step(.1f, { Guide });
    check(s.arrived && !g.beacons, "cannot light a beacon before its cubs return");
    for (int r = 0; r < RegionCount; ++r) {
        g.mark(0, relicAt(r));
        int relicEvents = 0;
        for (int j = 0; j < 700 && !(g.relics & (1u << r)); ++j) {
            g.step(.2f, { Guide });
            relicEvents += count(g, RangeEvent::Relic);
        }
        check((g.relics & (1u << r)) && relicEvents == 1, "glide through any marked sky relic");
        g.step(.1f, { Guide });
        check(!count(g, RangeEvent::Relic), "no duplicate relic awards");
    }
    check(std::popcount(g.relics) == 12 && g.dust >= 120, "collect all twelve relics");
}

void combat()
{
    Evercoil g(2);
    auto& s = g.snakes[0];
    g.hunters.resize(1);
    auto& h = g.hunters.front();
    h.p = h.home = s.p;
    g.step(.2f, { Halt, Halt });
    check(s.hp == 5 && count(g, RangeEvent::Hit) == 1, "hunter hit and protection interval");
    g.step(.2f, { Pulse, Pulse });
    check(g.defeated == 1 && h.respawn > 0 && count(g, RangeEvent::Defeat) == 1,
        "two simultaneous pulses defeat one hunter once");
    check(s.hp == 5 && g.dust == 2, "hunter award");
    g.step(1, { Halt, Halt });
    g.step(1, { Halt, Halt });
    s.hp = 1;
    h.p = s.p;
    h.respawn = 0;
    g.step(.1f, { Halt, Halt });
    check(s.down > 5 && count(g, RangeEvent::Down) == 1, "hunter knocks out player one");
    g.step(1, { Halt, Pulse });
    g.step(.5f, { Halt, Halt });
    check(!s.down && s.hp == 6, "nearby teammate accelerates revival");

    Evercoil finale;
    finale.hunters.clear();
    finale.rescued.fill(7);
    finale.beacons = (1u << RegionCount) - 1;
    finale.level[1] = 3;
    finale.cycle(0);
    auto& pilot = finale.snakes[0];
    for (int j = 0; j < 250 && rangeDistance(pilot.p, finale.boss) > 16; ++j)
        finale.step(.1f, { Guide });
    check(rangeDistance(pilot.p, finale.boss) <= 16, "approach boss inside pulse range");
    check(!pilot.lift && pilot.body[12].y < pilot.p.y + 2, "land clear of the camera at top flight speed");
    finale.bossTimer = 1.1f;
    finale.step(.2f, { Guide });
    check(count(finale, RangeEvent::Warning), "warn both players before a shockwave");
    int hp = pilot.hp;
    finale.step(1, { { { .guide = true, .soar = true } } });
    check(count(finale, RangeEvent::Strike) && pilot.hp == hp && pilot.lift > 10,
        "can leap over a shockwave while holding guide");
    finale.step(1, { Guide });
    finale.bossTimer = .1f;
    finale.step(.2f, { Guide });
    check(pilot.hp == hp - 1, "shockwave hits grounded pilots");
}

void journal()
{
    Folder tmp;
    Evercoil g;
    check(!Evercoil::load(tmp.dir), "new journey has no save");
    check(g.save(tmp.dir), "write new journey");
    auto duo = Evercoil::load(tmp.dir, 2).value();
    check(duo.players == 2 && rangeDistance(duo.snakes[0].p, duo.snakes[1].p) <= 4,
        "new co-pilot joins alongside");
    duo.step(1, { Guide, Guide });
    duo.step(.45f, { Guide, Guide });
    check(duo.rescued[0] == 1 && count(duo, RangeEvent::Rescue) == 1, "no shared-nest double reward");
    check(duo.snakes[0].target.p != duo.snakes[1].target.p, "co-pilots divide the remaining work");
    duo.mark(1, { 2200, 0, 2240 });
    duo.step(1, { Halt, Guide });
    check(duo.save(tmp.dir), "checkpoint in flight");
    auto solo = Evercoil::load(tmp.dir, 1).value();
    check(solo.players == 1 && !solo.started && solo.sparks[0].respawn == duo.sparks[0].respawn
            && solo.dust == duo.dust && solo.rescued == duo.rescued,
        "resume solo, preserving party progress and spent pickups");
    solo.step(1, { Guide });
    check(solo.save(tmp.dir), "rewrite solo");
    auto both = Evercoil::load(tmp.dir, 2).value();
    check(both.snakes[0].p == solo.snakes[0].p && both.snakes[1].p == duo.snakes[1].p
            && both.snakes[1].target.p == duo.snakes[1].target.p
            && both.snakes[1].target.kind == RangeGoal::Pin,
        "a returning pilot keeps their position and pin");
    both.setPlayers(1);
    both.setPlayers(2);
    check(both.snakes[1].p == duo.snakes[1].p, "toggle party size without teleporting");
    both.level[0] = 4;
    check(!both.save(tmp.dir) && Evercoil::load(tmp.dir), "invalid overwrite preserves save");
    auto path = tmp.dir / "evercoil.txt";
    std::ofstream(path, std::ios::app) << "corrupt";
    check(!Evercoil::load(tmp.dir), "reject trailing data");
    for (auto data : { "EVERCOIL 1 1", "EVERCOIL 2 0", "EVERCOIL 1 77777 0 0 0 0 0 1" }) {
        std::ofstream(path) << data;
        check(!Evercoil::load(tmp.dir), "reject truncated or invalid saves");
    }
}

void campaign(int players)
{
    Evercoil g(players);
    int rescues = 0, beacons = 0, wins = 0;
    auto links = g.snakes[0].body.size();
    for (int frame = 0; frame < 9000 && !g.won; ++frame) {
        auto pilot = Guide;
        pilot.pulse = g.bossActive() || frame % 15 == 0;
        g.step(.2f, { pilot, pilot });
        rescues += count(g, RangeEvent::Rescue);
        beacons += count(g, RangeEvent::Beacon);
        wins += count(g, RangeEvent::Victory);
    }
    check(g.cubs() == 36 && rescues == 36, "each nest rescued once");
    check(std::popcount(g.beacons) == 12 && beacons == 12, "light every beacon");
    check(std::popcount(g.visited) == 12, "discover all regions");
    check(g.won && !g.bossActive() && !g.bossHp && wins == 1, "defeat the guardian");
    for (int i = 0; i < players; ++i)
        check(g.snakes[i].body.size() >= links + 72, "every rescue grows both snakes");
    auto before = g.snakes[0].p;
    g.step(1, { North });
    check(g.won && !count(g, RangeEvent::Victory) && rangeDistance(before, g.snakes[0].p) > 1,
        "free roam continues after victory");
    Folder tmp;
    check(g.save(tmp.dir), "write completed world");
    auto loaded = Evercoil::load(tmp.dir, players);
    check(loaded && loaded->won && loaded->beacons == g.beacons && loaded->rescued == g.rescued,
        "persist free roam");
}
} // namespace

int main()
{
    try {
        controls();
        crossing();
        beacons();
        combat();
        journal();
        campaign(1);
        campaign(2);
    } catch (const std::exception& e) {
        std::cerr << "Evercoil: " << e.what() << '\n';
        return 1;
    }
}
