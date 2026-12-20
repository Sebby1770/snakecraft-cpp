#include "PlanetCode.hpp"
#include "Starcoil.hpp"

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

void check(bool ok, const char* reason)
{
    if (!ok) throw std::runtime_error(reason);
}

void grid()
{
    auto north = Vec3 { 0, 1, 0 };
    check(distance(PlanetCode::normal(120), { 0, 0, -1 }) < .00001f, "prime meridian");
    check(distance(PlanetCode::normal(126), { 1, 0, 0 }) < .00001f, "east meridian");
    check(PlanetCode::normal(-1) == Vec3 { } && PlanetCode::normal(264) == Vec3 { }, "bad cursor position");
    check(PlanetCode::move(0, -1, -1) == 23 && PlanetCode::move(263, 1, 1) == 240, "wrap and clamp");
    check(PlanetCode::move(121, 25, -2) == 74 && PlanetCode::move(121, -49, 2) == 168, "large steps");
    for (int cell = 0; cell < 264; ++cell) {
        auto p = PlanetCode::normal(cell);
        check(std::abs(length(p) - 1) < .00001f, "unit globe position");
        check(PlanetCode::move(cell, -24, 0) == cell, "full turn");
        if (cell >= 24) {
            auto q = PlanetCode::normal(PlanetCode::move(cell, 0, -1));
            check(q.y > p.y && std::abs(dot(p, q) - std::cos(Pi / 12)) < .00001f, "latitude spacing");
        }
        for (int index = 0; index < 3; ++index) {
            PlanetCode course;
            course.best[0] = 21.6f;
            course.best[1] = 14.2f;
            auto old = course;
            bool legal = distance(north, p) * GlobeRadius >= 5;
            for (int j = 0; j < 3; ++j)
                if (index != j && distance(course.site(j), p) * GlobeRadius < 9) legal = false;
            check(course.place(index, cell) == legal, "placement respects both separation constraints");
            if (legal) {
                check(course.site(index) == p, "selected point on sphere");
                check(PlanetCode::parse(course.encode()).value().cells == course.cells,
                    "all legal codes round trip");
            } else
                check(old.cells == course.cells, "illegal move leaves nests alone");
            bool changed = course.cells != old.cells;
            for (int i = 0; i < 2; ++i)
                check(course.best[i] == (changed ? 0.f : old.best[i]), "only a move erases bests");
        }
    }
}

void codes()
{
    PlanetCode course;
    check(course.encode() == "1-AC-JF-SJ", "stable default code");
    check(course.site(-1) == Vec3 { } && course.site(3) == Vec3 { }, "invalid nest index");
    check(!course.place(3, 46) && !course.place(-1, 46) && !course.place(0, 264) && !course.place(0, -1),
        "reject invalid placements");
    check(!course.place(0, 0) && !course.place(0, 128) && !course.place(0, 129), "reject blocked spots");
    check(PlanetCode::parse(" \t1-ac-Jf-sj\n").value().cells == course.cells, "clipboard case and spacing");
    check(PlanetCode::parse("6acjfsj").value().world == 5, "compact format");
    check(PlanetCode::parse("cacjfsj").value().world == 11, "Everdawn compact code");
    check(!PlanetCode::parse(":-AC-JF-SJ"), "punctuation is not a world");
    course.best[0] = 48.f;
    for (int world = 0; world < PlanetCount; ++world) {
        course.world = world;
        auto decoded = PlanetCode::parse(course.encode()).value();
        check(decoded.world == world && decoded.cells == course.cells, "world and route preserved");
        check(decoded.best[0] == 0 && decoded.best[1] == 0, "sharing omits local records");
    }
    for (auto code : { "", " ", "1-AC-JF-S", "0-AC-JF-SJ", "D-AC-JF-SJ", "1-AC-IF-SJ", "1-AC-OF-SJ",
             "1-AC-AC-SJ", "1-AC-BC-SJ", "1-AC-JF-SZ", "1+AC-JF-SJ", "1-ACJF-SJ", "1-AC-JF-SA", "1-AC-JF-SJ!",
             "1-AC-JF-SJ extra",
             "1-AC-\xff"
             "F-SJ" })
        check(!PlanetCode::parse(code), "reject malformed codes");
}

void circuits()
{
    for (int world = 0; world < PlanetCount; ++world) {
        PlanetCode draft;
        draft.world = world;
        if (world) check(draft.place(2, 207), "edit third nest");
        auto imported = PlanetCode::parse(draft.encode()).value();
        for (int players : { 1, 2 }) {
            Starcoil trial(players, imported);
            check(
                trial.circuit() && trial.players == players && trial.world == world, "launch shared course");
            for (int i = 0; i < 3; ++i)
                check(trial.sites[i] == draft.site(i), "import preserves site positions");
            for (int frame = 0; frame < 1800 && trial.state == OrbitState::Playing; ++frame) {
                CoilKeys drive { .fast = true, .guide = true, .coil = true, .pulse = frame % 90 == 0 };
                trial.step(1.f / 30.f, { drive, drive });
            }
            check(trial.state == OrbitState::Cleared && trial.count() == 3 && !trial.boss(),
                "all nests finish trial");
            check(trial.elapsed > 0 && trial.book == StarBook { }, "trial does not grant campaign progress");
            float finish = trial.elapsed;
            trial.step(1, { });
            check(finish == trial.elapsed, "time stops at third capture");
        }
    }
}

void saves()
{
    struct Temp {
        fs::path path =
            fs::temp_directory_path() / ("planet-code-test-" + std::to_string(std::random_device { }()));
        Temp() { check(fs::create_directory(path), "create test directory"); }
        ~Temp()
        {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    } temp;
    const auto& dir = temp.path;
    check(!PlanetCode::load(dir), "no file yet");
    PlanetCode course;
    course.world = 2;
    course.best[0] = 32.29301f;
    course.best[1] = 19.21358f;
    check(course.save(dir), "write first course");
    auto copy = PlanetCode::load(dir).value();
    check(copy.world == course.world && copy.cells == course.cells && copy.best[0] == course.best[0]
            && copy.best[1] == course.best[1],
        "exact local records");
    check(!course.save(dir / "missing"), "write failure");
    for (float t : { -1.f, 1000001.f, std::numeric_limits<float>::infinity(),
             std::numeric_limits<float>::quiet_NaN() }) {
        auto bad = course;
        bad.best[1] = t;
        check(!bad.save(dir), "reject bad time");
    }
    copy.cells[2] = copy.cells[1];
    check(copy.encode().empty() && !copy.save(dir), "reject malformed course");
    check(PlanetCode::load(dir).value().best[0] == course.best[0], "invalid writes preserve local data");
    check(course.place(2, 207) && course.save(dir), "replace course");
    check(PlanetCode::load(dir).value().cells[2] == 207, "replacement persisted");
    auto file = dir / "planet-maker.txt";
    for (auto line : { "PLANET 1 1-AC-JF-SJ", "PLANET 2 1-AC-JF-SJ 0 0", "PLANET 1 1-AA-JF-SJ 1 1",
             "PLANET 1 1-AC-JF-SJ 1e21 1", "PLANET 1 1-AC-JF-SJ 0 -1", "PLANET 1 1-AC-JF-SJ 0 0 junk" }) {
        std::ofstream(file) << line;
        check(!PlanetCode::load(dir), "reject damaged local course");
    }
}
} // namespace

int main()
{
    try {
        grid();
        codes();
        saves();
        circuits();
    } catch (const std::exception& e) {
        std::cerr << "Planet code test failed: " << e.what() << '\n';
        return 1;
    }
}
