#include "Survival.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

// Constant folding and fused operations can round the terrain formula differently
// when the simulation and this test compute the same height.
bool grounded(Vec3 p)
{
    return std::abs(p.y - ground(p.x, p.z)) <= 5e-6f;
}

void island()
{
    for (unsigned seed = 0; seed < 24; ++seed) {
        Survival g(seed), copy(seed);
        check(g.nodes.size() == copy.nodes.size() && g.body.size() == 13, "opening layout");
        check(g.stars == copy.stars && g.starMask == 0 && g.stars[1].x < -15 && g.stars[2].x > 15,
            "seeded star hunt spans the island");
        for (auto p : g.stars) {
            check(grounded(p) && length(p) < Radius, "grounded stars");
            for (auto& n : g.nodes)
                check(std::hypot(n.pos.x - p.x, n.pos.z - p.z) >= n.radius + 1.7f, "clear star landing");
        }
        for (std::size_t i = 0; i < g.nodes.size(); ++i) {
            const Node& n = g.nodes[i];
            check(n.pos == copy.nodes[i].pos && n.kind == copy.nodes[i].kind, "seeded layout");
            check(grounded(n.pos) && length(n.pos) < Radius, "grounded objects");
            for (std::size_t j = 0; j < i; ++j)
                check(distance(n.pos, g.nodes[j].pos) > n.radius + g.nodes[j].radius, "object overlap");
        }
        g.step(3.3f, { .mine = true });
        check(g.health == 100 && g.eaten == 2 && g.body.size() == 15, "safe route and growth");
        check(g.starCount() == 0, "first star follows the opening harvest");
        check(g.wood == 2 && g.ore == 1, "harvest both recipes");
        g.step(.2f, { .brake = true, .craft = true, .build = true });
        check(g.wood == 0 && g.ore == 0 && g.shield && g.protectedByFire(), "crafting spends materials");
        g.step(.2f, { .brake = true, .craft = true, .build = true });
        check(g.fires.size() == 1 && g.wood == 0 && g.ore == 0, "no double spend");
        g.fires.push_back({ g.head(), FireDuration });
        check(g.fireProtectionSeconds() == FireDuration, "use longest protection in overlapping camps");
        g.fires.pop_back();
    }
}

bool triggered(const Survival& g, Event event)
{
    return std::find(g.events.begin(), g.events.end(), event) != g.events.end();
}

void glide()
{
    Survival g(43);
    g.nodes = { { Kind::Rock, { 0, ground(0, 6), 6 }, 1, 1 }, { Kind::Ore, { 0, ground(0, 2), 2 }, .9f, 1 } };
    g.step(.3f, { .jump = true, .glide = true });
    check(g.airborne() && !g.gliding() && triggered(g, Event::Jump), "jump before takeoff");
    g.step(.55f, { .glide = true });
    check(g.gliding() && triggered(g, Event::Glide) && g.speed > 8 && g.stamina < 80, "powered glide");
    Survival released = g, brake = g, tired = g, tree = g;
    released.step(.05f, { });
    released.step(.5f, { .jump = true, .glide = true });
    check(!released.airborne() && !released.gliding(), "release ends glide without a second takeoff");
    brake.step(.6f, { .brake = true, .glide = true });
    check(!brake.airborne() && brake.speed == 0, "brake to land");
    tired.stamina = 2;
    tired.step(.2f, { .glide = true });
    check(tired.stamina == 0 && !tired.gliding(), "exhaustion folds wings");
    tree.nodes[1].kind = Kind::Tree;
    tree.step(.8f, { .glide = true });
    check(tree.health < 100, "trees still block flight");
    g.step(.85f, { .glide = true });
    check(g.gliding() && g.health == 100 && g.head().z < 1 && !triggered(g, Event::Glide),
        "vault rocks and ore without repeating glide cue");
    g.step(1.6f, { .glide = true });
    check(g.gliding() && g.starMask == 1 && g.stamina > 60, "star refills stamina during glide");
    g.step(.35f, { .glide = true });
    check(!g.gliding() && g.airborne(), "refill does not extend flight");
    g.step(.5f, { .glide = true });
    check(!g.airborne(), "holding glide does not repeat jump");

    Survival pack(20);
    pack.step(47.1f, { .brake = true });
    pack.step(.85f, { .jump = true, .glide = true });
    pack.wolves.front().pos = pack.head();
    pack.step(.1f, { .glide = true });
    check(pack.health == 100 && pack.wolves.front().stun > 0, "glide over a charging wolf");
}

void starHunt()
{
    Survival g(12);
    g.step(3.6f, { });
    check(g.starMask == 1 && g.score == 170 && triggered(g, Event::Star), "opening star on foot");
    g.step(.5f, { .brake = true });
    check(g.starCount() == 1 && g.score == 170 && !triggered(g, Event::Star), "each star scores once");

    Survival flight(8);
    // A short route with the last two stars out of order. Nova should
    // reach the fruit beside the path the instant the final star hatches.
    flight.stars[2] = { 0, ground(0, 6), 6 };
    flight.stars[1] = { 0, ground(0, -11), -11 };
    flight.nodes = { { Kind::Apple, { 3, ground(3, -9), -9 }, .52f, 1 } };
    flight.step(2.2f, { .jump = true, .glide = true });
    check(flight.starMask == 5 && !flight.hasCompanion() && flight.score == 200 && flight.eaten == 0,
        "collect stars in any order");
    flight.step(.85f, { .glide = true });
    check(flight.hasCompanion() && flight.starCount() == 3 && triggered(flight, Event::Hatch)
            && flight.gliding() && flight.eaten == 1 && flight.score == 335,
        "hatching Nova attracts apples in flight");
    flight.step(1, { .brake = true });
    flight.nodes = { { Kind::Golden, flight.head() + Vec3 { 3.4f, 0, 0 }, .52f, 1 } };
    flight.step(.1f, { .brake = true });
    check(!flight.airborne() && flight.eaten == 2 && flight.score == 420, "permanent golden apple magnet");
    check(triggered(flight, Event::Gold) && flight.message.find("Nova") != std::string::npos,
        "a nearby golden apple keeps the hatch announcement visible");
}

void mobility()
{
    Survival g(18);
    g.nodes.clear();
    g.step(1, { .turn = .4f, .sprint = true });
    check(g.yaw > 0 && g.head().x > 2 && g.speed > 7 && g.stamina < 90, "right turn and sprint");
    g.step(1, { .brake = true });
    Vec3 at = g.head();
    g.step(2, { .turn = -.2f, .brake = true });
    check(g.head() == at && g.stamina == 100 && g.yaw < .1f, "braking, pivot and regeneration");
    g.step(.44f, { .brake = true, .jump = true });
    check(g.airborne() && g.head().y > at.y + 2 && g.stamina < 100, "jump rises and costs stamina");
    for (std::size_t i = 1; i < g.body.size(); ++i)
        check(distance(g.body[i - 1], g.body[i]) < .75f, "connected spine in flight");
    g.step(2, { .brake = true });
    check(!g.airborne() && g.head() == at, "jump lands");
    g.step(15, { });
    check(g.health < 100 && std::hypot(g.head().x, g.head().z) < Radius, "coast deflects the snake");
}

void impacts()
{
    Survival g(2);
    g.nodes = { { Kind::Rock, { 0, ground(0, 8), 8 }, 1, 1 } };
    Survival vault = g, shield = g;
    g.step(1, { });
    check(g.health < 100 && g.hurt > 0 && std::abs(g.yaw) > .5f, "rock collision deflects and hurts");
    shield.shield = true;
    shield.step(1, { });
    check(shield.health == 100 && !shield.shield, "single use shield");
    vault.step(.34f, { });
    vault.step(1, { .jump = true });
    check(vault.health == 100 && vault.head().z < 7 && !vault.airborne(), "vault over rock");
    vault.step(2, { .brake = true });
    for (auto link : vault.body) {
        if (std::hypot(link.x, link.z - 8) < .5f)
            check(link.y > ground(0, 8) + 1.2f, "tail remains above a vaulted boulder");
    }
    Survival tail(3);
    tail.step(Pi / 2.65f, { .turn = 1, .brake = true });
    tail.step(.9f, { });
    check(tail.health < 100 && tail.hurt > 0, "turning back through the tail costs health");

    Survival apple(2);
    apple.health = 62;
    apple.hunger = 22;
    apple.nodes.front().kind = Kind::Golden;
    apple.step(1.1f, { });
    check(apple.health == 82 && apple.hunger > 65 && apple.score == 85, "golden apple restores vitality");
}

void nights()
{
    Survival g(99);
    g.step(47.1f, { .brake = true });
    check(g.night() && g.wolves.size() == 2, "first hunting pack");
    g.wolves.front().pos = g.head();
    g.step(.1f, { .brake = true });
    check(g.health == 79 && g.hurt > 0, "wolf bite");
    g.hunger = 0;
    g.step(18, { .brake = true });
    check(g.status == Status::Dead && g.health == 0, "starvation ends run");
    float time = g.elapsed;
    g.step(1, { });
    check(g.elapsed == time, "death freezes time");

    Survival camp(30);
    for (int i = 1; i <= 3; ++i) {
        camp.hunger = 100;
        camp.step(40, { .brake = true });
        check(camp.fires.empty(), "old fire burns out");
        camp.hunger = 100;
        camp.wood = FireCost;
        camp.step(8, { .brake = true, .build = true });
        check(camp.protectedByFire() && int(camp.wolves.size()) == i + 1, "nightly escalation");
        camp.wolves.front().pos = camp.head();
        camp.step(27.01f, { .brake = true });
        check(!camp.night() && camp.day() == i + 1 && camp.wolves.empty() && camp.health == 100,
            "survive at a fire and reach dawn");
    }
    check(camp.status == Status::Won && camp.score >= 750, "three-night victory");
    camp.continueEndless();
    check(camp.status == Status::Playing && camp.endless, "endless after victory");
    camp.hunger = 100;
    camp.step(48, { .brake = true });
    check(camp.wolves.size() == 5, "endless fourth night");
}

void persistence()
{
    auto path = fs::temp_directory_path() / ("snakecraft-wild-" + std::to_string(std::random_device { }()));
    Survival g(16);
    g.step(3.3f, { .mine = true });
    g.step(42, { .brake = true, .craft = true });
    g.step(2, { .brake = true, .build = true });
    g.step(.25f, { .jump = true });
    check(g.night() && g.airborne() && g.shield && !g.fires.empty(), "night save setup");
    check(g.save(path), "write survival slot");
    auto loaded = Survival::load(path);
    check(loaded && loaded->body == g.body && loaded->elapsed == g.elapsed && loaded->airborne()
            && loaded->wolves.size() == g.wolves.size()
            && loaded->fires.front().remaining == g.fires.front().remaining && loaded->shield == g.shield
            && loaded->hunger == g.hunger,
        "restore complete run");
    for (int i = 0; i < 100; ++i) {
        Input input { .turn = .13f, .mine = true, .jump = i % 23 == 0 };
        g.step(.1f, input);
        loaded->step(.1f, input);
        check(loaded->body == g.body && loaded->wolves.front().pos == g.wolves.front().pos
                && loaded->nodes.back().pos == g.nodes.back().pos && loaded->health == g.health,
            "restored movement, pack and RNG remain deterministic");
    }
    check(g.save(path), "replace existing slot");
    g.status = Status::Dead;
    check(!g.save(path) && Survival::load(path).has_value(), "dead run cannot overwrite save");
    fs::resize_file(path, fs::file_size(path) / 2);
    check(!Survival::load(path), "truncation rejected");
    std::ofstream(path)
        << "SNAKECRAFT_WILD_1 5 4294967295 0 0\n50 100 100 0 0\n0 0 0 0 0\n0 0 0 0 0 0\n999999999\n";
    check(!Survival::load(path), "oversized body rejected");
    std::ofstream(path)
        << "SNAKECRAFT_WILD_1 5 4294967295 0 0\n50 100 100 0 0\n0 0 0 0 0\n0 0 0 0 0 0\n"
           "3\n0 1 11\n0 1 11.56\n0 1 12.12\n2\n0 0 11\n0 0 12.12\n1\n0 0 -5.1 1\n0\n0\nEND\n";
    loaded = Survival::load(path);
    check(loaded && loaded->health == 50 && loaded->starMask == 0 && !loaded->gliding()
            && distance(loaded->stars[0], loaded->nodes.front().pos) > 2.1f,
        "old saves gain a hunt clear of existing obstacles");

    Survival flight(1);
    flight.nodes.clear();
    flight.step(2.2f, { .jump = true, .glide = true });
    check(flight.gliding() && flight.starCount() == 1 && flight.save(path), "save in flight");
    loaded = Survival::load(path);
    check(loaded && loaded->starMask == flight.starMask && loaded->gliding(), "restore star hunt and glide");
    for (std::size_t i = 0; i < flight.stars.size(); ++i) {
        const auto p = loaded->stars[i];
        check(p.x == flight.stars[i].x && p.z == flight.stars[i].z && grounded(p), "restore star positions");
    }
    for (int i = 0; i < 22; ++i) {
        flight.step(.1f, { .glide = true });
        loaded->step(.1f, { .glide = true });
        check(loaded->body == flight.body && loaded->stamina == flight.stamina
                && loaded->gliding() == flight.gliding(),
            "restore glide timer through landing");
    }
    flight.starMask = 7;
    check(flight.save(path), "save hatched companion");
    loaded = Survival::load(path);
    check(loaded && loaded->hasCompanion(), "Nova persists for the run");
    flight.starMask = 8;
    check(flight.save(path) && !Survival::load(path), "invalid star mask rejected");
    fs::remove(path);
}
} // namespace

int main()
{
    try {
        island();
        mobility();
        glide();
        starHunt();
        impacts();
        nights();
        persistence();
    } catch (const std::exception& e) {
        std::cerr << "Survival tests failed: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
