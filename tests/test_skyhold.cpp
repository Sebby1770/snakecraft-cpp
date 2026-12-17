#include "Skyhold.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;
constexpr Pilot Cruise { .fast = true, .guide = true };
constexpr Pilot Escort { .fast = true, .guide = true, .shoot = true, .shield = true };
constexpr float Step = .05f;

void check(bool passed, const char* message)
{
    if (!passed) throw std::runtime_error(message);
}

bool event(const Skyhold& s, SkyEvent cue)
{
    return std::find(s.events.begin(), s.events.end(), cue) != s.events.end();
}

void flying()
{
    Skyhold s;
    auto spawn = s.head();
    s.step(.5f, { });
    s.step(std::numeric_limits<float>::infinity(), Cruise);
    s.step(-1, Cruise);
    check(!s.started && s.elapsed == 0 && s.head() == spawn, "wait for a valid movement input");
    float angle = s.yaw;
    s.step(.1f, { .right = true, .rise = true, .dash = true, .shield = true });
    check(s.yaw != angle && s.head().y > spawn.y && s.speed > 15, "turn, boost and climb");
    check(event(s, SkyEvent::Shield) && event(s, SkyEvent::Dash), "trigger shields and dash independently");
    s.step(.1f, { .dash = true, .shield = true });
    check(!event(s, SkyEvent::Shield) && !event(s, SkyEvent::Dash), "respect cooldowns");
    for (int i = 0; i < 5; ++i)
        s.step(1, { .brake = true, .rise = true });
    check(s.head().y <= 35 && s.head().y > 34 && s.speed < .1f, "brake while climbing");
    for (int i = 0; i < 24; ++i) {
        s.step(.5f, { .fast = true, .sink = true });
        check(s.head().y >= Skyhold::floor(s.head()) && std::hypot(s.head().x, s.head().z) <= 138.001f,
            "bounded flight over the terrain");
    }
    check(!s.select(-1) && !s.select(10) && !s.select(9), "storm keep stays locked");
    check(!s.select(1, true) && s.select(0, true), "fast travel requires a safe landing");
    check(s.current() == 0 && !s.started && !s.shield && !s.dash, "warp clears temporary actions");
    s.log.clock = 0;
    check(s.night() == 0 && s.dusk() == 0, "daylight");
    s.log.clock = 45;
    check(s.dusk() > .99f, "evening");
    s.log.clock = 90;
    check(s.night() == 1, "nightfall");
    s.log.clock = 179.9f;
    s.step(.3f, { .brake = true });
    check(s.log.clock < 1 && s.night() == 0, "return to daylight");
}

void settlement()
{
    SkyLedger city;
    check(!city.build(0) && !city.build(-1) && !city.build(6),
        "do not spend scarce resources on invalid builds");
    for (int i = 0; i < 6; ++i) {
        auto price = Districts[i];
        city.wood = price.wood * 3;
        city.gems = price.gems * 3 - 1;
        check(city.build(i) && city.levels[i] == 1, "construct district");
        auto before = city;
        check(!city.build(i) && city == before, "insufficient gems preserve stockpile");
        ++city.gems;
        check(city.build(i) && city.levels[i] == 2 && !city.wood && !city.gems,
            "upgrade costs twice the original price");
    }
    city.wood = city.gems = 20;
    check(city.rank() == 12 && !city.build(0), "cap district levels");
    Skyhold boosted(city), basic;
    boosted.step(.2f, { .fast = true, .shield = true });
    basic.step(.2f, { .fast = true, .shield = true });
    check(boosted.speed > basic.speed && boosted.range() > basic.range() && boosted.guard < basic.guard,
        "windmill, observatory, lighthouse");
    check(boosted.select(2), "set battle target");
    for (int i = 0; i < 650 && boosted.state == SkyState::Flying; ++i)
        boosted.step(Step, { .guide = true, .shield = true });
    check(boosted.state == SkyState::Saved && boosted.log.safe(2), "hatchling attacks without pilot fire");

    Skyhold hunt;
    check(hunt.select(0), "select home island");
    hunt.hunting = true;
    check(hunt.destination() == Skyhold::chest(0), "treasure tracking");
    for (int i = 0; i < 300 && hunt.hunting; ++i)
        hunt.step(Step, Cruise);
    check(!hunt.hunting && hunt.log.chests == 1 && hunt.log.gems >= 4, "opening a chest clears tracking");
    auto stock = hunt.log.gems;
    hunt.step(.1f, { .brake = true });
    check(!event(hunt, SkyEvent::Treasure) && hunt.log.gems == stock, "chest cannot be farmed");
    Skyhold supply;
    supply.body.front() = Skyhold::crate(2);
    supply.step(Step, { .brake = true });
    check(supply.log.gems == 2 && event(supply, SkyEvent::Resource) && supply.log.respawn[2] > 0,
        "open gem crate");
    float until = supply.log.respawn[2];
    supply.step(.5f, { .brake = true });
    check(supply.log.gems == 2 && supply.log.respawn[2] < until, "crate locked while regrowing");
    for (int i = 0; i < 46; ++i)
        supply.step(1, { .brake = true });
    check(supply.log.gems == 4, "replenished crate is available again");
}

void hazards()
{
    Skyhold gate;
    for (int i = 0; i < 300 && gate.log.progress[1] < 2; ++i)
        gate.step(Step, Cruise);
    check(gate.ringTime > 0 && gate.log.progress[1] == 2, "consecutive gates");
    bool reset = false;
    for (int i = 0; i < 240; ++i) {
        gate.step(Step, { .brake = true });
        reset |= event(gate, SkyEvent::Restart);
    }
    check(reset && !gate.ringTime && !gate.log.progress[1], "missed gate restarts the timed run");

    Skyhold combat;
    check(combat.select(2), "choose amber quarry first");
    for (int i = 0; i < 1800 && combat.state == SkyState::Flying; ++i)
        combat.step(Step, Cruise);
    check(combat.state == SkyState::Down && !combat.hp && combat.shots.empty(),
        "unguarded snake falls to raiders");
    auto journal = combat.log;
    combat.revive();
    check(combat.hp == combat.maxHp() && combat.log == journal && combat.current() == 0
            && combat.enemies.empty() && combat.state == SkyState::Flying,
        "revive at home without rolling back the journal");
    Skyhold reflect({ }, true);
    reflect.shots.push_back({ reflect.head() + Vec3 { 0, 0, 1 }, { 0, 0, -1 }, 1, 1, true });
    reflect.step(.008f, { .brake = true, .shield = true });
    check(event(reflect, SkyEvent::Reflected) && !reflect.shots.front().hostile
            && reflect.shots.front().damage > 1,
        "shield returns hostile bolts");
}

void campaign(bool reverse)
{
    Skyhold s;
    for (int i = 0; i < 8; ++i) {
        if (reverse) check(s.select(8 - i), "choose a rescue in reverse order");
        int island = s.target;
        check(!s.log.safe(island) && !s.select(9), "cannot skip a rescue");
        for (int n = 0; n < 1500 && s.state == SkyState::Flying; ++n)
            s.step(Step, Escort);
        check(s.state == SkyState::Saved && s.region == island && s.log.safe(island), "complete a rescue");
        check(s.log.residents() == i + 1 && !s.log.progress[island] && s.log.wood >= 6 && s.log.gems >= 3,
            "rescue rewards");
        auto after = s.log;
        s.step(1, Escort);
        check(s.log == after && !s.select(0, true), "pause for the saved resident");
        s.resume();
        if (reverse) {
            for (int k : { 0, 4, 5, 1, 2, 3 })
                s.log.build(k);
            int destination = s.target;
            check(s.select(island, true) && s.current() == island && s.target == destination,
                "warping preserves destination");
        }
    }
    check(s.log.freed == Fleet && s.target == 9 && s.maxHp() > 6, "unlock the keep");
    for (int ending = 0; ending < 2; ++ending) {
        if (ending) check(s.select(0, true) && s.select(9), "revisit the dragon");
        unsigned phases = 0;
        for (int n = 0; n < 1500 && s.state == SkyState::Flying; ++n) {
            s.step(Step, Escort);
            phases |= 1u << s.phase();
        }
        check((phases & 14) == 14 && s.state == SkyState::Choice, "survive all three dragon attacks");
        s.conclude(ending != 0);
        check(s.state == SkyState::Saved && s.log.endings == (ending ? 3u : 1u), "remember both choices");
        s.resume();
        check(s.target == 0 && s.log.safe(9), "return home");
    }
}

void patrol()
{
    Skyhold s({ }, true);
    check(s.region == 0 && !s.select(2) && s.enemies.size() == 2, "patrol stays at home");
    for (int i = 0; i < 5; ++i) {
        check(s.isBoss() == (i == 4), "every fifth wave has a dragon");
        int score = s.score;
        for (int n = 0; n < 1200 && s.state == SkyState::Flying; ++n)
            s.step(Step, { .guide = true, .shoot = true, .shield = true });
        check(s.state == SkyState::Reward && s.score > score && s.log.record == s.score,
            "record a cleared wave");
        s.boon(-1);
        s.boon(3);
        check(s.state == SkyState::Reward, "ignore invalid boons");
        s.boon(i % 3);
        check(
            s.wave == i + 2 && s.state == SkyState::Flying && s.hp == s.maxHp(), "next wave restores health");
    }
    check(
        s.power == 2 && s.armor == 2 && s.haste == 1 && s.enemies.size() > 2, "boons and escalating threat");
    check(!s.log.freed && !s.log.wood && !s.log.gems, "patrol gives no campaign rewards");
    for (int n = 0; n < 1200 && s.state == SkyState::Flying; ++n)
        s.step(Step, { .brake = true });
    check(s.state == SkyState::Over && s.log.record == s.score, "loss keeps high score");
}

void saves()
{
    struct Scratch {
        fs::path path =
            fs::temp_directory_path() / ("skyhold-tests-" + std::to_string(std::random_device { }()));
        Scratch() { check(fs::create_directory(path), "create journal folder"); }
        ~Scratch()
        {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    } tmp;
    SkyLedger log;
    log.clock = 42.12345f;
    log.gems = 32;
    log.wood = 8;
    log.freed = 4;
    log.chests = 37;
    log.respawn[2] = 26.3456f;
    log.levels[1] = 2;
    log.progress[8] = 3;
    log.record = 9876;
    check(!SkyLedger::load(tmp.path) && log.save(tmp.path) && SkyLedger::load(tmp.path) == log,
        "journal roundtrip");
    auto damaged = log;
    damaged.levels[2] = 3;
    check(!damaged.save(tmp.path) && SkyLedger::load(tmp.path) == log,
        "invalid upgrade cannot replace a journal");
    damaged = log;
    damaged.endings = 1;
    check(!damaged.save(tmp.path), "reject a locked ending");
    damaged = log;
    damaged.respawn[1] = std::numeric_limits<float>::infinity();
    check(!damaged.save(tmp.path), "nonfinite respawn");
    damaged = log;
    damaged.progress[8] = Skyhold { }.count(8);
    check(!damaged.save(tmp.path), "reject invalid progress");
    std::ofstream(tmp.path / "skyhold.txt", std::ios::app) << "extra";
    check(!SkyLedger::load(tmp.path), "reject trailing data");
    std::ofstream(tmp.path / "skyhold.txt") << "SKYHOLD 1 0 0 0 0";
    check(!SkyLedger::load(tmp.path), "reject truncated data");
    check(log.save(tmp.path) && SkyLedger::load(tmp.path) == log, "recover from malformed save");
}
}

int main()
{
    try {
        flying();
        settlement();
        hazards();
        campaign(false);
        campaign(true);
        patrol();
        saves();
    } catch (const std::exception& e) {
        std::cerr << "Skyhold tests failed: " << e.what() << '\n';
        return 1;
    }
}
