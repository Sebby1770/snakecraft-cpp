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

void check(bool ok, const char* why)
{
    if (!ok) throw std::runtime_error(why);
}

bool triggered(const Survival& game, Event cue)
{
    return std::find(game.events.begin(), game.events.end(), cue) != game.events.end();
}

void wolfPulse()
{
    Survival g(77);
    g.step(47.1f, { .brake = true });
    check(g.wolves.size() == 2, "night pack spawned");
    g.wolves.front().pos = g.head();
    g.step(.02f, { .brake = true, .pulse = true });
    check(
        g.health == 100 && g.wolves.size() == 1 && triggered(g, Event::Pulse) && triggered(g, Event::Defeat),
        "a pulse defeats a wolf before its bite");
    g.wolves.front().pos = g.head();
    g.step(.02f, { .brake = true, .pulse = true });
    check(g.health == 79 && g.wolves.size() == 1 && !triggered(g, Event::Pulse),
        "pulse has a cooldown and does not grant invincibility");
}

void opening()
{
    for (unsigned seed = 0; seed < 20; ++seed) {
        Survival g(seed);
        check(g.realm.enemies.size() == 8, "starting patrols");
        for (auto& city : Towns) {
            for (auto& n : g.nodes)
                check(std::hypot(city.x - n.pos.x, city.z - n.pos.z) >= TownRadius + n.radius + 1,
                    "open settlement");
        }
        for (auto& e : g.realm.enemies)
            check(townAt(e.pos) < 0, "no enemies in town");
        g.step(5.5f, { .mine = true });
        check(g.realm.visited == 1 && townAt(g.head()) == 0 && triggered(g, Event::Visit),
            "first town on opening route");
        check(g.realm.coins == 12 && g.realm.xp == 39 && g.wood >= 2, "fruit, star and settlement rewards");
        check(g.service(0) && !g.service(0) && g.realm.quests == 1 && g.evolve(Form::Ember),
            "first quest unlocks evolution");
        check(!g.evolve(Form::Glacier) && g.upgrade(Upgrade::Pulse) && g.realm.coins == 18,
            "exclusive form and upgrade cost");
        g.step(3.1f, { });
        check(g.health == 100 && std::abs(g.yaw) > .3f, "palace collision redirects without damage");
    }
}

void marketTrades()
{
    Survival g(31);
    check(!g.service(0) && !g.service(1), "market services are local to towns");
    g.step(5.6f, { .mine = true });
    const int coins = g.realm.coins;
    check(g.service(3) && !g.service(3) && g.realm.coins == coins + 3 && g.wood == 0,
        "Crownspire buys wood in pairs");
    g.body.front() = Towns[1].at();
    g.step(.02f, { .brake = true });
    check(g.service(3) && g.wood == 2 && g.realm.coins == coins + 3 + 4 - 5, "buy wood in Petalwick");
    g.eaten = 5;
    check(!g.service(0), "the harvest feast needs six apples");
    g.eaten = 6;
    check(g.service(0) && !g.service(0) && g.eaten == 6 && g.realm.quests == 2,
        "Petalwick rewards the harvest once and preserves the apple count");
    g.body.front() = Towns[2].at();
    g.step(.02f, { .brake = true });
    const int balance = g.realm.coins;
    g.ore = 1; // Start one short regardless of ore gathered on the opening path.
    check(!g.service(0) && g.service(3) && g.ore == 2 && g.realm.coins == balance - 4, "buy missing ore");
    check(g.service(0) && g.ore == 0 && !g.service(0) && g.realm.quests == 6,
        "the Frostcoil beacon consumes two ore once");
    g.health = 76;
    check(g.service(2) && g.health == 100 && !g.service(2), "healing caps at full health");
    g.realm.coins = 0;
    check(!g.service(3) && g.ore == 0, "failed trades leave stock unchanged");
}

void sanctuary()
{
    Survival g(31);
    g.step(5.6f, { .mine = true });
    g.step(42, { .brake = true });
    check(g.night() && !g.wolves.empty() && g.fires.empty(), "night in a village without a fire");
    check(g.service(1) && g.service(1) && !g.service(1), "buy food only while hungry");
    int coins = g.realm.coins, xp = g.realm.xp;
    g.step(27.5f, { .brake = true });
    check(g.day() == 2 && g.health == 100 && g.realm.coins == coins + 8 && g.realm.xp == xp + 20,
        "town keeps the pack out and dawn pays once");
    check(g.realm.enemies.size() == 10, "dawn increases patrols");
}

void battle()
{
    Survival g(5);
    g.nodes.clear();
    g.realm.enemies.clear();
    Enemy beetle;
    beetle.pos = { 0, ground(0, 6), 6 };
    beetle.hp = enemyHealth(beetle.kind);
    g.realm.enemies.push_back(beetle);
    g.step(.15f, { });
    check(triggered(g, Event::Warning) && g.realm.enemies[0].windup > 0 && g.health == 100,
        "windup before charge");
    auto hit = g;
    hit.step(1, { });
    check(hit.health == 83, "beetle charge connects");
    g.realm.form = Form::Glacier;
    g.step(.02f, { .pulse = true });
    check(g.realm.enemies[0].stun > 1 && g.realm.enemies[0].hp == 1 && g.realm.enemies[0].windup == 0,
        "glacier interrupts charge");
    g.realm.form = Form::Ember;
    g.realm.cooldown = 0;
    g.step(.02f, { .pulse = true });
    check(g.realm.enemies.empty() && g.realm.victories == 1 && g.realm.xp == 18 && g.realm.coins == 6,
        "victory rewards");

    Survival guard(1);
    guard.realm.coins = 100;
    for (int i = 0; i < 3; ++i)
        check(guard.upgrade(Upgrade::Scales), "scales purchase");
    check(!guard.upgrade(Upgrade::Scales) && guard.realm.coins == 64, "upgrade cap");
    guard.realm.enemies = { { EnemyKind::Viper, guard.head(), 0, 0, 0, 0, 0, 3 } };
    guard.step(.1f, { });
    check(guard.health < 100 && guard.health > 90, "scales soften a viper bite");
    Survival wind(2);
    wind.nodes.clear();
    wind.realm.enemies.clear();
    wind.realm.xp = 60;
    wind.realm.coins = 36;
    check(wind.evolve(Form::Tempest), "tempest evolution");
    for (int i = 0; i < 3; ++i)
        check(wind.upgrade(Upgrade::Lungs), "lungs purchase");
    wind.step(4.9f, { .jump = true, .glide = true });
    check(wind.gliding() && wind.stamina > 25, "tempest flight and stamina savings");
}

// Steer toward each town and then the moving king, correcting the course
// ten times per second to tolerate small differences in floating-point math.
void bossRoute()
{
    Survival g(1770);
    const Realm& r = g.realm;
    std::size_t visits = 0;
    int summons = 0;
    for (int tick = 0; tick < 600 && g.status == Status::Playing && !r.kingDefeated; ++tick) {
        if (townAt(g.head()) == 0 && !(r.quests & 1u)) {
            check(g.service(0) && g.evolve(Form::Ember), "repair Crownspire gates and evolve");
        }
        if (r.form == Form::Ember && r.rank(Upgrade::Pulse) < MaxRank && r.coins >= r.price(Upgrade::Pulse))
            check(g.upgrade(Upgrade::Pulse), "spend earned coins on pulse range");

        Vec3 goal;
        if (visits < Towns.size())
            goal = Towns[visits].at();
        else {
            const auto king = std::find_if(
                r.enemies.begin(), r.enemies.end(), [](const Enemy& e) { return e.kind == EnemyKind::King; });
            check(king != r.enemies.end(), "pursue the summoned king");
            goal = king->pos;
        }
        const auto delta = goal - g.head();
        const float range = std::hypot(delta.x, delta.z);
        const float turn = std::remainder(std::atan2(delta.x, -delta.z) - g.yaw, 2 * Pi);
        Input input;
        if (r.visited && std::abs(turn) > .12f) input.turn = turn > 0 ? 1.f : -1.f;
        input.mine = true;
        input.craft = g.ore >= ShieldCost && !g.shield;
        input.jump = r.visited && !g.airborne() && g.stamina > 40 && range > 20 && std::abs(turn) < .4f;
        input.glide = range > 12;
        input.brake = r.visited == 7 && range < r.reach() - 1;
        input.pulse = r.cooldown <= 0 && std::any_of(r.enemies.begin(), r.enemies.end(), [&](const Enemy& e) {
            return distance(g.head(), e.pos) < r.reach() - .2f;
        });
        g.step(.1f, input);
        visits += std::count(g.events.begin(), g.events.end(), Event::Visit);
        summons += std::count(g.events.begin(), g.events.end(), Event::Boss);
    }
    check(visits == Towns.size() && r.visited == 7 && summons == 1, "visit three towns and summon one king");
    check((r.quests & 1u) && r.form == Form::Ember && r.rank(Upgrade::Pulse) == MaxRank,
        "earn Ember and all three pulse upgrades on the route");
    check(g.status == Status::Playing && r.kingDefeated && triggered(g, Event::Defeat),
        "defeat the king before the first dawn");
    check(r.xp >= AscendXP && g.evolve(Form::Ember) && r.ascended, "ascend using earned experience");
}

void crown()
{
    namespace fs = std::filesystem;
    const auto file =
        fs::temp_directory_path() / ("snakecraft-realm-" + std::to_string(std::random_device { }()));
    Survival g(100);
    g.step(5.6f, { .mine = true });
    check(g.service(0) && g.evolve(Form::Ember) && g.upgrade(Upgrade::Pulse), "town services");
    for (int i : { 1, 2 }) {
        g.body.front() = Towns[i].at();
        g.step(.02f, { .brake = true });
    }
    check(g.realm.visited == 7 && triggered(g, Event::Boss) && g.realm.enemies.back().kind == EnemyKind::King,
        "all three visits summon King Cobra");
    g.realm.xp = AscendXP;
    check(g.evolve(Form::Ember) && !g.evolve(Form::Ember) && g.realm.power() == 3, "ascend once");
    g.step(.05f, { .brake = true, .pulse = true });
    check(g.save(file), "save royal hunt");
    auto copy = Survival::load(file);
    check(copy && copy->realm.wave == g.realm.wave && copy->realm.origin == g.realm.origin
            && copy->realm.ascended && copy->realm.quests == 1 && copy->realm.ranks == g.realm.ranks
            && copy->realm.enemies.size() == g.realm.enemies.size(),
        "restore hunt");
    for (int i = 0; i < 30; ++i) {
        g.step(.1f, { .brake = true });
        copy->step(.1f, { .brake = true });
        check(copy->realm.enemies.back().pos == g.realm.enemies.back().pos && g.health == 100,
            "deterministic patrol and town safety");
    }
    g.body.front() = g.realm.enemies.back().pos;
    g.step(.02f, { .pulse = true });
    check(!g.realm.kingDefeated && g.realm.enemies.back().hp == 9, "king withstands the first pulse");
    for (int i = 0; i < 3; ++i) {
        g.realm.cooldown = 0;
        g.step(.02f, { .pulse = true });
    }
    check(g.realm.kingDefeated && g.realm.victories >= 1 && g.save(file), "defeat King Cobra");
    copy = Survival::load(file);
    check(copy && copy->realm.kingDefeated, "king remains defeated");
    g.realm.ranks[0] = MaxRank + 1;
    check(g.save(file) && !Survival::load(file), "invalid rank rejected");
    g.realm.ranks[0] = 0;
    g.realm.enemies.front().hp = 300;
    check(g.save(file) && !Survival::load(file), "invalid enemy rejected");

    // A Starfall run has fruit and star progress, but no realm section.
    // Its tree lies exactly where Crownspire's plaza now stands.
    std::ofstream(file) << "SNAKECRAFT_WILD_2 10 123456 7 0\n85 70 95 0 0\n2 0 0 135 1\n0 0 0 0 0 0\n"
                           "3\n0 1 11\n0 1 11.56\n0 1 12.12\n2\n0 0 11\n0 0 12.12\n1\n0 0 -20 1\n0\n0\n"
                           "1 0\n0 -5.1\n-20 10\n23 -14\nEND\n";
    copy = Survival::load(file);
    check(copy && copy->starMask == 1 && copy->realm.coins == 6 && copy->realm.xp == 18 && copy->wood == 2
            && copy->nodes.size() == 1 && townAt(copy->nodes.front().pos) < 0
            && copy->realm.enemies.size() == 8,
        "migrate Starfall progress and relocate village obstacles");
    fs::remove(file);
}
} // namespace
int main()
{
    try {
        opening();
        marketTrades();
        sanctuary();
        battle();
        wolfPulse();
        bossRoute();
        crown();
    } catch (const std::exception& error) {
        std::cerr << "Kingdom tests failed: " << error.what() << '\n';
        return 1;
    }
}
