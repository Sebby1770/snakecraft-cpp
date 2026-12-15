#include "Whalesong.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* why)
{
    if (!condition) throw std::runtime_error(why);
}

std::string dialogue(Whalesong& s, Scene start, Scene finish)
{
    std::string text;
    for (int page = 0; page < 32 && s.scene == start; ++page) {
        auto line = s.speech();
        check(*line.speaker && *line.first, "every dialogue page has a speaker and a line");
        text += line.first;
        text += line.second;
        s.turnPage();
    }
    check(!text.empty() && s.scene == finish, "dialogue advances to the next scene");
    return text;
}

void listen(Whalesong& s)
{
    check(s.scene == Scene::Listen && !s.strike(0), "cannot enter notes during playback");
    std::string heard;
    for (int tick = 0; tick < 600 && s.scene == Scene::Listen; ++tick) {
        int note = s.listen(1.f / 60);
        if (note < 0) continue;
        check(note < 4 && note == s.lit && s.flash > 0, "each tone lights its matching control");
        heard.push_back(char('1' + note));
    }
    check(s.scene == Scene::Echo && heard == s.melody() && !heard.empty(), "play the complete melody once");
}

void answer(Whalesong& s, bool retry)
{
    listen(s);
    auto tune = s.melody();
    check(!s.strike(-1) && !s.strike(4) && !s.missed && !s.played, "invalid keys are ignored");
    if (retry) {
        check(s.strike(tune[0] - '1'), "first note correct");
        check(!s.strike((tune[1] - '1' + 1) % 4) && s.played == 1 && s.hint && s.error > 0,
            "a wrong note offers a hint without discarding the correct prefix");
        s.replay();
        check(!s.played && !s.listening && !s.error && s.missed == 1,
            "replay resets playback but keeps mistakes");
        listen(s);
    }
    for (char note : tune)
        check(s.strike(note - '1'), "correct note accepted");
    check(s.scene == Scene::Reply && !s.strike(0) && s.missed == int(retry), "puzzle ends after last note");
}

struct Ending {
    Vec3 target;
    std::string_view melody;
    std::string reply;
};

Ending chapter(int index, bool high, bool fast)
{
    Survival g(42);
    Whalesong s;
    s.begin(g, index, high);
    auto launch = g.head();
    check(s.chapter == index && s.goal == 1 && s.path.size() > 1, "nonempty route");
    check(g.realm.enemies.empty() && g.wolves.empty() && g.airborne() == s.flying(), "safe launch");
    s.step(g, 1, { .sprint = true }, true);
    dialogue(s, Scene::Intro, Scene::Journey);
    s.step(g, 1, { }, false);
    s.step(g, std::numeric_limits<float>::infinity(), { }, true);
    check(g.head() == launch && !s.elapsed && !s.started, "travel starts only with a valid control");
    auto first = s.destination();

    // Hold the E steering assist. Tap K in range, and jump over the approaching
    // shockwave on the fast route. The slow route deliberately takes the hit.
    int hits = 0, jumps = 0;
    for (int frame = 0; frame < 2400 && s.scene == Scene::Journey; ++frame) {
        const int goal = s.goal;
        float gap = s.range(g.head());
        float toWave = gap - s.waveRadius();
        Input input;
        input.sprint = fast;
        input.glide = fast && s.flying();
        input.jump = fast && index == 3 && toWave < 3 && toWave > .5f && !g.airborne();
        input.pulse = s.challenge() && !s.cooldown && gap < 4.25f;
        input.dash = fast && index == 1 && !g.dashCooldown && gap > 6.7f;
        s.step(g, .02f, input, true);
        check(s.goal == goal || s.goal == goal + 1, "targets collected in order");
        check(
            std::count(g.events.begin(), g.events.end(), Event::Star) == s.goal - goal, "one cue per target");
        if (s.challenge() && s.goal != goal) check(s.pulse > 0, "pulse required to release a trapped note");
        if (s.flying()) check(g.airborne(), "flight continues over towns");
        hits += std::count(g.events.begin(), g.events.end(), Event::Hit);
        jumps += std::count(g.events.begin(), g.events.end(), Event::Jump);
    }
    check(s.scene == Scene::Listen && s.goal == int(s.path.size()),
        "all targets reachable with steering assist");
    if (index == 3) check(fast ? jumps > 0 && !hits : hits > 0, "jumping clears the wave, stagger wears off");
    check(g.health == 100 && g.hunger == 100 && !g.starMask && g.phase() == s.info().hour,
        "Survival stays paused");
    auto end = g.head();
    s.step(g, 1, { .dash = true }, true);
    check(g.head() == end && g.events.empty(), "travel stops during the song");
    answer(s, !fast);
    auto reply = dialogue(s, Scene::Reply, index == 3 ? Scene::Choice : Scene::Finale);
    auto notes = s.melody();
    s.begin(g, index, high);
    check(s.scene == Scene::Intro && !s.started && !s.missed && !s.hint && !s.played && !s.cooldown
            && g.head() == launch,
        "chapter retry starts fresh");
    return { first, notes, reply };
}

void frozenBell()
{
    Survival g(1770);
    Whalesong s;
    s.begin(g, 2, false);
    dialogue(s, Scene::Intro, Scene::Journey);
    s.step(g, .08f, { .pulse = true }, true);
    auto origin = s.origin;
    s.step(g, .08f, { .pulse = true }, true);
    check(s.origin == origin && s.cooldown > 0, "pulse respects cooldown");
    for (int i = 0; i < 100; ++i)
        s.step(g, .05f, { }, true);
    check(s.goal == 1 && !g.speed && s.range(g.head()) < 5, "assist waits for a pulse at the frozen bell");
    s.step(g, .05f, { .pulse = true }, true);
    check(s.goal == 2, "pulse in range releases the bell");
}

struct Scratch {
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-whalesong-" + std::to_string(std::random_device { }()));
    Scratch() { check(fs::create_directory(dir), "create temporary folder"); }
    ~Scratch()
    {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

void progress()
{
    Scratch tmp;
    auto path = tmp.dir / "whalesong.txt";
    auto fresh = [&] {
        auto book = Songbook::load(tmp.dir);
        check(!book.unlocked && !book.perfect && !book.endings && !book.highRoute && book.companion,
            "missing or invalid checkpoint resets safely");
    };
    fresh();
    Songbook saved { 4, 31, 3, true, false, 23 };
    check(saved.save(tmp.dir), "write checkpoint");
    auto loaded = Songbook::load(tmp.dir);
    check(loaded.unlocked == 4 && loaded.perfect == 31 && loaded.endings == 3 && loaded.highRoute
            && !loaded.companion && loaded.letters == 23,
        "restore both endings, route, stars and companion");
    for (auto row : { "WHALESONG_1 4 31 3 1 0 32", "WHALESONG_2 4 31 3 1 0 0", "WHALESONG_1 4 31 3",
             "WHALESONG_1 -1 0 0 0 1 0", "WHALESONG_1 5 0 0 1 0 0", "WHALESONG_1 4 32 1 1 1 0",
             "WHALESONG_1 4 31 4 1 1 0", "WHALESONG_1 2 1 1 0 1 0", "WHALESONG_1 4 15 3 1 0 0 trailing" }) {
        std::ofstream(path) << row << '\n';
        fresh();
    }
    check(saved.save(tmp.dir) && Songbook::load(tmp.dir).endings == 3, "replace damaged checkpoint");
    check(!saved.save(tmp.dir / "missing"), "unwritable checkpoint reported");
}
} // namespace

int main()
{
    try {
        progress();
        frozenBell();
        for (bool fast : { false, true }) {
            for (int index = 0; index < 4; ++index)
                chapter(index, false, fast);
            auto low = chapter(4, false, fast);
            auto high = chapter(4, true, fast);
            check(low.target != high.target && low.melody != high.melody && low.reply != high.reply,
                "choice changes flight path, melody and ending");
        }
    } catch (const std::exception& error) {
        std::cerr << "Whalesong tests failed: " << error.what() << '\n';
        return 1;
    }
}
