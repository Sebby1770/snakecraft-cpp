#include "Starcoil.hpp"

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
constexpr float Frame = 1.f / 30;
constexpr CoilKeys Pilot { .fast = true, .guide = true, .coil = true };

void check(bool ok, const char* reason)
{
    if (!ok) throw std::runtime_error(reason);
}

bool fired(const Starcoil& game, OrbitEvent event)
{
    return std::find(game.events.begin(), game.events.end(), event) != game.events.end();
}

void geometry(const StarSnake& s)
{
    check(std::abs(length(s.p) - 1) < 1.e-4f, "head stays on the globe");
    check(std::abs(dot(s.heading, s.p)) < 1.e-4f && std::abs(length(s.heading) - 1) < 1.e-4f,
        "heading remains tangent");
    check(s.body.front() == s.p, "head leads the body");
    for (auto link : s.body)
        check(std::abs(length(link) - 1) < 1.e-4f, "tail stays on the globe");
}

void controls()
{
    Starcoil game;
    const auto start = game.snakes[0].p;
    game.step(1, { });
    game.step(-Frame, { Pilot });
    game.step(std::numeric_limits<float>::infinity(), { Pilot });
    check(!game.started && !game.elapsed && game.snakes[0].p == start, "wait for valid pilot input");
    auto first = game.goal(0);
    game.cycle(0);
    check(first != game.goal(0), "target selection advances");
    game.cycle(0);
    game.cycle(0);
    check(first == game.goal(0), "target selection wraps");
    game.hunters.clear();
    for (int i = 0; i < 650; ++i) {
        game.step(Frame, { CoilKeys { .left = i < 15, .right = i > 545, .fast = true } });
        geometry(game.snakes[0]);
    }
    check(game.snakes[0].p != start && !game.count(), "steer without collecting a nest");
    check(Starcoil({ }, 5).world == 0, "cannot skip to the last planet");
}

void campaign(int players, int sector)
{
    StarBook book;
    check(!book.open(-1) && !book.open(PlanetCount) && book.open(0) && book.open(6),
        "both sectors start independently");
    const int first = sector * SectorSize, finale = first + SectorSize - 1;
    check(!book.open(first + 1) && Starcoil(book, finale).world == first, "sector unlock gate");
    for (int world = first; world <= finale; ++world) {
        check(book.open(world) && book.open(finale) == (world == finale), "guardian unlock order");
        Starcoil game(book, world, players);
        check(game.players == players && game.world == world, "start chosen world");
        if (players == 2) check(game.goal(0) != game.goal(1), "teammates start on separate routes");
        int rescues = 0, locks = 0;
        for (int i = 0; i < 2700 && game.state == OrbitState::Playing; ++i) {
            CoilKeys keys = Pilot;
            keys.pulse = game.boss() ? game.snakes[0].progress >= .5f : (i % 90 == 0);
            game.step(Frame, { keys, keys });
            rescues += std::count(game.events.begin(), game.events.end(), OrbitEvent::Rescue);
            locks += std::count(game.events.begin(), game.events.end(), OrbitEvent::Lock);
            if (i % 15 == 0)
                for (int p = 0; p < players; ++p)
                    geometry(game.snakes[p]);
        }
        check(game.state == OrbitState::Cleared && game.boss(), "complete encounter with flight controls");
        check(locks == 3 && rescues == 3 && game.count() == 3, "exactly one award per site and lock");
        int wins = world - first + 1;
        check(game.book.cubs() == 3 * wins && game.book.cleared() == wins && game.book.cleared(sector) == wins
                && game.book.cleared(1 - sector) == 0,
            "journal tracks the active sector separately");
        check(game.book.dust > book.dust && game.book.friendId == first, "earn dust and keep first companion");
        check(game.snakes[0].body.size() > 54, "rescues grow the snake");
        book = game.book;
        game.step(1, { Pilot, Pilot });
        check(game.book == book && game.events.empty(), "cleared encounter cannot award twice");
    }
    check(Starcoil(book, first + 2).mode == OrbitMode::Remix, "replaying a cleared planet starts a remix");
}

void frontier()
{
    auto sandbox = [](int world, int companion = -1, int players = 1) {
        StarBook b;
        b.friendId = companion;
        Starcoil game(b, world, players, OrbitMode::Remix);
        game.hunters.clear();
        game.sparks.clear();
        return game;
    };
    constexpr CoilKeys brakes { .brake = true };
    constexpr CoilKeys pulse { .brake = true, .pulse = true };
    constexpr CoilKeys boost { .fast = true, .pulse = true };

    // Both snakes travel the same physical distance, covering less of a larger globe.
    auto small = sandbox(0), large = sandbox(6);
    auto arc = [](const Starcoil& g) {
        return std::acos(std::clamp(g.snakes[0].p.y, -1.f, 1.f));
    };
    small.step(.5f, { boost });
    large.step(.5f, { boost });
    check(arc(small) > arc(large) && std::abs(arc(small) * 12 - arc(large) * 18) < .001f,
        "the wider globe needs more time to circumnavigate");
    auto fenn = sandbox(0, 6);
    for (auto* g : { &fenn, &large }) {
        g->snakes[0].powered = true;
        g->step(.5f, { boost });
        check(g->snakes[0].speed > 13, "Sunspoke and Fenn reward carrying a star");
    }

    for (int world : { 0, 7, 11 }) {
        auto marsh = sandbox(world, world ? -1 : 7);
        auto& s = marsh.snakes[0];
        marsh.sparks.push_back({ normalized(s.p + s.heading * .44f) });
        marsh.step(.5f, { brakes });
        check(!s.powered, "distant star is out of reach");
        marsh.step(.5f, { pulse });
        check(s.powered && fired(marsh, OrbitEvent::Collect), "Wick and the glowing marsh draw in stars");
    }

    auto clock = sandbox(8, -1, 2);
    auto start = clock.sites;
    clock.step(.3f, { brakes, brakes });
    auto moved = clock.sites;
    check(moved != start, "clockwork gears drive nests");
    clock.step(.5f, { brakes, pulse });
    check(clock.sites == moved, "the second player's pulse freezes both pilots' targets");
    clock.step(1, { brakes, brakes });
    check(clock.sites != moved, "nests move again after the pulse");
    auto cog = sandbox(0, 8);
    cog.hunters.push_back({ cog.snakes[0].p, cog.snakes[0].heading, 1 });
    cog.step(Frame, { pulse });
    check(cog.hunters.front().stun > 6, "Cog doubles the stun");

    for (int world : { 0, 9, 11 }) {
        auto reef = sandbox(world, world ? -1 : 9);
        reef.step(.5f, { boost });
        check(reef.snakes[0].speed > 17, "Nimbus and cloud currents grant a pulse dash");
    }
    for (int world : { 10, 11 }) {
        auto storm = sandbox(world, -1, 2);
        storm.weather = 4.99f;
        storm.step(Frame, { brakes });
        check(fired(storm, OrbitEvent::Warning), "lightning gives warning");
        storm.weather = 6.99f;
        storm.step(Frame, { brakes });
        check(fired(storm, OrbitEvent::Strike) && storm.snakes[0].hp == 5 && storm.snakes[1].hp == 4,
            "each player must ground the strike separately");
    }
    auto zip = sandbox(0, 10);
    zip.sparks.push_back({ zip.snakes[0].p });
    zip.step(Frame, { pulse });
    check(zip.snakes[0].cooldown < zip.pulseTime() - 1, "Zip recharges pulse on star pickup");

    auto halo = sandbox(0, 11);
    halo.snakes[0].hp = 2;
    for (int i = 0; i < 180 && !halo.count(); ++i)
        halo.step(Frame, { Pilot });
    check(halo.snakes[0].hp == 4, "Halo heals two hearts on rescue");
}

void guardian()
{
    StarBook saved;
    saved.rescued[0] = 7;
    saved.locks[0] = 1;
    Starcoil game(saved);
    check(game.boss() && game.locks == 1 && game.snakes[0].target == 1, "resume a guardian duel");
    game.hunters.clear();
    game.waveTimer = 40;
    for (int i = 0; i < 215; ++i)
        game.step(Frame, { Pilot });
    auto& snake = game.snakes[0];
    check(snake.binding == 1 && !snake.tuned && snake.progress > .6f && game.locks == 1,
        "a loop alone cannot break a guardian lock");
    game.cycle(0);
    check(snake.target == 1, "locked on while coiling");
    auto pulse = Pilot;
    pulse.pulse = true;
    game.step(Frame, { pulse });
    check(snake.tuned && fired(game, OrbitEvent::Shield), "time a pulse to tune the loop");
    for (int i = 0; i < 50 && game.locks == 1; ++i)
        game.step(Frame, { Pilot });
    check(game.locks == 2 && game.book.locks[0] == 2 && snake.target == 2, "next lock and checkpoint");
}

void survival()
{
    constexpr CoilKeys brake { .brake = true };
    auto strike = [&](Starcoil& game, int player) {
        auto& snake = game.snakes[player];
        snake.hp = 1;
        game.meteors.push_back({ snake.p, snake.heading, 1 });
        game.step(Frame, { brake, brake });
        check(fired(game, OrbitEvent::Down) && !snake.hp, "meteor downs the targeted snake");
    };
    Starcoil solo;
    strike(solo, 0);
    check(solo.state == OrbitState::Lost, "solo defeat");
    Starcoil team({ }, 0, 2);
    team.hunters.clear();
    team.sparks.clear();
    strike(team, 0);
    check(team.state == OrbitState::Playing && team.snakes[0].down > 0, "one pilot remains");
    auto& mate = team.snakes[1];
    mate.p = team.snakes[0].p;
    mate.heading = team.snakes[0].heading;
    bool revived = false;
    for (int i = 0; i < 60; ++i) {
        team.step(Frame, { brake, brake });
        revived |= fired(team, OrbitEvent::Revive);
    }
    check(revived && team.snakes[0].hp == team.maxHp() && team.snakes[0].invulnerable > 0,
        "a nearby teammate shortens the revive timer and grants protection");
    Starcoil both({ }, 0, 2);
    strike(both, 0);
    strike(both, 1);
    check(both.state == OrbitState::Lost, "both down ends the run");
}

void arcade()
{
    Starcoil a({ }, 3, 1, OrbitMode::Remix, 200), b({ }, 3, 1, OrbitMode::Remix, 200);
    Starcoil c({ }, 3, 1, OrbitMode::Remix, 201);
    check(a.sites == b.sites && a.sites != c.sites, "seeded remixes are repeatable and distinct");
    StarBook book;
    book.dust = 55;
    book.level = { 2, 3, 1, 2 };
    Starcoil race(book, 0, 2, OrbitMode::Rally);
    check(race.maxHp() == 5 && race.remaining() == 90 && race.hunters.empty(), "level rally field");
    auto first = Pilot;
    first.pulse = true;
    race.step(Frame, { first, Pilot });
    check(fired(race, OrbitEvent::Repel) && race.snakes[1].stun > 0, "rally pulse interrupts a rival");
    for (int i = 0; i < 2800 && race.state == OrbitState::Playing; ++i)
        race.step(Frame, { Pilot, Pilot });
    check(race.state == OrbitState::Time && !race.remaining(), "rally ends after ninety seconds");
    for (const auto& s : race.snakes)
        check(s.loops > 0 && s.score >= 100 * s.loops, "each pilot earns independent loop points");
    book.best = std::max(race.snakes[0].score, race.snakes[1].score);
    check(race.book == book, "only the best rally score carries over");

    book.friendId = 6;
    Starcoil far(book, 11, 2, OrbitMode::Rally);
    for (int j = 0; j < 270 && far.state == OrbitState::Playing; ++j)
        far.step(Frame, { Pilot, Pilot });
    check(far.world == 11 && !far.weather && far.hunters.empty() && far.book == book,
        "the outer sector supports fair weather rallies without story hazards");
    for (const auto& s : far.snakes)
        check(s.loops > 0 && s.speed <= 11, "the larger rally course ignores campaign speed bonuses");
}

void journal()
{
    struct Temp {
        fs::path path =
            fs::temp_directory_path() / ("starcoil-test-" + std::to_string(std::random_device { }()));
        Temp() { check(fs::create_directory(path), "create journal test profile"); }
        ~Temp()
        {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    } temp;
    StarBook book;
    check(!book.upgrade(0) && !book.upgrade(4) && !book.upgrade(-1), "reject unaffordable and invalid items");
    book.dust = 120;
    for (int i = 0; i < 4; ++i) {
        for (int rank = 1; rank <= 3; ++rank) {
            int before = book.dust;
            check(
                book.upgrade(i) && book.level[i] == rank && before - book.dust == 5 * rank, "upgrade price");
        }
        check(!book.upgrade(i), "upgrade cap");
    }
    check(book.dust == 0 && Starcoil(book).maxHp() > Starcoil().maxHp(), "all four upgrades");
    book.locks.fill(3);
    book.rescued.fill(7);
    book.endings = 3;
    book.farEndings = 2;
    book.friendId = 11;
    check(book.cubs() == 36 && book.cleared() == 12 && book.cleared(0) == 6 && book.cleared(1) == 6,
        "both campaigns count toward the journal");
    book.best = 900;
    check(book.save(temp.path) && StarBook::load(temp.path) == book, "full journal round trip");
    auto bad = book;
    bad.level[1] = 4;
    check(!bad.save(temp.path), "reject invalid rank");
    bad = book;
    bad.rescued[3] = 8;
    check(!bad.save(temp.path), "reject invalid nest bits");
    bad = { };
    bad.friendId = 2;
    check(!bad.save(temp.path), "reject unearned companion");
    bad = { };
    bad.endings = 1;
    check(
        !bad.save(temp.path) && StarBook::load(temp.path) == book, "invalid writes preserve valid progress");
    bad = book;
    bad.farEndings = 4;
    check(!bad.save(temp.path), "reject unknown finales");
    bad = { };
    bad.farEndings = 1;
    check(!bad.save(temp.path), "the second ending requires all six worlds");
    bad = { };
    bad.rescued[8] = 1;
    check(!bad.save(temp.path), "reject progress on a locked frontier planet");
    auto path = temp.path / "starcoil.txt";
    std::ofstream(path, std::ios::app) << "junk";
    check(!StarBook::load(temp.path), "reject trailing data");
    std::ofstream(path) << "STARCOIL 1 0";
    check(!StarBook::load(temp.path), "reject truncated journal");
    check(book.save(temp.path) && StarBook::load(temp.path) == book, "replace damaged record");

    std::ofstream(path) << "STARCOIL 1 41 4 302 3 7 7 7 7 7 7 3 3 3 3 3 3 0 1 2 3\n";
    auto original = StarBook::load(temp.path).value();
    check(original.cleared(0) == 6 && original.cleared(1) == 0 && original.cubs() == 18
            && original.endings == 3 && !original.farEndings && original.friendId == 4
            && original.level == std::array<int, 4> { 0, 1, 2, 3 } && original.dust == 41
            && original.best == 302,
        "upgrade a completed version 1 journal without losing crew, workshop or endings");
    original.rescued[6] = 7;
    original.locks[6] = 2;
    check(original.save(temp.path) && StarBook::load(temp.path) == original,
        "migrated profile can checkpoint the second campaign");
    std::ofstream(path) << "STARCOIL 2 41 4 302 3 7 7 7 7 7 7 3 3 3 3 3 3 0 1 2 3\n";
    check(!StarBook::load(temp.path), "reject truncated new format");
}
} // namespace

int main()
{
    try {
        controls();
        for (int sector : { 0, 1 }) {
            campaign(1, sector);
            campaign(2, sector);
        }
        frontier();
        guardian();
        survival();
        arcade();
        journal();
    } catch (const std::exception& e) {
        std::cerr << "Starcoil test failed: " << e.what() << '\n';
        return 1;
    }
}
