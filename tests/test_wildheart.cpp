#include "Wildheart.hpp"

#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

using namespace snakecraft::wild;
namespace {
using enum WildRecipe;
void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}
struct Profile {
    std::filesystem::path dir
        = std::filesystem::temp_directory_path() / ("wildheart-" + std::to_string(std::random_device { }()));
    Profile() { check(std::filesystem::create_directory(dir), "create temporary profile"); }
    ~Profile()
    {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
};
void world()
{
    std::bitset<FrontierNames.size()> biomes;
    std::array<int, 6> sites { };
    for (int id = 0; id < DistrictCount; ++id) {
        auto p = districtCenter(id);
        int biome = frontierBiome(p);
        check(districtAt(p) == id && biome >= 0 && biome < int(FrontierNames.size()), "valid world district");
        check(!frontierWater(p) && std::isfinite(frontierHeight(p.x, p.z)), "dry district center");
        check(frontierWater(p + Vec3 { 0, 0, -42 }), "spring north of every settlement");
        check(frontierBiome(p + Vec3 { FrontierWidth, 0, -FrontierDepth }) == biome, "wrapped biome lookup");
        biomes.set(biome);
        sites.at(districtSite(id) + 2)++;
    }
    check(biomes.all() && sites[1] > 0 && *std::min_element(sites.begin() + 2, sites.end()) > 0,
        "all biomes and shrine types");
    check(frontierDistance({ 1, 0, 2 }, { FrontierWidth - 2, 0, FrontierDepth - 2 }) == 5,
        "shortest path across both seams");
    for (auto p : { Vec3 { 1, 0, 1 }, Vec3 { FrontierWidth - 1, 0, 1 }, Vec3 { 1, 0, FrontierDepth - 1 } }) {
        auto a = forageAround(p, 91);
        auto b = forageAround(p + Vec3 { FrontierWidth, 0, FrontierDepth }, 91);
        check(!a.empty() && a.size() == b.size(), "resource coverage on both sides of a seam");
        for (auto& f : a) {
            auto found
                = std::find_if(b.begin(), b.end(), [&](const auto& other) { return other.id == f.id; });
            check(found != b.end() && found->item == f.item && found->p == f.p,
                "resources keep their identity through seams");
        }
    }
    auto edge = frontierWrap({ -.001f, 0, -.001f });
    check(edge.x < FrontierWidth && edge.z < FrontierDepth, "sub-centimetre wrap stays saveable");
    Wildheart g;
    auto& s = g.snakes[0];
    s.p = frontierSurface({ 655, 0, 4 }, .55f);
    g.mark(0, { 655, 0, -20 });
    WildKeys keys;
    keys.guide = true;
    for (int n = 0; n < 70; ++n)
        g.step(.05f, { keys, { } });
    check(frontierDistance(s.p, s.marker) < 2 && s.p.z > FrontierDepth - 26,
        "guide reaches a marker through the seam");
    for (size_t j = 1; j < s.body.size(); ++j)
        check(distance(s.body[j - 1], s.body[j]) < 2, "no stretched tail across seam");
}

// Start with an empty bag. Drive the same steering, inventory and combat
// commands as a player and let the changing story goal choose the route.
void campaign()
{
    Wildheart g;
    auto& s = g.snakes[0];
    auto initial = s.body.size();
    g.step(1, { });
    check(
        !g.started && g.age == 0 && !g.craft(0, Fire), "time waits for movement and materials are required");
    WildKeys steer;
    steer.guide = true;
    g.step(std::numeric_limits<float>::infinity(), { steer, { } });
    check(!g.age, "invalid step ignored");
    for (int n = 0; n < 220 && !g.recipe(0, Fire).ready(); ++n)
        g.step(.05f, { steer, { } });
    check(g.harvested >= 4 && g.bag[0] >= 2 && g.craft(0, Fire), "follow the opening trail and build a camp");
    check(!g.depleted.empty() && !g.available(g.depleted.begin()->first), "harvested node rests");
    auto bag = g.bag;
    check(!g.craft(0, Fire) && g.bag == bag, "blocked craft keeps supplies");
    for (int n = 0; n < 2200 && !g.opened; ++n)
        g.step(.05f, { steer, { } });
    check(g.drinks && g.opened && g.marketNear(0) >= 0 && g.ports.test(g.marketNear(0)),
        "guide drinks and finds a trading post");
    check(s.level() >= 2 && s.body.size() > initial, "experience lengthens the snake");
    bool victory = false;
    steer.fast = steer.bite = steer.spit = true;
    for (int n = 0; n < 21000 && !g.crowned(); ++n) {
        g.events.clear();
        if (!s.form && g.recipe(0, Ember).ready()) g.craft(0, Ember);
        if (s.thirst < 45 && g.bag[1]) g.consume(0, 1);
        if (s.hunger < 50) g.consume(0, 0);
        if (g.recipe(0, Fangs).ready()) g.craft(0, Fangs);
        // The route points to a shrine. Turn to face its keeper when
        // it comes into range, including when it charges past the pilot.
        auto keys = steer;
        for (const auto& b : g.animals) {
            if (!b.boss() || b.hp <= 0 || frontierDistance(s.p, b.p) > 25) continue;
            auto v = frontierDelta(s.p, b.p);
            float turn = std::remainder(std::atan2(v.x, -v.z) - s.yaw, 2 * Pi);
            keys.guide = keys.fast = false;
            keys.left = turn < -.08f;
            keys.right = turn > .08f;
            keys.go = length(v) > 5 && std::abs(turn) < .25f;
            keys.coil = b.rush > 0 && length(v) < 10;
        }
        g.step(.05f, { keys, { } });
        for (auto& e : g.events)
            if (e.cue == HeartCue::Victory) victory = true;
        check(!(g.sigils & 8) || g.crowned(), "the crown requires all three other sigils");
    }
    check(g.crowned() && victory && g.kills >= 4 && g.cleared.count() >= 4, "defeat all four keepers");
    Profile profile;
    check(g.save(profile.dir), "save crowned world");
    auto resumed = Wildheart::load(profile.dir);
    check(resumed && resumed->crowned() && resumed->cleared == g.cleared && resumed->ports == g.ports
            && resumed->explored == g.explored && resumed->snakes[0].xp == s.xp
            && resumed->depleted == g.depleted,
        "resume campaign after victory");
}

void shelter()
{
    Wildheart g(2);
    auto& p = g.snakes[0];
    auto& q = g.snakes[1];
    g.bag.fill(70);
    check(!g.craft(0, Ember) && !g.craft(1, Cook), "evolution and cooking prerequisites");
    check(g.craft(0, Fire) && g.craft(1, Shelter) && g.craft(0, Garden), "partners share one camp");
    check(!g.craft(0, Garden) && !g.craft(0, Rest), "no duplicate garden or daytime rest");
    int stews = g.bag[9];
    check(g.craft(0, Cook) && g.bag[9] == stews + 2, "cook a pair of meals");
    g.age = SunCycle * .5;
    auto base = q.p;
    q.p = frontierSurface(q.p + Vec3 { 0, 0, 33 });
    check(!g.craft(0, Rest), "rest requires both pilots at the lodge");
    q.p = base;
    check(g.craft(0, Rest) && g.bag[9] == stews && g.day() == 2 && std::abs(g.hour() - 6) < .01f,
        "sleep to dawn and pay once per pilot");
    check(g.dens.front().crop && p.warmth == 100 && q.venom == 100, "dawn recovery and harvest");
    auto before = g.bag;
    g.step(.05f, { });
    check(!g.dens[0].crop && g.bag[0] == before[0] + 5 && g.bag[2] == before[2] + 5,
        "the garden harvest is shared once");
    check(g.craft(0, Ice) && g.craft(0, Storm), "switch evolutions after earning levels");
    auto stock = g.bag;
    check(g.craft(1, Ice) && g.bag == stock && q.form == 2 && p.form == 3, "unlock shared, form personal");
    int max = g.maxHP(1);
    for (int j = 0; j < 4; ++j)
        check(g.craft(0, Armor), "craft every armor tier");
    check(g.maxHP(1) == max + 64 && !g.craft(0, Armor), "armor cap affects both pilots");
    WildKeys spit;
    spit.spit = true;
    g.step(.01f, { spit, { } });
    check(g.shots.size() == 3 && p.venom < 100 && q.venom == 100, "storm triple shot costs its owner venom");
    q.hunger = 0;
    q.thirst = 0;
    check(g.consume(1, 0) && g.consume(1, 1) && q.hunger > 0 && q.thirst > 0, "eat and drink");
    g.dens[0].fuel = 0;
    check(!g.craft(0, Cook) && g.craft(1, Feed) && g.dens[0].fuel > 0, "stoke the cold hearth");
}

void survival()
{
    Wildheart g;
    auto& p = g.snakes[0];
    g.started = true;
    g.age = SunCycle * .64;
    p.warmth = .01f;
    g.step(.5f, { });
    check(g.night() > .7f && p.warmth == 0 && p.health < 100, "cold nights damage the exposed snake");
    p.warmth = 100;
    p.hurt = 0;
    p.health = 2;
    p.hunger = 0;
    g.bag[2] = 12;
    g.dens.push_back({ frontierSurface(FrontierStart + Vec3 { 42, 0, 0 }) });
    g.step(.05f, { });
    check(p.down && p.fallen == 1 && !g.craft(0, Fire), "starvation knocks out a pilot");
    for (int j = 0; j < 6; ++j)
        g.step(1, { });
    check(p.health > 0 && p.grace > 0 && g.denNear(0) == 0 && g.bag[2] == 9,
        "return to the nearest den and lose a quarter");
    Wildheart duo(2);
    duo.started = true;
    duo.bag[2] = 12;
    auto& other = duo.snakes[1];
    other.health = 1;
    other.thirst = 0;
    duo.step(.05f, { });
    check(other.down > 0, "partner falls from thirst");
    duo.step(1, { });
    duo.step(1, { });
    check(!other.down && other.grace > 0 && duo.bag[2] == 12, "partner rescue keeps supplies");
    auto previous = other.p;
    duo.setParty(1);
    duo.setParty(2);
    check(other.p == previous, "returning partner retains position");
}
void combat()
{
    auto duel = [](bool block) {
        Wildheart g;
        g.started = true;
        Beast wolf;
        wolf.kind = 3;
        wolf.life = wolf.hp = 41;
        wolf.p = wolf.home = g.snakes[0].p + Vec3 { 0, 0, -2 };
        wolf.rush = .4f;
        g.animals = { wolf };
        WildKeys guard;
        guard.coil = block;
        g.step(.01f, { guard, { } });
        return g;
    };
    auto guard = duel(true), open = duel(false);
    check(guard.snakes[0].health > open.snakes[0].health && guard.snakes[0].stamina < 100,
        "coil blocks rush damage at a stamina cost");
    check(guard.animals.front().hp < open.animals.front().hp, "coil constricts the attacker");
    WildKeys bite;
    bite.bite = true;
    guard.step(.61f, { bite, { } });
    check(
        guard.kills == 1 && guard.bag[8] == 1 && guard.bag[7] == 2, "hunter drops scales and meat only once");
}
void companions()
{
    Wildheart g(2);
    constexpr int count = int(CompanionNames.size());
    check(g.clutchSite(-1, 0) == -1 && g.clutchSite(0, count) == -1 && !g.hatch(2, 0) && !g.hatch(1, -1),
        "invalid nests and pilots are ignored");
    // Compare the ring search with an exhaustive search, including a pilot near both seams.
    g.snakes[1].p = frontierSurface({ 2, 0, FrontierDepth - 2 }, .55f);
    for (int i = 0; i < 2; ++i) {
        auto p = g.snakes[i].p;
        for (int k = 0; k < count; ++k) {
            int id = g.clutchSite(i, k);
            check(id >= 0 && frontierBiome(clutchAt(id)) == k, "nest belongs to its biome");
            auto distance = frontierDistance(p, clutchAt(id));
            for (int j = 0; j < DistrictCount; ++j)
                if (frontierBiome(districtCenter(j)) == k)
                    check(distance <= frontierDistance(p, clutchAt(j)), "guide selects a nearest nest");
        }
    }
    auto& s = g.snakes[0];
    int first = g.clutchSite(0, 0);
    g.bag[Offerings[0]] = 1;
    s.p = frontierSurface(clutchAt(first), .55f);
    check(!g.hatch(0, 0) && g.bag[Offerings[0]] == 1, "nest needs an established camp");
    s.p = frontierSurface(FrontierStart, .55f);
    g.bag[2] = 4;
    g.bag[3] = 2;
    check(g.craft(0, Fire) && !g.hatch(0, 0) && !g.hatched, "offerings require visiting the nest");
    g.bag.fill(0);
    for (int k = 0; k < count; ++k) {
        auto nest = clutchAt(g.clutchSite(0, k));
        g.mark(0, nest);
        auto route = g.destination(0);
        check(route.p == nest && route.label.find(CompanionNames[k]) != std::string::npos,
            "nest marker names the companion");
        s.p = frontierSurface(nest, .55f);
        int xp = s.xp;
        auto before = g.bag;
        check(
            !g.hatch(0, k) && s.xp == xp && s.trail == Trail::Marker, "missing offering preserves the route");
        ++g.bag[Offerings[k]];
        check(g.hatch(0, k) && g.bag == before && s.xp == xp + 20 && s.trail == Trail::Quest,
            "one offering hatches the local companion");
        check(g.companion[0] == k && g.companion[1] == -1 && g.aided(0, k % 4),
            "new hatchling accompanies its finder");
        check(g.hatch(1, k) && g.companion[1] == k && g.snakes[1].xp == 0 && g.bag == before,
            "partner shares the hatch without cost or extra rewards");
        check(g.hatch(1, k) && g.companion[1] == -1 && g.companion[0] == k,
            "each companion can rest independently");
    }
    check(g.hatched == (1u << count) - 1 && g.hatch(1, 0), "complete collection");
    Profile tmp;
    check(g.save(tmp.dir), "save complete collection");
    auto resumed = Wildheart::load(tmp.dir);
    check(resumed && resumed->hatched == g.hatched && resumed->companion == g.companion
            && resumed->snakes[0].xp == s.xp,
        "restore both selections and earned experience");
    g.hatched &= ~1u;
    check(!g.save(tmp.dir), "cannot save a selected companion without unlocking it");
}

void companionGifts()
{
    Wildheart g(2);
    g.started = true;
    g.hatched = 15;
    auto& p = g.snakes[0];
    auto& q = g.snakes[1];
    check(g.hatch(0, 0) && g.hatch(1, 1), "choose separate gifts");
    g.step(.5f, { });
    check(p.hunger > q.hunger && p.thirst < q.thirst, "slower hunger and thirst apply only to the owner");
    g.age = SunCycle * .64;
    p.warmth = q.warmth = 80;
    check(g.hatch(0, 2) && g.hatch(1, 3), "change both gifts");
    g.step(.5f, { });
    check(p.warmth > q.warmth && q.warmth < 80, "warmer scales reduce night chill");
    g.animals.clear();
    for (const auto& pilot : g.snakes) {
        Beast wolf;
        wolf.kind = 3;
        wolf.life = wolf.hp = 41;
        wolf.p = wolf.home = pilot.p + Vec3 { 0, 0, -4 };
        g.animals.push_back(wolf);
    }
    WildKeys spit;
    spit.spit = true;
    g.step(.05f, { spit, spit });
    check(g.animals[1].hp < g.animals[0].hp && g.animals[0].hp < 41,
        "only the venom companion boosts its pilot's shot");
}

void journal()
{
    Wildheart g(2);
    Profile tmp;
    int a = g.closestSite(0, -1), b = districtId(a % WildCols + 3, a / WildCols);
    g.snakes[0].p = frontierSurface(districtCenter(a), .55f);
    g.snakes[1].p = frontierSurface(districtCenter(b), .55f);
    check(!g.warp(0, b), "undiscovered trading post is locked");
    g.started = true;
    g.step(.05f, { });
    check(g.opened == 2 && g.craft(1, Tools) && g.craft(0, Rations) && g.warp(0, b),
        "trade and travel between visited posts");
    g.mark(1, { -2, 0, 8 });
    check(g.save(tmp.dir), "write two-pilot journal");
    auto restored = Wildheart::load(tmp.dir);
    check(restored && restored->players == 2 && restored->bag == g.bag
            && restored->snakes[1].marker == g.snakes[1].marker && restored->snakes[0].p == g.snakes[0].p
            && restored->animals.size() == g.animals.size(),
        "two-pilot journal roundtrip");
    g.sigils = 1;
    check(!g.save(tmp.dir), "reject a sigil without a cleared shrine");
    g.sigils = 0;
    g.bag[1] = -1;
    check(!g.save(tmp.dir) && Wildheart::load(tmp.dir).has_value(),
        "invalid game never replaces the good journal");
    auto file = tmp.dir / HeartFile;
    std::ifstream input(file);
    std::string data((std::istreambuf_iterator<char>(input)), { });
    input.close();
    auto bad = [&](const std::string& malformed) {
        std::ofstream(file) << malformed;
        check(!Wildheart::load(tmp.dir), "reject malformed journal");
    };
    bad(data.substr(0, data.size() / 2));
    bad(data + "trailing");
    bad("WILDHEART 999\n");
    auto selections = data.find('\n') + 1;
    auto at = data.find('\n', selections) + 1;
    for (auto record : { "4096 -1 -1", "0 0 -1", "0 -1 11", "3 0 -2", "3 12 1" })
        bad(data.substr(0, selections) + record + "\n" + data.substr(at));
    bad(data.substr(0, at) + "1000 " + data.substr(data.find(' ', at) + 1));
    auto start = data.find('\n', at) + 1;
    data[start] = 'X';
    bad(data);
}
}
int main()
{
    try {
        world();
        campaign();
        shelter();
        survival();
        combat();
        companions();
        companionGifts();
        journal();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
