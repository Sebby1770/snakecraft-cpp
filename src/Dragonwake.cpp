#include "Dragonwake.hpp"
namespace snakecraft::wild {
void DragonFlight::begin(int dragon, int count, bool gentle)
{
    *this = DragonFlight { };
    kind = std::clamp(dragon, 0, DragonCount - 1);
    players = std::clamp(count, 1, 2);
    assist = gentle;
    goal = seals = Dragons[kind].seals + (players == 2 ? 4 : 0);
    life = maxLife = (players == 2 ? 8 : 5) + (assist ? 3 : 0);
    if (players == 2) {
        pilots[0].lane = 1;
        pilots[0].x = 1;
        pilots[1].lane = 3;
        pilots[1].x = 3;
    }
    sendWave();
}
void DragonFlight::steer(int player, int direction)
{
    if (player < 0 || player >= players || done()) return;
    auto& p = pilots[player];
    p.lane = std::clamp(p.lane + std::clamp(direction, -4, 4), 0, LaneCount - 1);
}
void DragonFlight::breakSeal(int player, int amount)
{
    auto& pilot = pilots[player];
    pilot.strikes += std::min(amount, seals);
    seals = std::max(0, seals - amount);
    hit = .52f;
    effects.push_back({ player, pilot.lane, ClashCue::Bolt });
    if (!seals) effects.push_back({ player, pilot.lane, ClashCue::Win });
}
bool DragonFlight::pulse(int player)
{
    if (player < 0 || player >= players || done()) return false;
    auto& pilot = pilots[player];
    if (pilot.reload > 0) return false;
    pilot.reload = 2.6f;
    pilot.shield = assist ? .92f : .62f;
    effects.push_back({ player, pilot.lane, ClashCue::Shield });
    if (pilot.charge) {
        int power = pilot.charge;
        pilot.charge = 0;
        breakSeal(player, power);
    }
    return true;
}
void DragonFlight::sendWave()
{
    // Each column contains at most one object in a wave. Teach collection
    // first. Later patterns deliberately leave a route through every wall.
    static constexpr int path[DragonCount][12]
        = { { 2, 1, 0, 1, 3, 4, 3, 2, 0, 2, 4, 2 }, { 2, 3, 4, 2, 0, 1, 3, 1, 0, 2, 3, 4 },
              { 2, 1, 0, 1, 2, 3, 4, 3, 2, 1, 3, 2 }, { 2, 3, 1, 2, 0, 1, 3, 4, 2, 3, 1, 0 } };
    int n = wave++, phase = n % 12;
    int gold = path[kind][phase];
    if ((n / 12) % 2) gold = 4 - gold;
    if (!n && players == 2) gold = 1;
    int second = gold == 2 ? (n % 2 ? 0 : 4) : 4 - gold;
    for (int lane = 0; lane < LaneCount; ++lane) {
        SkyObject type = SkyObject::Spike;
        bool danger = false;
        switch (kind) {
        case 0: danger = n % 3 == 0 || lane == (n + 1) % 5 || lane == 2; break;
        case 1: danger = (lane + n) % 2 == 0 || lane == 2 || n % 5 == 0; break;
        case 2: danger = std::abs(lane - std::abs(n % 8 - 4)) <= 1 || n % 4 == 0; break;
        case 3: danger = std::abs(lane - 2) >= 2 - n % 3 || n % 4 == 1; break;
        }
        if (lane == gold || (players == 2 && lane == second))
            type = SkyObject::Star;
        else if (!n)
            continue;
        else if (n % 6 == 5 && lane == (players == 2 ? (gold == 2 ? 1 : 2) : second))
            type = SkyObject::Heart;
        else if (!danger)
            continue;
        drops.push_back({ type, lane, CrossingTime });
    }
    nextWave = 1.79f - .14f * kind - .37f * progress();
}
void DragonFlight::collide(const SkyDrop& item)
{
    // A pickup belongs to the nearest pilot, with ties favouring the
    // emptier quiver. A hazard can reach either pilot, but costs one heart.
    int owner = -1;
    float closest = 1.f;
    for (int i = 0; i < players; ++i) {
        auto& p = pilots[i];
        // A pilot on the boundary can collect or take damage, never both.
        if (std::lround(p.x) != item.lane) continue;
        float gap = std::abs(p.x - item.lane);
        if (gap < closest || (owner >= 0 && gap == closest && p.charge < pilots[owner].charge)) {
            owner = i;
            closest = gap;
        }
    }
    if (owner < 0) return;
    auto& p = pilots[owner];
    auto cue = [&](ClashCue e) { effects.push_back({ owner, item.lane, e }); };
    if (item.type == SkyObject::Star) {
        ++p.catches;
        p.glow = .52f;
        p.charge = std::min(3, p.charge + 1);
        cue(ClashCue::Star);
        if (assist) pulse(owner);
    } else if (item.type == SkyObject::Heart) {
        life = std::min(life + 1, maxLife);
        cue(ClashCue::Heart);
    } else if (p.shield > 0) {
        ++deflected;
        cue(ClashCue::Counter);
        breakSeal(owner, 1);
    } else if (!p.hurt) {
        --life;
        p.hurt = 1;
        impact = .36f;
        cue(life ? ClashCue::Impact : ClashCue::Loss);
    }
}
void DragonFlight::tick(float dt)
{
    auto decay = [&](float& timer) { timer = std::max(0.f, timer - dt); };
    time = std::min(Limit, time + dt);
    decay(hit);
    decay(impact);
    for (int i = 0; i < players; ++i) {
        auto& p = pilots[i];
        float distance = p.lane - p.x;
        p.x += std::clamp(distance, -dt * 7, dt * 7);
        p.bank += (std::clamp(distance * 3, -1.f, 1.f) - p.bank) * dt * 16;
        decay(p.shield);
        decay(p.reload);
        decay(p.hurt);
        decay(p.glow);
        if (assist && p.charge && !p.reload) pulse(i);
        if (won()) return;
    }
    for (auto& item : drops) {
        item.remaining -= dt;
        if (item.remaining <= 0) collide(item);
        if (won() || !life) return;
    }
    std::erase_if(drops, [](auto& v) { return v.remaining <= 0; });
    if (time >= Limit) {
        effects.push_back({ 0, 2, ClashCue::Loss });
        return;
    }
    nextWave -= dt;
    if (nextWave <= 0) sendWave();
}
void DragonFlight::step(float seconds)
{
    if (done() || !std::isfinite(seconds) || seconds <= 0) return;
    float duration = std::min(1.f, seconds) * (assist ? .74f : 1);
    int steps = std::max(1, int(std::ceil(duration * 120)));
    float dt = duration / steps;
    for (int n = 0; n < steps && !done(); ++n) {
        for (auto& fx : effects)
            fx.age += dt;
        std::erase_if(effects, [](auto& e) { return e.age > .9f; });
        tick(dt);
    }
}
int DragonFlight::medals() const
{
    if (!won()) return 0;
    if (assist) return 1;
    return 1 + (life == maxLife) + (time <= 36);
}
} // namespace snakecraft::wild
