#include "Wildheart.hpp"

namespace snakecraft::wild {
namespace {
using enum WildRecipe;
}
void Wildheart::add(int item, int n)
{
    bag[item] = std::min(StockLimit, bag[item] + n);
}
void Wildheart::report(HeartCue cue, int i, std::string message)
{
    events.push_back({ cue, i, std::move(message) });
}
void Wildheart::gain(int i, int amount)
{
    auto& s = snakes[i];
    int old = s.level();
    s.xp = std::min(s.xp + amount, 9999999);
    if (old != s.level()) {
        if (!s.down) s.health = float(maxHP(i));
        report(HeartCue::Rank, i,
            s.level() == 2 ? "Level 2   B to evolve"
                           : "Level " + std::to_string(s.level()) + "   Your body grows");
    }
}
int Wildheart::maxHP(int i) const
{
    return 95 + 5 * snakes[i].level() + 16 * gear[1] + (snakes[i].form == 2 ? 35 : 0);
}
Plan Wildheart::recipe(int i, WildRecipe project) const
{
    Plan plan;
    auto& s = snakes[i];
    auto& need = plan.cost;
    int den = denNear(i);
    bool fire = den >= 0 && dens[den].fuel > 0;
    auto require = [&](bool ok, std::string label) {
        if (!ok && plan.ready()) plan.blocked = label;
    };
    require(!s.down, "Recover first");
    switch (project) {
    case Fire:
        need[2] = 4;
        need[3] = 2;
        plan.benefit = "Warm up, repel hunters and respawn here";
        require(!frontierWater(s.p), "Find dry land");
        require(denNear(i, 24) < 0, "Move 24 m from another camp");
        require(districtSite(districtAt(s.p)) == -2
                || frontierDistance(s.p, districtCenter(districtAt(s.p))) > 32,
            "Leave the town or shrine");
        require(dens.size() < DenLimit, "All 64 camps built");
        break;
    case Shelter:
    case Garden: {
        bool garden = project == Garden;
        need[2] = garden ? 8 : 6;
        need[3] = garden ? 5 : 3;
        if (garden) {
            need[0] = 3;
            need[4] = 2;
        }
        plan.benefit
            = garden ? "Grow berries, herbs and wood each dawn" : "Sleep through the night and recover";
        require(den >= 0, "Return to camp");
        if (den >= 0)
            require(dens[den].level == (garden ? 2 : 1),
                dens[den].level == 1 ? "Build a lodge first" : "Already built");
        break;
    }
    case Cook:
        need[bag[7] > 0 ? 7 : 5] = 1;
        need[0] = 1;
        plan.benefit = "Meat or egg with berries. A full meal";
        require(fire, "Stand by a lit fire");
        break;
    case Remedy:
        need[4] = 2;
        need[1] = 1;
        plan.benefit = "Recover 55 health immediately";
        require(s.health < maxHP(i), "Already healthy");
        break;
    case Feed:
        need[2] = 1;
        plan.benefit = "Add two minutes of firelight";
        require(den >= 0, "Return to camp");
        if (den >= 0) require(dens[den].fuel < 600, "Fire is full");
        break;
    case Rest:
        plan.benefit = "Recover together. Spend one stew each";
        need[9] = players;
        require(den >= 0 && dens[den].level >= 2, "Rest at a lodge");
        require(hour() >= 18 || hour() < 6, "Wait until dusk");
        for (int j = 0; j < players; ++j)
            require(!snakes[j].down && denNear(j) == den, "Both snakes must be at this lodge");
        break;
    case Fangs:
    case Armor:
    case Flask: {
        int k = int(project) - int(Fangs), rank = gear[k];
        need[3] = 2 + rank;
        need[k == 0 ? 8 : k == 1 ? 2 : 4] = 2 + rank;
        need[6] = rank;
        plan.benefit = k == 0 ? "Bite harder and pierce armor"
            : k == 1          ? "Add 16 permanent health"
                              : "Slow thirst and increase stamina recovery";
        require(rank < 4, "Maximum rank");
        break;
    }
    case Ember:
    case Ice:
    case Storm: {
        int type = 1 + int(project) - int(Ember);
        bool unlocked = breeds & (1u << type);
        plan.benefit = type == 1 ? "Hit 35% harder and ignore cold"
            : type == 2          ? "Gain 35 health and slow enemies"
                                 : "Sprint faster and spit three bolts";
        if (!unlocked) {
            need[6] = 1;
            need[2 + type] = 1;
            require(s.level() >= 2, "Reach level 2");
        }
        require(s.form != type, "Current form");
        break;
    }
    case Rations:
    case Tools:
        need[6] = 1;
        plan.benefit = project == Tools ? "Trade for 5 wood, 3 stone and a scale"
                                        : "Trade for stew, 3 dew and 2 herbs";
        require(marketNear(i) >= 0, "Visit a trading post");
        break;
    case Count: plan.blocked = "Unknown recipe"; break;
    }
    for (int k = 0; k < 10; ++k)
        require(bag[k] >= need[k], "Need " + std::to_string(need[k] - bag[k]) + " more " + StockNames[k]);
    return plan;
}
bool Wildheart::craft(int i, WildRecipe project)
{
    if (i < 0 || i >= players || project < Fire || project >= Count) return false;
    auto plan = recipe(i, project);
    if (!plan.ready()) {
        report(HeartCue::Error, i, plan.blocked);
        return false;
    }
    started = true;
    auto& s = snakes[i];
    int den = denNear(i);
    for (int k = 0; k < 10; ++k)
        bag[k] -= plan.cost[k];
    auto cue = HeartCue::Build;
    switch (project) {
    case Fire:
        dens.push_back({ frontierSurface(s.p) });
        s.trail = Trail::Quest;
        gain(i, 12);
        break;
    case Shelter:
    case Garden:
        ++dens[den].level;
        dens[den].fuel = 600;
        gain(i, 20);
        break;
    case Cook:
        add(9, 2);
        gain(i, 4);
        break;
    case Remedy: s.health = std::min(float(maxHP(i)), s.health + 55); break;
    case Feed: dens[den].fuel = std::min(600.f, dens[den].fuel + 120); break;
    case Rest: {
        double dawn = day() * double(SunCycle) - 30;
        float skip = float(dawn - age);
        age = dawn;
        for (auto& d : dens) {
            d.fuel = std::max(0.f, d.fuel - skip);
            if (d.level == 3) d.crop = 1;
        }
        for (int j = 0; j < players; ++j) {
            auto& a = snakes[j];
            a.health = float(maxHP(j));
            a.warmth = a.hunger = a.thirst = a.stamina = a.venom = 100;
        }
        shots.clear();
        animals.clear();
        refresh = 0;
        cue = HeartCue::NewDay;
        break;
    }
    case Fangs:
    case Armor:
    case Flask:
        ++gear[int(project) - int(Fangs)];
        if (project == Armor)
            for (int j = 0; j < players; ++j)
                if (!snakes[j].down) snakes[j].health += 16;
        break;
    case Ember:
    case Ice:
    case Storm:
        s.form = 1 + int(project) - int(Ember);
        breeds |= 1u << s.form;
        s.health = std::min(float(maxHP(i)), s.health);
        cue = HeartCue::Evolve;
        break;
    case Rations:
        add(9, 1);
        add(1, 3);
        add(4, 2);
        cue = HeartCue::Buy;
        break;
    case Tools:
        add(2, 5);
        add(3, 3);
        add(8, 1);
        cue = HeartCue::Buy;
        break;
    case Count: return false;
    }
    report(cue, i,
        project == Rest       ? "Dawn at the lodge"
            : project == Fire ? "Campfire lit"
                              : ProjectNames[int(project)]);
    return true;
}
bool Wildheart::consume(int i, int item)
{
    if (i < 0 || i >= players || snakes[i].down) return false;
    auto& s = snakes[i];
    if (item == 0) {
        if (s.hunger >= 99 && s.health >= maxHP(i)) {
            report(HeartCue::Error, i, "Already full");
            return false;
        }
        if (bag[9])
            item = 9;
        else if (!bag[0])
            item = bag[5] ? 5 : 7;
    } else if (item == 1) {
        if (s.thirst >= 99) {
            report(HeartCue::Error, i, "Already hydrated");
            return false;
        }
    } else
        return false;
    if (!bag[item]) {
        report(HeartCue::Error, i, item == 1 ? "Find water or dew" : "Hunt or gather food");
        return false;
    }
    --bag[item];
    if (item == 1) {
        s.thirst = std::min(100.f, s.thirst + 50);
        ++drinks;
    } else {
        s.hunger = std::min(100.f, s.hunger + (item == 9 ? 85 : item == 0 ? 27 : 42));
        if (item == 9) s.warmth = 100;
        s.health = std::min(float(maxHP(i)), s.health + (item == 9 ? 32 : 6));
    }
    report(HeartCue::Camp, i, StockNames[item]);
    return true;
}

int Wildheart::clutchSite(int i, int biome) const
{
    if (i < 0 || i >= players || biome < 0 || biome >= 12) return -1;
    auto p = snakes[i].p;
    int id = districtAt(p), result = -1;
    float best = 150000;
    for (int ring = 0; ring <= WildCols / 2; ++ring) {
        for (int x = -ring; x <= ring; ++x)
            for (int z = -ring; z <= ring; ++z) {
                if (std::max(std::abs(x), std::abs(z)) != ring) continue;
                int j = districtId(id % WildCols + x, id / WildCols + z);
                if (frontierBiome(districtCenter(j)) != biome) continue;
                float gap = frontierDistance(p, clutchAt(j));
                if (gap < best) {
                    best = gap;
                    result = j;
                }
            }
        if (best < ring * 1000 - 25) break;
    }
    return result;
}
bool Wildheart::hatch(int i, int biome)
{
    if (i < 0 || i >= players || biome < 0 || biome >= 12 || snakes[i].down) return false;
    bool known = hatched & (1u << biome);
    if (!known) {
        int site = clutchSite(i, biome);
        if (site < 0 || frontierDistance(snakes[i].p, clutchAt(site)) > 6 || dens.empty()
            || !bag[Offerings[biome]])
            return false;
        --bag[Offerings[biome]];
        hatched |= 1u << biome;
        gain(i, 20);
        snakes[i].trail = Trail::Quest;
    }
    companion[i] = companion[i] == biome ? -1 : biome;
    report(HeartCue::Evolve, i,
        companion[i] < 0 ? "Companion resting" : std::string(CompanionNames[biome]) + " joins you");
    return true;
}
}
