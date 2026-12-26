#include "Evercoil.hpp"
#include "RangeLand.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr auto File = "evercoil.txt";
constexpr unsigned All = (1u << RegionCount) - 1;
constexpr int MaxDust = 99999, MaxDefeats = 999999;
constexpr float Link = .52f, Sanctuary = 78, Respawn = 28;
constexpr int Columns = 48, Rows = 36, TrailStars = 3;
constexpr float Tile = RangeWidth / Columns;
static_assert(Tile * Rows == RangeDepth);

bool district(int id)
{
    return id >= 0 && id < RegionCount;
}
bool inside(float x, float low, float high)
{
    return x >= low && x <= high;
}
bool point(Vec3 p)
{
    return p.x >= 0 && p.x < RangeWidth && p.z >= 0 && p.z < RangeDepth;
}
float facing(Vec3 direction)
{
    return std::atan2(direction.x, -direction.z);
}
void decay(float& timer, float seconds)
{
    timer = std::max(0.f, timer - seconds);
}
Vec3 raised(Vec3 p, float height = 0)
{
    p = wrapRange(p);
    p.y = landHeight(p.x, p.z) + height;
    return p;
}
bool gifted(const Evercoil& g, int region, int perk)
{
    // Each native ability is a preview of that beacon's permanent benefit.
    return region == perk || (g.beacons & (1u << perk));
}
bool pending(const Evercoil& g, const RangeTarget& goal)
{
    switch (goal.kind) {
    case RangeGoal::Nest: return !(g.rescued[goal.region] & (1u << goal.index));
    case RangeGoal::Beacon: return g.rescued[goal.region] == 7 && !(g.beacons & (1u << goal.region));
    case RangeGoal::Boss: return g.bossActive();
    default: return true;
    }
}
RangeTarget location(RangeGoal kind, int region, int index = 0, Vec3 pin = { })
{
    if (kind == RangeGoal::Song) return { kind, region, index, songGate(region, index) };
    Vec3 p = kind == RangeGoal::Nest ? nestAt(region, index)
        : kind == RangeGoal::Town    ? cityAt(region)
        : kind == RangeGoal::Beacon  ? beaconAt(region)
        : kind == RangeGoal::Boss    ? HeartTree
                                     : pin;
    return { kind, region, index, raised(p) };
}
} // namespace

Evercoil::Evercoil(int party)
    : players(1)
    , boss(raised(HeartTree, 4.f))
{
    populate();
    place(0, FirstTrail, 0);
    select(0, 0);
    setPlayers(party);
}

void Evercoil::populate()
{
    // One deterministic layout for every traveller. The cell order also gives
    // a constant-time lookup for nearby pickups, even across a world seam.
    std::uint32_t state = 1770;
    auto sample = [&]() {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / 16777216.f;
    };
    sparks.reserve(TrailStars + 2 * Rows * Columns);
    for (int j = 0; j < TrailStars; ++j)
        sparks.push_back({ raised(FirstTrail + forward(0) * (7.f + 6.f * j), 1.15f) });
    for (int z = 0; z < Rows; ++z) {
        for (int x = 0; x < Columns; ++x) {
            Vec3 start { (x + .15f + .7f * sample()) * Tile, 0, (z + .15f + .7f * sample()) * Tile };
            sparks.push_back({ raised(start, 1.15f) });
            sparks.push_back({ raised(start + forward(sample() * 2 * Pi) * 10, 1.15f) });
        }
    }
    for (int r = 0; r < RegionCount; ++r) {
        for (int j = 0; j < 8; ++j) {
            Vec3 home = j == 0 ? nestAt(r, 1)
                : j == 1       ? nestAt(r, 2)
                : j == 2 ? beaconAt(r)
                         : cityAt(r) + forward((j - 3) * 1.257f + r * .79f) * (210.f + 250.f * sample());
            float phase = sample() * 2 * Pi;
            auto p = raised(home + forward(phase) * 26, 1.8f);
            hunters.push_back({ p, phase, 0, 0, r, home, phase });
        }
    }
}

int Evercoil::cubs() const
{
    int count = 0;
    for (auto mask : rescued)
        count += std::popcount(mask);
    return count;
}

bool Evercoil::atRoost(int kind) const
{
    if (kind < 0 || kind >= DragonCount) return false;
    for (int i = 0; i < players; ++i)
        if (town(i) == Dragons[kind].region) return true;
    return false;
}

bool Evercoil::inPulse(int i, Vec3 target) const
{
    const auto& s = snakes[i];
    auto gap = rangeDistance(s.p, target);
    if (gap <= pulseRange()) return true;
    // The breath sweeps a 42 degree cone ahead of the flying dragon.
    return dragonFlying(i) && gap <= 65
        && dot(forward(s.yaw), rangeDelta(s.p, target)) >= gap * std::cos(21 * Pi / 180);
}

float Evercoil::dashDelay(int i) const
{
    float delay = built(2) ? 3.f : 4.f;
    int spirit = snakes[i].spirit;
    if (spirit >= 0 && (chorus & (1u << spirit))) delay -= .5f;
    if (dragonForm[i] == 0) delay -= 1;
    return delay;
}

float Evercoil::pulseDelay(int i) const
{
    return pulseTime() * (snakes[i].aspect(3) ? .5f : 1.f) * (gifted(*this, region(i), 4) ? .8f : 1.f)
        * (dragonForm[i] == 2 ? .5f : 1.f);
}

int Evercoil::freedDragons() const
{
    return int(std::count_if(dragonStars.begin(), dragonStars.end(), [](int n) { return n > 0; }));
}

int Evercoil::completeFlight(const DragonFlight& flight)
{
    if (!flight.won() || flight.kind < 0 || flight.kind >= DragonCount) return 0;
    auto& record = dragonStars[flight.kind];
    // Credit the first rescue and each new medal once, even across co-op.
    int award = (record ? 0 : 30) + 5 * std::max(0, flight.medals() - record);
    record = std::max(record, flight.medals());
    int before = dust;
    dust = std::min(MaxDust, dust + award);
    return dust - before;
}

bool Evercoil::equipDragon(int player, int kind)
{
    if (player < 0 || player >= 2 || kind < -1 || kind >= DragonCount || (kind >= 0 && !dragonStars[kind]))
        return false;
    dragonForm[player] = kind;
    return true;
}

int Evercoil::region(int i) const
{
    return i >= 0 && i < players ? regionAt(snakes[i].p) : -1;
}

int Evercoil::town(int i) const
{
    int r = region(i);
    return r >= 0 && rangeDistance(snakes[i].p, cityAt(r)) <= Sanctuary ? r : -1;
}

int Evercoil::price(int slot) const
{
    return slot >= 0 && slot < int(level.size()) && level[slot] < 3 ? 6 * (level[slot] + 1) : 0;
}

bool Evercoil::upgrade(int i, int slot)
{
    int cost = price(slot);
    if (cost <= 0 || dust < cost || town(i) < 0 || snakes[i].down) return false;
    dust -= cost;
    ++level[slot];
    if (slot == 0)
        for (auto& s : snakes)
            if (!s.down) s.hp = maxHp();
    return true;
}

void Evercoil::place(int i, Vec3 p, float yaw)
{
    auto& s = snakes[i];
    s = { };
    s.hp = maxHp();
    s.yaw = yaw;
    s.p = raised(p, .5f);
    s.target = location(RangeGoal::Town, regionAt(s.p));
    path_[i].clear();
    trail(i);
}

void Evercoil::trail(int i)
{
    auto& s = snakes[i];
    // Keep distance samples of the actual 3D flight path, not a spring chain
    // that cuts through hills and collapses at rest. Wrap all samples together.
    auto& path = path_[i];
    int links = 24 + 2 * cubs() + std::popcount(relics);
    if (path.empty()) {
        for (int j = 0; j < links; ++j) {
            auto p = s.p - forward(s.yaw) * (j * Link);
            p.y = landHeight(p.x, p.z) + .5f + s.lift;
            path.push_back(p);
        }
    }
    auto shift = nearRange(path.front(), s.p) - path.front();
    if (std::abs(shift.x) > 1 || std::abs(shift.z) > 1)
        for (auto& p : path)
            p += shift;
    Vec3 delta = s.p - path.front();
    float gap = length(delta);
    if (gap >= Link) {
        auto advance = delta * (Link / gap);
        while (gap >= Link) {
            path.push_front(path.front() + advance);
            gap -= Link;
        }
    }
    while (int(path.size()) > links)
        path.pop_back();
    while (int(path.size()) < links) {
        Vec3 p = path.back() + (path.back() - path[path.size() - 2]);
        p.y = std::max(p.y, landHeight(p.x, p.z) + .5f);
        path.push_back(p);
    }
    s.body.resize(links);
    s.body[0] = s.p;
    for (int k = 1; k < links; ++k)
        s.body[k] = path[k] + (path[k - 1] - path[k]) * (gap / Link);
}

void Evercoil::setPlayers(int count)
{
    players = std::clamp(count, 1, 2);
    if (players == 1) return;
    if (!secondJoined_) {
        secondJoined_ = true;
        // Leave room for two wingspans on the first takeoff. Never move
        // a returning player away from their saved position.
        float spacing = (dragonForm[0] >= 0 || dragonForm[1] >= 0) ? 8.5f : 3.f;
        place(1, snakes[0].p + forward(snakes[0].yaw + Pi / 2) * spacing, snakes[0].yaw);
        snakes[1].target = snakes[0].target;
        if (snakes[0].target.kind == RangeGoal::Song) startSong(1, snakes[0].target.region);
    }
    trail(1);
    if (!pending(*this, snakes[1].target)) choose(1);
}

void Evercoil::towardTown(int i, int r)
{
    if (i < 0 || i >= players || !district(r)) return;
    snakes[i].target = location(RangeGoal::Town, r);
    snakes[i].arrived = false;
}

void Evercoil::select(int i, int r)
{
    if (i < 0 || i >= players || !district(r)) return;
    auto& s = snakes[i];
    if (beacons & (1u << r)) return towardTown(i, r);
    if (rescued[r] == 7) {
        s.target = location(RangeGoal::Beacon, r);
        return;
    }
    float best = RangeWidth * 2;
    for (int j = 0; j < 3; ++j) {
        if (rescued[r] & (1u << j)) continue;
        auto& team = snakes[1 - i].target;
        float d = rangeDistance(s.p, nestAt(r, j));
        if (players == 2 && team.kind == RangeGoal::Nest && team.region == r && team.index == j)
            d += RangeWidth;
        if (d < best) {
            best = d;
            s.target = location(RangeGoal::Nest, r, j);
        }
    }
}

void Evercoil::choose(int i)
{
    auto& s = snakes[i];
    if (bossActive()) {
        s.target = location(RangeGoal::Boss, regionAt(boss));
        return;
    }
    if (won) return towardTown(i, region(i));
    if (!(beacons & (1u << s.target.region))) return select(i, s.target.region);
    float best = 2 * RangeWidth;
    int next = 0;
    for (int r = 0; r < RegionCount; ++r) {
        if (beacons & (1u << r)) continue;
        float d = rangeDistance(s.p, cityAt(r));
        if (players == 2 && snakes[1 - i].target.region == r) d += RangeWidth;
        if (d < best) {
            best = d;
            next = r;
        }
    }
    select(i, next);
}

void Evercoil::cycle(int i)
{
    if (i < 0 || i >= players) return;
    if (bossActive()) return choose(i);
    for (int j = 1; j <= RegionCount; ++j) {
        int r = (snakes[i].target.region + j) % RegionCount;
        if (won || !(beacons & (1u << r))) return select(i, r);
    }
}

void Evercoil::mark(int i, Vec3 p)
{
    if (i < 0 || i >= players || !std::isfinite(p.x) || !std::isfinite(p.z)) return;
    p = wrapRange(p);
    if (!point(p)) return;
    snakes[i].target = location(RangeGoal::Pin, regionAt(p), 0, p);
    snakes[i].arrived = false;
}

void Evercoil::move(int i, float dt, RangeKeys k)
{
    auto& s = snakes[i];
    for (auto v : { &s.cooldown, &s.pulse, &s.hurt, &s.dash, &s.recharge, &s.flash, &protection_[i] })
        decay(*v, dt);
    if (s.down) {
        bool helped = players == 2 && !snakes[1 - i].down && rangeDistance(snakes[1 - i].p, s.p) < 10;
        decay(s.down, (helped ? 4 : 1) * (built(3) ? 2 : 1) * dt);
        if (!s.down) {
            s.hp = maxHp();
            s.energy = 100;
            protection_[i] = 4;
            events.push_back({ RangeEvent::Revive, i, region(i) });
        }
        return;
    }
    int r = region(i);
    if (k.dash && !s.recharge && !k.brake) {
        s.dash = .75f;
        s.recharge = dashDelay(i);
        if (s.aspect(0)) s.hp = std::min(s.hp + 1, maxHp());
        events.push_back({ RangeEvent::Dash, i, r });
    }
    if (k.pulse && !s.cooldown) {
        s.cooldown = pulseDelay(i);
        s.pulse = gifted(*this, r, 2) ? 1.1f : .8f;
        if (gifted(*this, r, 5)) s.energy = std::min(100.f, s.energy + 12);
        events.push_back({ RangeEvent::Pulse, i, r });
        if (bossActive() && inPulse(i, boss) && !bossHurt) {
            bossHurt = .45f;
            if (--bossHp == 0) {
                won = true;
                dust = std::min(MaxDust, dust + 50);
                events.push_back({ RangeEvent::Victory, i, r });
            }
        }
    }
    float gap = rangeDistance(s.p, s.target.p);
    bool relicPin
        = s.target.kind == RangeGoal::Pin && rangeDistance(s.target.p, relicAt(s.target.region)) <= 10;
    bool lookout = s.target.kind == RangeGoal::Pin
        && rangeDistance(s.target.p, lookoutAt(s.target.region)) < 10;
    bool relic = relicPin && !(relics & (1u << s.target.region));
    float stop = s.target.kind == RangeGoal::Town ? 44.f : s.target.kind == RangeGoal::Boss ? 16.f : 2.f;
    bool autoPilot = k.guide && !k.left && !k.right;
    // Descend before the braking point. At full speed with both flight
    // bonuses a glide can cover 107 m. Leave room to level the tail behind
    // the camera before stopping at a workshop or facing Thornwing.
    float approach = stop + (s.lift > 0 ? 130.f : 200.f);
    bool racing = s.target.kind == RangeGoal::Song;
    bool cruise = autoPilot && (gap > approach || relic || racing);
    float turn = k.right - k.left;
    float speed = s.lift > 1 ? 1.72f : 2.42f;
    bool holding = false;
    if (autoPilot) {
        float error = gap > stop ? std::remainder(facing(rangeDelta(s.p, s.target.p)) - s.yaw, 2 * Pi) : 0;
        if (lookout && gap <= stop) error = -s.yaw; // Face the landmark on arrival.
        speed = 3.25f;
        turn = std::clamp(error / (speed * dt), -1.f, 1.f);
        // Hold position while aligning or at a destination. The pilot can
        // still launch vertically to catch a relic or dodge a shockwave.
        holding = std::abs(error) > .65f || gap <= stop;
    }
    s.yaw = std::remainder(s.yaw + speed * turn * dt, 2 * Pi);
    if (s.energy >= 40) s.tired = false;
    bool fly = !s.tired && !k.brake && (k.soar || (cruise && (!holding || relic || racing)));
    bool fast = !s.tired && !k.brake && !holding && k.fast;
    bool water = landWater(s.p.x, s.p.z);
    float change = fly ? (fast ? -6.f : -4.f) : fast ? -3.f : k.brake || holding ? 19.f : 10.f;
    if (fly && s.aspect(1)) change *= .5f;
    if (fly && dragonForm[i] == 1) change *= .5f;
    if (change < 0) change *= 1.f - .08f * level[1];
    s.energy = std::clamp(s.energy + change * dt, 0.f, 100.f);
    if (s.energy == 0) s.tired = true;
    // Glide up and down relative to the local surface. Even a high ridge
    // never requires a loading zone, landing strip or separate movement mode.
    // Only manual flight can catch the column of air above a discovered
    // lookout. Let go to descend. Course guidance stays at gate height.
    bool high = s.lift > CruiseHeight;
    bool launch = fly && k.soar && !racing
        && (high || ((wonders & (1u << r)) && rangeDistance(s.p, lookoutAt(r)) < 31));
    if (launch) {
        s.lift = std::min(SummitHeight, s.lift + dt * 62);
        if (!high && s.lift > CruiseHeight) events.push_back({ RangeEvent::Updraft, i, r });
    } else if (high) {
        s.lift = std::max(CruiseHeight, s.lift - dt * 42);
    } else {
        s.lift = std::clamp(s.lift + dt * (fly ? 13.f : -15.f), 0.f, CruiseHeight);
    }
    float pace = fast ? (gifted(*this, r, 6) ? 33.f : 28.f) : 13.f;
    if (water) pace *= gifted(*this, r, 3) ? 1.3f : .82f;
    float air = (fast ? 54.f : 43.f) * (gifted(*this, r, 9) ? 1.14f : 1.f);
    if (launch) air += 24 * std::clamp((s.lift - 65) / 45, 0.f, 1.f);
    pace += (air - pace) * std::min(1.f, s.lift / 8.f);
    pace *= 1 + level[1] * .06f;
    if (s.dash > 0) pace += 34;
    if (autoPilot && !racing) pace = std::min(pace, std::max(0.f, 3 * (gap - stop + .5f)));
    if (autoPilot && racing && gap < 3 && s.lift < 12) holding = true;
    if (k.brake || holding) pace = 0;
    float accel = (pace > s.speed ? (s.dash ? 150.f : 44.f) : 116.f) * dt;
    s.speed += std::clamp(pace - s.speed, -accel, accel);
    s.p = raised(s.p + forward(s.yaw) * (s.speed * dt), .5f + s.lift);
    if (s.target.kind == RangeGoal::Town || s.target.kind == RangeGoal::Pin) {
        bool reached = gap <= stop + 1;
        if (reached && !s.arrived && !relicPin && !lookout) events.push_back({ RangeEvent::Arrive, i, s.target.region });
        s.arrived = reached;
    } else
        s.arrived = false;
    trail(i);
}

void Evercoil::gather(int i)
{
    auto& s = snakes[i];
    int r = region(i);
    auto bit = 1u << r;
    if (!(visited & bit)) {
        visited |= bit;
        events.push_back({ RangeEvent::Visit, i, r });
    }
    if (town(i) >= 0 || (built(0) && rangeDistance(s.p, Haven) <= 70)) {
        s.hp = maxHp();
        s.energy = 100;
    }
    auto reward = [&](RangeEvent event, int amount, int nest = 0) {
        dust = std::min(MaxDust, dust + amount);
        events.push_back({ event, i, r, nest });
    };
    for (int j = 0; j < 3; ++j) {
        if ((rescued[r] & (1u << j)) || rangeDistance(s.p, nestAt(r, j)) > 6) continue;
        rescued[r] |= 1u << j;
        s.energy = 100;
        s.hp = std::min(maxHp(), s.hp + (gifted(*this, r, 0) ? 2 : 1));
        reward(RangeEvent::Rescue, 5, j);
    }
    if (rescued[r] == 7 && !(beacons & bit) && rangeDistance(s.p, beaconAt(r)) <= 11) {
        beacons |= bit;
        s.energy = 100;
        s.hp = maxHp();
        reward(RangeEvent::Beacon, 8);
    }
    if (!(relics & bit) && s.lift > 10 && rangeDistance(s.p, relicAt(r)) <= 10) {
        relics |= bit;
        reward(RangeEvent::Relic, 10);
    }

    if (!(wonders & bit) && rangeDistance(s.p, lookoutAt(r)) <= 14) {
        wonders |= bit;
        s.energy = 100;
        reward(RangeEvent::Wonder, 12);
    }
    float reach = built(4) ? 24 : gifted(*this, r, 7) ? 16 : 6;
    auto grab = [&](int index) {
        if (index >= int(sparks.size())) return;
        auto& star = sparks[index];
        if (star.respawn || rangeDistance(s.p, star.p) > reach) return;
        star.respawn = Respawn;
        s.energy = std::min(100.f, s.energy + (built(1) ? 24 : 12));
        if (gifted(*this, r, 10)) decay(s.cooldown, .7f);
        if (gifted(*this, r, 11) || dragonForm[i] == 3) s.hp = std::min(maxHp(), s.hp + 1);
        reward(RangeEvent::Collect, gifted(*this, r, 1) ? 2 : 1);
    };
    for (int j = 0; j < TrailStars; ++j)
        grab(j);
    int x = int(s.p.x / Tile), z = int(s.p.z / Tile);
    for (int j = -1; j <= 1; ++j)
        for (int k = -1; k <= 1; ++k) {
            int cell = ((z + j + Rows) % Rows) * Columns + (x + k + Columns) % Columns;
            grab(TrailStars + 2 * cell);
            grab(TrailStars + 2 * cell + 1);
        }
}

void Evercoil::hurt(int i)
{
    auto& s = snakes[i];
    if (s.down || protection_[i] || s.pulse || s.dash || town(i) >= 0) return;
    protection_[i] = 1.9f;
    s.hurt = .4f;
    events.push_back({ RangeEvent::Hit, i, region(i) });
    if (--s.hp == 0) {
        s.down = 6;
        s.speed = 0;
        events.push_back({ RangeEvent::Down, i, region(i) });
    }
}

void Evercoil::combat(float dt)
{
    for (auto& h : hunters) {
        if (h.respawn) {
            decay(h.respawn, dt);
            if (!h.respawn) {
                h.p = raised(h.home, 1.8f);
                h.charge = 0;
            }
            continue;
        }
        int target = -1;
        float best = 185;
        for (int i = 0; i < players; ++i) {
            auto& s = snakes[i];
            if (s.down) continue;
            float d = rangeDistance(s.p, h.p);
            if (d < best) {
                best = d;
                target = i;
            }
            if (!(s.aspect(2) && s.dash && d < 16) && (!s.pulse || !inPulse(i, h.p))) continue;
            h.respawn = Respawn;
            dust = std::min(MaxDust, dust + (gifted(*this, region(i), 8) ? 4 : 2));
            defeated = std::min(MaxDefeats, defeated + 1);
            events.push_back({ RangeEvent::Defeat, i, h.region });
            break;
        }
        if (target < 0 || h.respawn) continue;
        auto& s = snakes[target];
        auto goal = h.home + forward(elapsed * .35f + h.phase) * 26;
        bool chase = best < 60 && town(target) < 0 && rangeDistance(h.home, s.p) < 117;
        if (chase) goal = s.p;
        h.charge = std::clamp(h.charge + dt * (chase ? 1.25f : -2.f), 0.f, 1.f);
        float pace = chase ? (h.charge < 1 ? 11 : 27) : 10;
        auto dir = rangeDelta(h.p, goal);
        h.yaw = facing(dir);
        float step = std::min(rangeDistance(h.p, goal), pace * dt);
        h.p = raised(h.p + forward(h.yaw) * step, 1.8f + .4f * std::sin(elapsed * 3 + h.phase));
        if (chase && best < 3.5f && s.lift < 5) {
            hurt(target);
            h.charge = 0;
        }
    }
    decay(bossHurt, dt);
    if (!bossActive()) return;
    int nearby = -1;
    for (int i = 0; i < players; ++i)
        if (!snakes[i].down && rangeDistance(snakes[i].p, boss) < 80) nearby = i;
    if (nearby < 0) {
        bossTimer = 4;
        return;
    }
    float before = bossTimer;
    decay(bossTimer, dt);
    if (before > 1 && bossTimer <= 1) events.push_back({ RangeEvent::Warning, nearby, regionAt(boss) });
    if (!bossTimer) {
        for (int i = 0; i < players; ++i)
            if (rangeDistance(snakes[i].p, boss) <= 65 && snakes[i].lift < 10) hurt(i);
        events.push_back({ RangeEvent::Strike, nearby, regionAt(boss) });
        bossTimer = bossHp > 3 ? 3.8f : 2.7f;
    }
}

void Evercoil::tick(float dt, std::array<RangeKeys, 2> keys)
{
    elapsed += dt;
    for (int i = 0; i < players; ++i) {
        move(i, dt, keys[i]);
        if (!snakes[i].down) gather(i);
        songStep(i, dt);
    }
    combat(dt);
    for (int i = 0; i < players; ++i)
        if (!pending(*this, snakes[i].target)) choose(i);
}

void Evercoil::step(float seconds, std::array<RangeKeys, 2> keys)
{
    events.clear();
    if (!std::isfinite(seconds) || seconds <= 0) return;
    for (int i = 0; i < players; ++i) {
        auto k = keys[i];
        if (k.left || k.right || k.fast || k.brake || k.guide || k.soar || k.pulse || k.dash) started = true;
    }
    if (!started) return;
    seconds = std::min(1.f, seconds);
    for (auto& star : sparks)
        if (star.respawn) decay(star.respawn, seconds);
    int steps = int(std::ceil(seconds * 60));
    for (int j = 0; j < steps; ++j) {
        tick(seconds / steps, keys);
        keys[0].pulse = keys[1].pulse = keys[0].dash = keys[1].dash = false;
    }
}

namespace {
bool valid(const Evercoil& g)
{
    for (int n : g.dragonStars)
        if (n < 0 || n > 3) return false;
    for (int d : g.dragonForm)
        if (d < -1 || d >= DragonCount || (d >= 0 && !g.dragonStars[d])) return false;
    if (!g.wonders && (g.snakes[0].lift > CruiseHeight || g.snakes[1].lift > CruiseHeight)) return false;
    if ((g.beacons | g.visited | g.relics) & ~All || (g.wonders & ~g.visited)
        || !g.visited || g.dust < 0 || g.dust > MaxDust
        || g.defeated < 0 || g.defeated > MaxDefeats || !inside(g.elapsed, 0, 1.e9f) || g.bossHp < 0
        || g.bossHp > 6 || (g.bossHp < 6 && g.beacons != All) || g.won != (g.bossHp == 0))
        return false;
    if ((g.buildings & ~AllBuildings) || (g.chorus & ~All)) return false;
    for (int k = 0; k < RegionCount; ++k)
        if ((g.chorus & (1u << k)) && !g.best[k]) return false;
    for (int j = 0; j < int(std::size(Projects)); ++j)
        if (g.built(j) && g.cubs() < Projects[j].cubs) return false;
    for (int t : g.best)
        if (t < 0 || t > 8640000) return false;
    for (auto& s : g.snakes)
        if (s.spirit < -1 || s.spirit >= RegionCount || (s.spirit >= 0 && !g.best[s.spirit])
            || !inside(s.race, 0, 86400) || !inside(s.recharge, 0, 4))
            return false;
    for (int q : g.level)
        if (q < 0 || q > 3) return false;
    for (int i = 0; i < RegionCount; ++i)
        if (g.rescued[i] > 7 || ((g.beacons & (1u << i)) && g.rescued[i] != 7)) return false;
    return true;
}
bool validSnake(const RangeSnake& s, int hp)
{
    const auto& target = s.target;
    return point(s.p) && inside(s.yaw, -Pi, Pi) && inside(s.lift, 0, SummitHeight) && inside(s.energy, 0, 100)
        && s.hp >= 0 && s.hp <= hp && inside(s.down, 0, 6) && (s.hp == 0) == (s.down > 0)
        && inside(s.cooldown, 0, 3) && district(target.region) && target.index >= 0
        && target.index < (target.kind == RangeGoal::Song ? GateCount : 3) && point(target.p)
        && regionAt(target.p) == target.region;
}
template <typename T> bool writeTimers(std::ostream& out, const std::vector<T>& objects)
{
    int count = int(std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.respawn > 0; }));
    out << count;
    for (int i = 0; i < int(objects.size()); ++i) {
        float t = objects[i].respawn;
        if (!inside(t, 0, Respawn)) return false;
        if (t > 0) out << ' ' << i << ' ' << t;
    }
    out << '\n';
    return bool(out);
}
template <typename T> bool readTimers(std::istream& in, std::vector<T>& objects)
{
    int count;
    if (!(in >> count) || count < 0 || count > int(objects.size())) return false;
    int previous = -1;
    for (int i = 0; i < count; ++i) {
        int index;
        float t;
        if (!(in >> index >> t) || index <= previous || index >= int(objects.size())
            || !inside(t, 0, Respawn))
            return false;
        objects[index].respawn = t;
        previous = index;
    }
    return true;
}
} // namespace

bool Evercoil::save(const std::filesystem::path& dir) const
{
    if (!valid(*this) || !validSnake(snakes[0], maxHp())
        || (secondJoined_ && !validSnake(snakes[1], maxHp())))
        return false;
    auto tmp = dir / ("evercoil-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(tmp);
    if (!out) return false;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "EVERCOIL 4 " << visited << ' ' << beacons << ' ' << relics << ' ' << dust << ' ' << defeated
        << ' ' << bossHp << ' ' << elapsed << '\n';
    for (auto bits : rescued)
        out << bits << ' ';
    for (auto n : level)
        out << n << ' ';
    out << secondJoined_ << '\n';
    // A co-pilot can leave, let their partner explore alone and later resume
    // at their own position. Neither pilot can roll back the shared campaign.
    for (int i = 0; i <= int(secondJoined_); ++i) {
        const auto& s = snakes[i];
        const auto& t = s.target;
        out << s.p.x << ' ' << s.p.z << ' ' << s.yaw << ' ' << s.lift << ' ' << s.energy << ' ' << s.tired
            << ' ' << s.hp << ' ' << s.down << ' ' << s.cooldown << ' ' << int(t.kind) << ' ' << t.region
            << ' ' << t.index << ' ' << t.p.x << ' ' << t.p.z << '\n';
    }
    bool written = writeTimers(out, sparks) && writeTimers(out, hunters);
    out << buildings << ' ' << chorus << '\n';
    for (int t : best)
        out << t << ' ';
    out << '\n';
    for (int i = 0; i <= int(secondJoined_); ++i) {
        const auto& s = snakes[i];
        out << s.spirit << ' ' << s.recharge << ' ' << (s.target.kind == RangeGoal::Song ? s.race : 0)
            << '\n';
    }
    out << wonders << '\n';
    for (int n : dragonStars)
        out << n << ' ';
    out << dragonForm[0] << ' ' << dragonForm[1] << '\n';
    out.close();
    std::error_code ec;
    if (written && out) {
        // Retain the original journal when the player first upgrades from v10 through v12.
        // Older builds cannot read the new fields. Never overwrite a backup.
        std::ifstream original(dir / File);
        std::string magic;
        int version;
        if ((original >> magic >> version) && magic == "EVERCOIL" && version >= 1 && version <= 3) {
            std::filesystem::copy_file(dir / File, dir / ("evercoil-v" + std::to_string(version) + ".txt"),
                std::filesystem::copy_options::skip_existing, ec);
            if (ec) {
                std::filesystem::remove(tmp, ec);
                return false;
            }
        }
        original.close();
        std::filesystem::rename(tmp, dir / File, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}

std::optional<Evercoil> Evercoil::load(const std::filesystem::path& dir, int party)
{
    std::ifstream in(dir / File);
    in.imbue(std::locale::classic());
    std::string magic;
    int version;
    if (!(in >> magic >> version) || magic != "EVERCOIL" || (version < 1 || version > 4)) return { };
    Evercoil g;
    if (!(in >> g.visited >> g.beacons >> g.relics >> g.dust >> g.defeated >> g.bossHp >> g.elapsed))
        return { };
    g.won = g.bossHp == 0;
    for (auto& bits : g.rescued)
        if (!(in >> bits)) return { };
    for (auto& n : g.level)
        if (!(in >> n)) return { };
    if (!(in >> g.secondJoined_) || !valid(g)) return { };
    for (int i = 0; i <= int(g.secondJoined_); ++i) {
        auto& s = g.snakes[i];
        auto& t = s.target;
        int kind;
        if (!(in >> s.p.x >> s.p.z >> s.yaw >> s.lift >> s.energy >> s.tired >> s.hp >> s.down >> s.cooldown
                >> kind >> t.region >> t.index >> t.p.x >> t.p.z)
            || kind < 0 || kind > int(version == 1 ? RangeGoal::Pin : RangeGoal::Song))
            return { };
        t.kind = RangeGoal(kind);
        if (!validSnake(s, g.maxHp()) || (version < 3 && s.lift > CruiseHeight)) return { };
        auto expected = location(t.kind, t.region, t.index, t.p);
        if (t.p.x != expected.p.x || t.p.z != expected.p.z) return { };
        t = expected;
        s.p = raised(s.p, s.lift + .5f);
        g.path_[i].clear();
        g.trail(i);
    }
    if (!readTimers(in, g.sparks) || !readTimers(in, g.hunters)) return { };
    if (version >= 2) {
        if (!(in >> g.buildings >> g.chorus)) return { };
        for (int& t : g.best)
            if (!(in >> t)) return { };
        for (int i = 0; i <= int(g.secondJoined_); ++i) {
            auto& s = g.snakes[i];
            if (!(in >> s.spirit >> s.recharge >> s.race)) return { };
            if ((s.target.kind != RangeGoal::Song || !s.target.index) && s.race != 0) return { };
        }
        if (version >= 3 && !(in >> g.wonders)) return { };
        if (version == 4) {
            for (int& n : g.dragonStars)
                if (!(in >> n)) return { };
            if (!(in >> g.dragonForm[0] >> g.dragonForm[1])) return { };
        }
        if (!valid(g)) return { };
    }
    in >> std::ws;
    if (!in.eof()) return { };
    g.setPlayers(party);
    if (!pending(g, g.snakes[0].target)) g.choose(0);
    return g;
}
} // namespace snakecraft::wild
