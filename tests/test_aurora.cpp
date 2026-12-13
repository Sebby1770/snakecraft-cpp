#include "FlightRecord.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct Scratch {
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-aurora-" + std::to_string(std::random_device { }()));
    Scratch() { check(fs::create_directory(dir), "create scratch directory"); }
    ~Scratch()
    {
        std::error_code error;
        fs::remove_all(dir, error);
    }
};

bool triggered(const Survival& g, Event event)
{
    return std::find(g.events.begin(), g.events.end(), event) != g.events.end();
}

void dash()
{
    Survival g(2);
    g.step(.2f, { .dash = true });
    check(triggered(g, Event::Dash) && g.head().z < 8 && g.dashRemaining > 0, "dash boosts movement");
    float cooldown = g.dashCooldown;
    g.step(.2f, { .dash = true });
    check(!triggered(g, Event::Dash) && g.dashRemaining == 0 && g.dashCooldown < cooldown, "dash lockout");
    g.step(DashDelay, { .brake = true });
    check(g.dashCooldown == 0, "dash recharges");
    g.step(.03f, { .dash = true });
    g.step(.03f, { .brake = true });
    check(!g.dashRemaining && g.dashCooldown > 0, "braking cancels dash but keeps cooldown");

    Survival impact(6);
    impact.nodes = { { Kind::Rock, { 0, ground(0, 8), 8 }, 1, 1 } };
    impact.step(.2f, { .dash = true });
    check(impact.health == 100 && impact.hurt == 0 && impact.dashRemaining == 0 && impact.head().z > 8,
        "dash deflects at a boulder without damage or tunnelling");

    Survival held(1);
    held.step(3.f, { .dash = true });
    check(std::count(held.events.begin(), held.events.end(), Event::Dash) == 1,
        "one dash per key press across simulation steps");
}

void feed(Survival& g, Kind kind = Kind::Apple, float offset = 0)
{
    g.nodes = { { kind, g.head() + Vec3 { offset, 0, 0 }, .52f, 1 } };
    g.step(.01f, { .brake = true });
}

void frenzy(const fs::path& path)
{
    Survival g(11);
    feed(g);
    g.step(6.1f, { .brake = true });
    check(!g.chain && !g.chainTime, "unfinished chain times out");
    for (int i = 0; i < 3; ++i)
        feed(g);
    check(g.chain == 3 && g.chainTime > 5 && !g.frenzy, "chain builds before fourth fruit");
    check(g.save(path), "save chain");
    auto restored = Survival::load(path);
    check(restored && restored->chain == 3 && restored->chainTime == g.chainTime, "restore chain");
    feed(g, Kind::Golden);
    check(
        g.frenzy > 7 && !g.chain && !g.chainTime && triggered(g, Event::Frenzy) && triggered(g, Event::Gold),
        "golden fruit starts frenzy");
    int score = g.score;
    auto coins = g.realm.coins;
    feed(g, Kind::Golden, 5);
    feed(g, Kind::Apple, 4);
    check(g.realm.coins == coins + 12 && g.score == score + 240 && !g.chain, "magnet and double rewards");
    check(g.save(path), "save frenzy");
    restored = Survival::load(path);
    check(restored && restored->frenzy == g.frenzy, "restore active frenzy");
    g.step(8, { .brake = true });
    score = g.score;
    feed(g, Kind::Apple, 4);
    check(!g.frenzy && g.score == score, "magnet expires");
    feed(g);
    check(g.score == score + 35 && g.chain == 1, "normal scoring resumes");
}

void saves(const fs::path& path)
{
    Survival g(1770);
    g.step(5.5f, { .mine = true });
    check(g.service(0) && g.evolve(Form::Glacier) && g.upgrade(Upgrade::Pulse), "first quest");
    g.step(.07f, { .dash = true });
    check(g.dashRemaining && g.save(path), "save during dash");
    auto loaded = Survival::load(path);
    check(loaded && loaded->dashRemaining == g.dashRemaining && loaded->dashCooldown == g.dashCooldown,
        "restore dash and cooldown");
    loaded->step(.15f, { });
    g.step(.15f, { });
    check(loaded->body == g.body && loaded->dashRemaining == g.dashRemaining, "resume dash consistently");

    // Version 3 ended immediately after the kingdom section.
    std::ifstream file(path);
    std::string data { std::istreambuf_iterator<char>(file), { } };
    file.close();
    check(data.starts_with("SNAKECRAFT_WILD_4 ") && data.ends_with("\nEND\n"), "Aurora save format");
    data.erase(data.rfind('\n', data.size() - 6) + 1);
    for (const auto* row :
        { ".6 1 0 0 0", ".3 .1 0 0 0", "0 0 4 2 0", "0 0 0 4 0", "0 0 2 4 6", "0 0 0 0 9" }) {
        std::ofstream(path) << data << row << "\nEND\n";
        check(!Survival::load(path), "invalid dash, chain or frenzy state rejected");
    }
    data.replace(0, std::string("SNAKECRAFT_WILD_4").size(), "SNAKECRAFT_WILD_3");
    std::ofstream(path) << data << "END\n";
    loaded = Survival::load(path);
    check(loaded && loaded->realm.form == Form::Glacier && loaded->realm.rank(Upgrade::Pulse) == 1
            && loaded->realm.quests == 1 && loaded->realm.coins == g.realm.coins && !loaded->dashCooldown
            && !loaded->dashRemaining && !loaded->chain && !loaded->chainTime && !loaded->frenzy,
        "Kingdoms runs preserve progress and start with fresh timers");
}

void ghosts(const fs::path& dir)
{
    FlightRecord rec;
    check(!FlightRecord::load(dir, 0).seconds && rec.position(1) == Vec3 { }, "no record yet");
    for (int i = 0; i < 10; ++i) {
        rec.sample({ float(i), 1, 0 }, { float(i + 1), 1, 0 }, float(i + 1));
        rec.splits.push_back(rec.seconds);
    }
    check(std::abs(rec.position(5.25f).x - 5.25f) < .00001f && rec.position(-1) == rec.samples.front()
            && rec.position(100) == rec.samples.back(),
        "ghost interpolates between samples and clamps to ends");
    check(rec.save(dir, 0), "write personal best");
    auto loaded = FlightRecord::load(dir, 0);
    check(loaded.seconds == rec.seconds && loaded.samples == rec.samples && loaded.splits == rec.splits,
        "record and splits round trip");
    check(!FlightRecord::load(dir, 1).seconds, "course records are independent");
    auto path = fs::directory_iterator(dir)->path();
    std::ifstream file(path);
    std::string original { std::istreambuf_iterator<char>(file), { } };
    file.close();
    fs::resize_file(path, original.size() / 2);
    check(!FlightRecord::load(dir, 0).seconds, "truncated ghost rejected");
    auto reject = [&](const std::string& old, const std::string& replacement, const char* reason) {
        auto data = original;
        auto at = data.find(old);
        check(at != std::string::npos, "expected ghost format");
        data.replace(at, old.size(), replacement);
        std::ofstream(path) << data;
        check(!FlightRecord::load(dir, 0).seconds, reason);
    };
    reject("SKYRUSH_1 0", "SKYRUSH_1 1", "wrong course rejected");
    reject("10 10 151", "10 10 9999999", "invalid sample count rejected");
    reject("10 10 151", "10 100000 151", "invalid split count rejected");
    reject("1 2 3 4", "1 2 3 2", "descending splits rejected");
    reject("8 9 10", "8 9 9.5", "incomplete final split rejected");
    reject("\n0 1 0\n", "\n100 1 0\n", "off-island sample rejected");
    std::ofstream(path) << "SKYRUSH_1 0 0.01 1 1\n0.01\n0 1 0\n";
    check(!FlightRecord::load(dir, 0).seconds, "short course cannot claim a personal best");
    check(rec.save(dir, 0), "replace damaged record");
    std::ofstream(path, std::ios::app) << "unexpected";
    check(!FlightRecord::load(dir, 0).seconds, "trailing data rejected");
}
} // namespace

int main()
{
    try {
        Scratch scratch;
        ghosts(scratch.dir);
        dash();
        auto path = scratch.dir / "survival.txt";
        frenzy(path);
        saves(path);
    } catch (const std::exception& error) {
        std::cerr << "Aurora tests failed: " << error.what() << '\n';
        return 1;
    }
}
