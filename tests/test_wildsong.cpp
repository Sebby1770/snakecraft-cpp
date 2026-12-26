#include "Evercoil.hpp"
#include "RangeLand.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using namespace snakecraft::wild;

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

struct Journal {
    fs::path dir
        = fs::temp_directory_path() / ("snakecraft-wildsong-" + std::to_string(std::random_device { }()));
    Journal() { check(fs::create_directory(dir), "create private save directory"); }
    ~Journal()
    {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    void write(const std::string& text) const
    {
        std::ofstream out(dir / "evercoil.txt");
        out << text;
        out.close();
        check(bool(out), "prepare journal fixture");
    }
};

constexpr RangeKeys Follow { .guide = true };
constexpr RangeKeys Brake { .brake = true };
constexpr RangeKeys Dash { .dash = true };
constexpr RangeKeys Fly { .soar = true };

RangeKeys sprint(const RangeSnake& s)
{
    return { .fast = true, .guide = true, .dash = !s.recharge };
}

bool happened(const Evercoil& game, RangeEvent type)
{
    return std::any_of(game.events.begin(), game.events.end(), [=](auto e) { return e.type == type; });
}

// Leave from the current position and fly the whole approach. The clock
// must stay stopped until the player passes the first ring in the air.
int fly(Evercoil& game, int region, bool fast)
{
    const auto& s = game.snakes[0];
    auto before = s.p;
    bool replay = game.best[region] > 0;
    game.startSong(0, region);
    check(s.p == before && !s.race && s.target.index == 0, "start a trail without teleporting");
    int gates = 0;
    for (int step = 0; step < 1800; ++step) {
        check(
            s.target.kind == RangeGoal::Song && s.target.p == songGate(region, gates), "track the next gate");
        check(regionAt(s.target.p) == region && std::abs(length(gateNormal(region, gates)) - 1) < .001f,
            "gate geometry in the chosen region");
        if (!gates) check(!s.race, "travel to the course is untimed");
        game.step(.1f, { fast ? sprint(s) : Follow });
        for (auto e : game.events) {
            if (e.type == RangeEvent::Gate) {
                ++gates;
                check(e.region == region && e.nest == gates && s.target.index == gates && s.lift > 10
                        && s.flash,
                    "credit each airborne crossing exactly once");
            } else if (e.type == RangeEvent::Befriend || e.type == RangeEvent::FinishSong) {
                check(gates == GateCount - 1 && e.region == region && e.nest > 0,
                    "complete every ring in order");
                check((e.type == RangeEvent::FinishSong) == replay, "first clear and replay differ");
                check(s.target.kind != RangeGoal::Song && s.flash, "resume the main journey at the finish");
                return e.nest;
            }
        }
    }
    throw std::runtime_error("course could not be completed by flight");
}

void crossings()
{
    Evercoil g;
    auto& s = g.snakes[0];
    g.startSong(0, 0);
    // Stand directly under the first gate. The marker alone must not
    // advance the timer or earn a gate while the player is on the ground.
    s.p = songGate(0, 0);
    s.p.y = landHeight(s.p.x, s.p.z) + .5f;
    g.step(.2f, { Brake });
    check(!s.target.index && !s.race && !happened(g, RangeEvent::Gate), "fly through a gate to earn it");
    g.step(1, { Follow });
    check(s.target.index == 1 && s.race > 0 && happened(g, RangeEvent::Gate), "climb through the first gate");
    g.startSong(0, 8);
    check(
        !s.target.index && !s.race && !g.best[0] && s.target.p == songGate(8, 0), "switch trails mid-flight");
    g.startSong(0, -1);
    g.startSong(0, RegionCount);
    check(s.target.p == songGate(8, 0), "invalid course selection leaves the current trail alone");
}

void skyTrails()
{
    Evercoil g;
    check(!g.songs() && !g.medals() && !g.bond(0, 0), "spirits must be earned");
    // One continuous journey, with no upgrades or position edits.
    for (int region = 0; region < RegionCount; ++region) {
        int result = fly(g, region, true);
        check(result <= goldTime(region) && result == g.best[region], "earn gold using sprint and dash");
        check(g.songs() == region + 1 && g.medals() == g.songs(), "one medal per course");
        check(g.snakes[0].spirit == region, "meet the local guardian at the last gate");
    }

    // Isolate course earnings from ambient pickups and hunter drops.
    Evercoil repeat;
    repeat.sparks.clear();
    repeat.hunters.clear();
    int first = fly(repeat, 0, true);
    check(first <= goldTime(0) && repeat.dust == 24, "first clear plus gold bonus");
    int slower = fly(repeat, 0, false);
    check(slower > goldTime(0) && repeat.dust == 28, "smaller replay prize without a medal bonus");
    check(repeat.best[0] == first && repeat.songs() == 1 && repeat.medals() == 1, "keep the best time");
    for (int i = 0; i < 4; ++i)
        repeat.rescued[i] = 7;
    repeat.dust = Projects[5].price;
    check(repeat.build(5), "build concert hall");
    fly(repeat, 0, false);
    check(repeat.dust == 8, "concert hall doubles replay prize");
}

void duo()
{
    Evercoil game(2);
    game.startSong(0, 0);
    game.startSong(1, 7);
    std::array<int, 2> gates { };
    for (int k = 0; k < 1500 && game.songs() < 2; ++k) {
        game.step(.1f, { game.best[0] ? Brake : sprint(game.snakes[0]), game.best[7] ? Brake : Follow });
        for (auto e : game.events) {
            if (e.type == RangeEvent::Gate || e.type == RangeEvent::Befriend) {
                check(e.region == (e.player ? 7 : 0), "co-op gates stay on the correct route");
                ++gates[e.player];
            }
        }
    }
    check(gates[0] == GateCount && gates[1] == GateCount && game.songs() == 2, "concurrent courses");
    check(game.snakes[0].spirit == 0 && game.snakes[1].spirit == 7, "independent bonds");
    check(game.bond(0, 7) && game.bond(1, 0), "players can share their unlocked guardians");
    check(game.bond(0, 7) && game.snakes[0].spirit == -1 && game.snakes[1].spirit == 0, "release one bond");
    check(!game.bond(0, 10) && !game.bond(2, 0) && !game.bond(1, RegionCount), "reject invalid bonds");
}

void gifts()
{
    Evercoil g;
    auto& s = g.snakes[0];
    g.best.fill(2300);
    s.hp = 2;
    check(g.bond(0, 4), "bind another stag from the same family");
    g.step(.1f, { Dash });
    check(
        happened(g, RangeEvent::Dash) && s.dash && s.speed > 13 && s.hp == 3, "stag dash restores one heart");
    g.step(.1f, { Dash });
    check(!happened(g, RangeEvent::Dash) && s.hp == 3, "no second dash while recharging");
    for (int j = 0; j < 4; ++j)
        g.step(1, { Brake });
    g.step(.01f, { Dash });
    check(happened(g, RangeEvent::Dash) && s.hp == 4, "dash recharges");

    Evercoil normal, manta;
    normal.snakes[0].yaw = manta.snakes[0].yaw = Pi;
    manta.best[1] = 2100;
    check(manta.bond(0, 1), "bind tide manta");
    normal.step(1, { Fly });
    manta.step(1, { Fly });
    check(std::abs((100 - normal.snakes[0].energy) - 2 * (100 - manta.snakes[0].energy)) < .01f,
        "manta halves the energy cost of flight");

    Evercoil frost;
    frost.best[2] = 2200;
    frost.hunters.front().p = frost.snakes[0].p + forward(0) * 11;
    auto ordinary = frost;
    check(frost.bond(0, 2), "bind frost wyrm");
    ordinary.step(.05f, { Dash });
    frost.step(.05f, { Dash });
    check(!ordinary.defeated && frost.defeated == 1 && frost.hunters.front().respawn > 0,
        "only a frost dash disables nearby hunters");

    Evercoil flame;
    flame.best[3] = 2400;
    check(flame.bond(0, 3), "bind phoenix");
    flame.step(.01f, { { { .pulse = true } } });
    check(
        std::abs(flame.snakes[0].cooldown - flame.pulseTime() * .5f) < .01f, "phoenix halves pulse cooldown");
}

void haven()
{
    Evercoil g;
    auto& s = g.snakes[0];
    g.dust = 200;
    check(!g.build(-1) && !g.build(6) && !g.build(0) && g.dust == 200, "check project and cub requirement");
    for (int i = 0; i < 4; ++i)
        g.rescued[i] = 7;
    for (int j = 0; j < int(std::size(Projects)); ++j) {
        g.dust = Projects[j].price - 1;
        check(!g.build(j) && !g.built(j), "require the full building price");
        ++g.dust;
        check(g.build(j) && g.built(j) && !g.dust, "pay for a new building once");
        g.dust = Projects[j].price;
        check(!g.build(j) && g.dust == Projects[j].price, "do not rebuild");
    }
    check(g.buildings == AllBuildings, "complete haven");
    g.mark(0, Haven);
    for (int j = 0; j < 400 && !s.arrived; ++j)
        g.step(.1f, { Follow });
    check(s.arrived && g.town(0) == -1, "reach the sanctuary outside the city");
    s.hp = 1;
    s.energy = 10;
    g.step(.01f, { Brake });
    check(s.hp == g.maxHp() && s.energy == 100, "hearth restores health and energy");

    g.step(.01f, { Dash });
    check(std::abs(s.recharge - 3) < .01f, "windmill shortens dash recovery");
    s.down = 6;
    s.hp = 0;
    g.step(1, { Brake });
    check(std::abs(s.down - 4) < .01f, "bathhouse speeds recovery");

    Evercoil gather;
    gather.buildings = g.buildings;
    gather.rescued = g.rescued;
    gather.sparks.resize(1);
    gather.sparks.front().p = FirstTrail + Vec3 { 23, 0, 0 };
    gather.snakes[0].energy = 10;
    gather.step(.01f, { Brake });
    check(gather.dust == 1 && std::abs(gather.snakes[0].energy - 34.19f) < .01f,
        "observatory draws in a distant star and orchard adds energy");
}

void visitLookout(Evercoil& g, int player, int region, bool first)
{
    const auto& s = g.snakes[player];
    auto start = s.p;
    unsigned previous = g.wonders;
    int dust = g.dust;
    Vec3 destination = lookoutAt(region);
    check(regionAt(destination) == region && regionAt(wonderAt(region)) == region,
        "landmark and lookout belong to their region");
    g.mark(player, destination);
    check(s.p == start && s.target.kind == RangeGoal::Pin && s.target.region == region
            && rangeDistance(s.target.p, destination) == 0 && !s.arrived && g.wonders == previous,
        "marking a lookout neither moves the pilot nor awards the discovery");

    std::array<RangeKeys, 2> keys { Brake, Brake };
    keys[player] = Follow;
    int awards = 0;
    for (int tick = 0; tick < 1400 && !s.arrived; ++tick) {
        // Approach tired so the energy refill can be observed independently.
        float gap = rangeDistance(s.p, destination);
        if (gap > 14 && gap < 17) g.snakes[player].energy = 20;
        g.step(.1f, keys);
        for (auto event : g.events) {
            if (event.type != RangeEvent::Wonder) continue;
            ++awards;
            check(event.player == player && event.region == region && rangeDistance(s.p, destination) <= 14,
                "credit the correct pilot upon reaching the lookout");
            check(s.energy == 100 && g.dust == dust + 12, "award a full energy refill and twelve stardust");
        }
        check(g.wonders == (previous | (awards ? 1u << region : 0u)), "only flag discovered wonders");
        if (first && !awards) check(rangeDistance(s.p, destination) > 14, "discover on entry to the lookout");
    }
    check(s.arrived && rangeDistance(s.p, destination) <= 3 && awards == int(first),
        "reach a pinned lookout and award it once across players");
    if (!first) check(s.energy < 100, "a repeat visit does not grant a second refill");
    g.step(1, { Brake, Brake });
    check(!happened(g, RangeEvent::Wonder) && g.dust == dust + (first ? 12 : 0),
        "remaining beside a wonder never repeats its reward");
}

void wonders()
{
    // Travel through neighbouring regions, including the wrapped east edge.
    // Remove random pickups and hunters to isolate the shared reward.
    Evercoil g(2);
    g.sparks.clear();
    g.hunters.clear();
    check(!g.wonders, "a new world has no discoveries");
    visitLookout(g, 1, 0, true);
    visitLookout(g, 0, 0, false);
    for (int region : { 7, 3, 1, 9, 10, 5, 2, 6, 8, 4, 11 })
        visitLookout(g, 0, region, true);
    unsigned all = (1u << RegionCount) - 1;
    check(g.visited == all && g.wonders == all && g.dust == 12 * RegionCount,
        "both pilots share all twelve discoveries");

    Journal tmp;
    check(g.save(tmp.dir), "save a completed collection");
    auto solo = Evercoil::load(tmp.dir);
    check(solo && solo->wonders == all && solo->dust == g.dust && solo->save(tmp.dir),
        "a solo session retains the shared collection");
    auto duo = Evercoil::load(tmp.dir, 2);
    check(duo && duo->wonders == all && duo->snakes[1].p == g.snakes[1].p,
        "restore discoveries and the other pilot together");
    duo->step(.1f, { Brake, Brake });
    check(!happened(*duo, RangeEvent::Wonder), "loading beside a discovered wonder cannot earn it again");
}

void updraft()
{
    RangeKeys glide;
    glide.soar = true;
    Evercoil g;
    g.hunters.clear();
    g.step(1, { glide });
    g.step(1, { glide });
    check(g.snakes[0].lift == CruiseHeight, "ordinary flight uses the cruise ceiling");
    g.mark(0, lookoutAt(0));
    RangeKeys follow;
    follow.guide = true;
    for (int i = 0; !g.snakes[0].arrived && i < 60; ++i) g.step(1, { follow });
    g.step(1, { follow });
    check(g.wonders == 1 && g.snakes[0].arrived && std::abs(g.snakes[0].yaw) < .01f,
        "guidance settles facing the wonder");
    g.step(1, { glide });
    check(happened(g, RangeEvent::Updraft) && g.snakes[0].lift > CruiseHeight, "launch at the pad");
    g.step(1, { glide });
    check(!happened(g, RangeEvent::Updraft) && g.snakes[0].lift == SummitHeight, "hold to soar");
    Journal tmp;
    check(g.save(tmp.dir), "save above the clouds");
    auto loaded = Evercoil::load(tmp.dir);
    check(loaded && loaded->snakes[0].lift == SummitHeight, "restore high flight");
    loaded->step(.1f, { Brake });
    check(loaded->snakes[0].lift > CruiseHeight && loaded->snakes[0].lift < SummitHeight,
        "no sudden drop from high flight");
    for (int i = 0; i < 5; ++i) loaded->step(1, { Brake });
    check(loaded->snakes[0].lift == 0, "land after a launch");
    loaded->snakes[0].lift = SummitHeight + 1;
    check(!loaded->save(tmp.dir), "reject excessive altitude");
}

void resume()
{
    Journal tmp;
    Evercoil g;
    g.best[5] = goldTime(5);
    g.chorus = 1u << 5;
    g.rescued[0] = 7;
    g.dust = 20;
    check(g.build(0) && g.bond(0, 5), "prepare a shared town and a solo bond");
    g.startSong(0, 0);
    const auto& s = g.snakes[0];
    for (int j = 0; j < 300 && s.target.index < 4; ++j)
        g.step(.1f, { sprint(s) });
    check(s.target.index == 4 && s.race > 0, "reach the middle of a trail");
    g.setPlayers(2);
    check(!g.snakes[1].race && !g.snakes[1].target.index, "joining a race starts at the first ring");
    g.startSong(1, 1);
    g.step(.2f, { sprint(s), Follow });
    check(g.save(tmp.dir), "checkpoint both pilots in flight");
    auto solo = Evercoil::load(tmp.dir);
    check(solo && solo->buildings == g.buildings && solo->best == g.best && solo->chorus == g.chorus
            && solo->dust == g.dust,
        "recover shared songbook and sanctuary");
    const auto& pilot = solo->snakes[0];
    check(pilot.p == s.p && pilot.spirit == s.spirit && pilot.race == s.race && pilot.recharge == s.recharge
            && pilot.target.index == s.target.index && pilot.target.p == s.target.p,
        "resume airborne race and bond");
    solo->step(1, { });
    check(pilot.race == s.race, "clock paused until the next input");
    check(solo->save(tmp.dir), "resave solo without dropping co-op progress");
    auto both = Evercoil::load(tmp.dir, 2);
    check(both && both->snakes[1].p == g.snakes[1].p && both->snakes[1].target.p == songGate(1, 0),
        "return to the other player's route");
    for (int i = 0; i < 1200 && both->songs() < 3; ++i)
        both->step(.1f, { both->best[0] ? Brake : Follow, Follow });
    check(both->songs() == 3 && both->best[0] > int(100 * s.race) && both->best[1], "finish after loading");

    auto invalid = g;
    invalid.snakes[0].target.index = GateCount;
    check(!invalid.save(tmp.dir), "never overwrite the last checkpoint with a bad gate");
    invalid = g;
    invalid.snakes[0].spirit = 1;
    check(
        !invalid.save(tmp.dir) && Evercoil::load(tmp.dir), "reject an unearned bond without losing the save");
}

void migration()
{
    Journal tmp;
    // Evercoil 10.0's original single-player world, with a town route, a
    // spent pickup and a recovering hunter. The two timer lists ended v1.
    const std::string oldWorld = "1 0 1 42 3 6 87.5\n"
                                 "3 0 0 0 0 0 0 0 0 0 0 0 1 1 0 0\n"
                                 "1800 1935 0 0 76 0 7 0 1.25 2 0 0 1800 1800\n"
                                 "1 0 6.25\n1 2 14\n";
    tmp.write("EVERCOIL 1 " + oldWorld);
    auto legacy = Evercoil::load(tmp.dir);
    check(legacy && legacy->cubs() == 2 && legacy->dust == 42 && legacy->relics == 1 && legacy->level[0] == 1
            && legacy->snakes[0].target.kind == RangeGoal::Town && legacy->sparks[0].respawn == 6.25f
            && legacy->hunters[2].respawn == 14,
        "read version one");
    check(!legacy->wonders && !legacy->buildings && !legacy->songs() && !legacy->chorus
            && legacy->snakes[0].spirit == -1,
        "migration starts unbonded");
    check(legacy->build(1) && legacy->save(tmp.dir), "upgrade the old checkpoint");
    std::ifstream backup(tmp.dir / "evercoil-v1.txt");
    std::string text((std::istreambuf_iterator<char>(backup)), std::istreambuf_iterator<char>());
    check(text == "EVERCOIL 1 " + oldWorld, "preserve v1 before migrating");
    std::ifstream in(tmp.dir / "evercoil.txt");
    std::string magic;
    int version;
    in >> magic >> version;
    auto loaded = Evercoil::load(tmp.dir);
    check(magic == "EVERCOIL" && version == 4 && loaded && loaded->built(1) && loaded->dust == 32,
        "version four preserves the new orchard");

    // Version two adds the project, song and pilot records after the timers.
    Journal v2;
    const std::string wildsong = "EVERCOIL 2 " + oldWorld
        + "2 1\n1975 0 0 0 0 0 0 0 0 0 0 0\n0 2.25 0\n";
    v2.write(wildsong);
    auto previous = Evercoil::load(v2.dir);
    check(previous && !previous->wonders && previous->built(1) && previous->chorus == 1
            && previous->best[0] == 1975 && previous->snakes[0].spirit == 0
            && previous->snakes[0].recharge == 2.25f && previous->dust == 42,
        "read Wildsong without interpreting older fields as discoveries");
    check(!fs::exists(v2.dir / "evercoil-v2.txt"), "loading alone leaves version two untouched");
    previous->wonders = 1;
    check(previous->save(v2.dir), "upgrade version two on the next save");
    std::ifstream archived(v2.dir / "evercoil-v2.txt");
    std::string saved((std::istreambuf_iterator<char>(archived)), std::istreambuf_iterator<char>());
    check(saved == wildsong, "preserve version two byte for byte");
    auto upgraded = Evercoil::load(v2.dir);
    check(upgraded && upgraded->wonders == 1 && upgraded->best == previous->best
            && upgraded->snakes[0].spirit == 0 && upgraded->built(1),
        "round-trip a partial collection with legacy progress");
    upgraded->wonders = 2;
    check(!upgraded->save(v2.dir), "refuse to save a discovery in an unvisited region");
    auto intact = Evercoil::load(v2.dir);
    check(intact && intact->wonders == 1, "invalid discoveries cannot overwrite the checkpoint");

    // Keep the migrated save as a control. Change one field at a time
    // so a failure belongs to the specific validation rule under test.
    std::ifstream profile(tmp.dir / "evercoil.txt");
    std::string prefix, line;
    for (int row = 0; row < 5; ++row) {
        std::getline(profile, line);
        prefix += line + "\n";
    }
    std::string projects, records, pilot;
    std::getline(profile, projects);
    std::getline(profile, records);
    std::getline(profile, pilot);
    check(!projects.empty() && !records.empty() && !pilot.empty(), "full journal extension");
    auto complete = prefix + projects + "\n" + records + "\n" + pilot + "\n";
    // Reconstruct Lumina's exact v3 format with a valid discovery.
    complete.replace(0, 10, "EVERCOIL 3");
    tmp.write(complete + "1\n");
    auto control = Evercoil::load(tmp.dir);
    check(control && control->wonders == 1, "control with a valid visited wonder");
    check(!control->freedDragons() && control->dragonForm[0] == -1 && control->save(tmp.dir),
        "upgrade Lumina without pre-awarding dragon forms");
    std::ifstream v3(tmp.dir / "evercoil-v3.txt");
    std::string original((std::istreambuf_iterator<char>(v3)), std::istreambuf_iterator<char>());
    check(original == complete + "1\n", "preserve the exact Lumina file");
    auto current = Evercoil::load(tmp.dir);
    check(current && current->wonders == 1, "restore Lumina progress after migration");
    for (const auto* invalid : { "", "2", "4096", "-1", "unknown", "1 0", "1junk", "4294967296" }) {
        tmp.write(complete + invalid + "\n");
        check(!Evercoil::load(tmp.dir), "reject missing, malformed, out-of-range or unvisited discoveries");
    }
    prefix.replace(0, 10, "EVERCOIL 3");
    auto reject = [&](const std::string& projectData, const std::string& times, const std::string& player,
                      const char* message) {
        tmp.write(prefix + projectData + "\n" + times + "\n" + player + "\n0\n");
        check(!Evercoil::load(tmp.dir), message);
    };
    reject(projects, records, "", "truncated pilot data");
    reject("64 0", records, pilot, "unknown buildings");
    reject("2 4096", records, pilot, "unknown chorus");
    reject("2 1", records, pilot, "chorus without a bonded guardian");
    reject("32 0", records, pilot, "insufficient rescues for the concert hall");
    reject(projects, "-1" + records.substr(1), pilot, "negative best time");
    reject(projects, records, "3 0 0", "locked guardian");
    reject(projects, records, "12 0 0", "unknown guardian");
    reject(projects, records, "-1 5 0", "excessive recharge time");
    reject(projects, records, "-1 0 8", "course time on a town route");
}
} // namespace

int main()
{
    try {
        crossings();
        skyTrails();
        duo();
        gifts();
        haven();
        wonders();
        updraft();
        resume();
        migration();
    } catch (const std::exception& e) {
        std::cerr << "Wildsong check failed — " << e.what() << '\n';
        return 1;
    }
}
