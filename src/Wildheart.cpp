#include "Wildheart.hpp"

namespace snakecraft::wild {
namespace {
void cool(float& t, float dt)
{
    t = std::max(0.f, t - dt);
}
float approach(float value, float desired, float step)
{
    return value + std::clamp(desired - value, -step, step);
}
}
Wildheart::Wildheart(int party)
{
    snakes[0].p = frontierSurface(FrontierStart, .55f);
    rebuild(0);
    setParty(party);
    explored.set(districtAt(FrontierStart));
    populate();
}
void Wildheart::setParty(int count)
{
    players = std::clamp(count, 1, 2);
    if (players == 2 && !second) {
        second = true;
        snakes[1].p = frontierSurface(snakes[0].p + Vec3 { 4, 0, 0 }, .55f);
        snakes[1].yaw = snakes[0].yaw;
        snakes[1].trail = snakes[0].trail;
        snakes[1].marker = snakes[0].marker;
        rebuild(1);
    }
}
void Wildheart::rebuild(int i)
{
    auto& s = snakes[i];
    s.body.clear();
    Vec3 step = forward(s.yaw) * .5f;
    for (int j = 0; j < 18 + 3 * s.level(); ++j) {
        auto p = s.p - step * float(j);
        p.y = frontierHeight(p.x, p.z) + .51f;
        s.body.push_back(p);
    }
    cachedAt[i] = s.p;
    forage[i] = forageAround(s.p, 128);
}
void Wildheart::follow(int i)
{
    auto& s = snakes[i];
    auto& path = s.body;
    Vec3 shift = s.p - path.front();
    if (std::abs(shift.x) > FrontierWidth / 2 || std::abs(shift.z) > FrontierDepth / 2) {
        auto seam = s.p + frontierDelta(s.p, path.front()) - path.front();
        seam.y = 0;
        for (auto& v : path)
            v += seam;
    }
    path[0] = s.p;
    while (int(path.size()) < 18 + 3 * s.level())
        path.push_back(path.back() - forward(s.yaw) * .5f);
    for (int j = 1; j < int(path.size()); ++j) {
        Vec3 d = path[j] - path[j - 1];
        d.y = 0;
        if (length(d) < .001f) d = -forward(s.yaw);
        auto q = path[j - 1] + normalized(d) * .51f;
        q.y = frontierHeight(q.x, q.z) + .47f;
        path[j] = q;
    }
}
void Wildheart::revive(int i, bool rescued)
{
    auto& s = snakes[i];
    s.down = 0;
    s.grace = 7;
    s.hurt = 0;
    if (!rescued) {
        int closest = denNear(i, 150000);
        s.p = frontierSurface(closest < 0 ? FrontierStart : dens[closest].p, .55f);
        for (int k = 0; k < 10; ++k)
            bag[k] -= bag[k] / 4;
        s.trail = Trail::Quest;
        rebuild(i);
    }
    s.health = maxHP(i) * (rescued ? .55f : .85f);
    s.hunger = s.thirst = s.warmth = 70;
    s.stamina = s.venom = 100;
    report(HeartCue::Rescue, i, rescued ? "Revived by your partner" : "Reborn    Lost a quarter of supplies");
}
void Wildheart::wound(int i, float damage, bool starvation)
{
    auto& s = snakes[i];
    if (s.down || s.grace || s.hurt) return;
    if (!starvation) {
        if (s.coiled) damage *= .18f;
        damage *= 1 - .08f * gear[1];
    }
    s.health = std::max(0.f, s.health - damage);
    s.hurt = starvation ? 1.4f : .94f;
    if (!s.health) {
        s.down = players == 2 ? 10.f : 5.f;
        s.speed = 0;
        s.coiled = false;
        ++s.fallen;
        report(HeartCue::Down, i, "Fallen");
    } else
        report(HeartCue::Hurt, i);
}
void Wildheart::move(int i, const WildKeys& k, float dt)
{
    auto& s = snakes[i];
    cool(s.bite, dt);
    cool(s.spit, dt);
    cool(s.hurt, dt);
    cool(s.squeeze, dt);
    cool(s.grace, dt);
    if (s.down) {
        auto& other = snakes[1 - i];
        bool help = players == 2 && !other.down && frontierDistance(s.p, other.p) < 7;
        cool(s.down, (help ? 6 : 1) * dt);
        if (!s.down) revive(i, help);
        return;
    }
    bool wet = frontierWater(s.p);
    s.coiled = k.coil && s.stamina > 1;
    bool dash = k.fast && !k.brake && !s.coiled && s.stamina > 2;
    float bearing = 0;
    float stride = k.go || dash ? 1.f : 0;
    if (k.guide && !k.left && !k.right) {
        auto goal = destination(i);
        auto v = frontierDelta(s.p, goal.p);
        bearing = std::remainder(std::atan2(v.x, -v.z) - s.yaw, Pi * 2);
        if (length(v) > 1.35f) {
            s.yaw += std::clamp(bearing, -dt * 4.7f, dt * 4.7f);
            stride = std::clamp(length(v) / 9, 0.f, 1.f) * std::max(0.f, std::cos(bearing));
        } else
            stride = 0;
    } else
        s.yaw += (int(k.right) - int(k.left)) * dt * (s.speed > 18 ? 1.96f : 2.7f);
    s.yaw = std::remainder(s.yaw, Pi * 2);
    float fastest = (dash ? (s.form == 3 ? 36.f : 31.f) : k.guide ? 20.f : 14.f);
    if (s.coiled || k.brake) stride = 0;
    if (wet) fastest *= .73f;
    s.speed = approach(s.speed, fastest * stride, dt * (stride ? 54 : 95));
    s.p = frontierSurface(s.p + forward(s.yaw) * s.speed * dt, .55f);
    follow(i);
    auto climate = weather(i);
    bool storm = climate == WeatherFront::Storm;
    bool rain = climate == WeatherFront::Rain || storm;
    int den = denNear(i, 16);
    bool cozy = (den >= 0 && dens[den].fuel > 0) || marketNear(i) >= 0;
    if (cozy)
        s.health = std::min(float(maxHP(i)), s.health + dt * 1.25f);
    else if (s.hunger > 68 && s.thirst > 68 && s.warmth > 50 && !s.hurt)
        s.health = std::min(float(maxHP(i)), s.health + dt * .43f);
    float chill = night() * .56f + (climate == WeatherFront::Frost ? .46f : 0) + (storm ? .28f : 0)
        + (wet ? .18f : 0);
    if (aided(i, 2)) chill *= .45f;
    s.warmth = std::clamp(s.warmth
            + dt
                * (cozy ? 6.f
                        : s.form == 1  ? 1.f
                        : chill > .21f ? -chill
                                       : .8f),
        0.f, 100.f);
    cool(s.hunger, dt * (aided(i, 0) ? .64f : 1.f) * (dash ? .47f : s.coiled ? .18f : .30f));
    if (wet) {
        if (!drinks) {
            ++drinks;
            report(HeartCue::Camp, i, "Spring found   Water replenished");
        }
        s.thirst = 100;
    } else if (rain)
        s.thirst = std::min(100.f, s.thirst + dt * .3f);
    else
        cool(s.thirst,
            dt * (aided(i, 1) ? .64f : 1.f) * (climate == WeatherFront::Heat ? .63f : .39f)
                * (dash ? 1.4f : 1) * (1 - .11f * gear[2]));
    if (!s.hunger || !s.thirst || !s.warmth) wound(i, 5, true);
    float recovery = k.coil || k.fast ? 0.f : 13.f + gear[2] * 2;
    s.stamina = std::clamp(s.stamina + dt * (dash ? -10.f : s.coiled ? -13.f : recovery), 0.f, 100.f);
    s.venom = std::min(100.f, s.venom + dt * (s.form == 3 ? 9 : 6));
    if (!s.down) collect(i);
}
void Wildheart::collect(int i)
{
    auto& s = snakes[i];
    int id = districtAt(s.p);
    if (!explored[id]) {
        explored.set(id);
        gain(i, 9);
        report(HeartCue::Camp, i, FrontierNames[frontierBiome(s.p)]);
    }
    if (!ports[id] && marketNear(i) >= 0) {
        ports.set(id);
        ++opened;
        add(6, 2);
        gain(i, 20);
        report(HeartCue::Buy, i, districtName(id) + "   +2 amber    B to trade");
    }
    int den = denNear(i);
    if (den >= 0 && dens[den].crop) {
        dens[den].crop = 0;
        add(0, 5);
        add(2, 5);
        add(4, 2);
        report(HeartCue::Gather, i, "Harvest   +5 berries   +5 wood   +2 herbs");
    }
    if (frontierDistance(s.p, cachedAt[i]) > 42) {
        forage[i] = forageAround(s.p, 128);
        cachedAt[i] = s.p;
    }
    for (auto& f : forage[i]) {
        if (frontierDistance(s.p, f.p) > 2.2f || !available(f.id)) continue;
        depleted[f.id] = age + 140;
        int type = f.item, n = type <= 3 ? 2 : 1;
        add(type, n);
        ++harvested;
        if (type == 1 && s.thirst < 85) {
            s.thirst = std::min(100.f, s.thirst + 25);
            ++drinks;
        }
        if (type == 0) s.hunger = std::min(100.f, s.hunger + 12);
        if (type == 4) s.health = std::min(float(maxHP(i)), s.health + 8);
        report(HeartCue::Gather, i, "+" + std::to_string(n) + "  " + StockNames[type]);
        gain(i, type == 6 ? 9 : 5);
    }
}
void Wildheart::step(float seconds, std::array<WildKeys, 2> keys)
{
    if (!std::isfinite(seconds) || seconds <= 0) return;
    for (int i = 0; i < players; ++i) {
        auto& k = keys[i];
        if (k.left || k.right || k.go || k.fast || k.guide || k.bite || k.spit || k.coil) started = true;
    }
    if (!started) return;
    seconds = std::min(1.f, seconds);
    int steps = std::max(1, int(std::ceil(seconds * 40)));
    float dt = seconds / steps;
    for (int tick = 0; tick < steps; ++tick) {
        int before = day();
        age += dt;
        bool dawn = day() > before;
        if (dawn) report(HeartCue::NewDay, 0, "Dawn   The gardens are ripe");
        for (auto& den : dens) {
            cool(den.fuel, dt);
            if (dawn && den.level == 3) den.crop = 1;
        }
        for (int i = 0; i < players; ++i) {
            move(i, keys[i], dt);
            attack(i, keys[i]);
        }
        wildlife(dt);
        refresh -= dt;
        if (refresh <= 0) {
            std::erase_if(depleted, [&](auto& item) { return item.second <= age; });
            populate();
            refresh = 1.5f;
        }
    }
}
} // namespace snakecraft::wild
