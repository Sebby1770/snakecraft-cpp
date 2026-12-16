#include "Tidebound.hpp"
#include <fstream>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr const char* Slot = "tidebound.txt";
constexpr Vec3 Upward { 0, 1, 0 };
constexpr Vec3 Pearls[3][3] { { { -6, 3, 13 }, { 18, 8, -4 }, { -13, 4, -18 } },
    { { 8, 9, 12 }, { -19, 5, -10 }, { 14, 3, -16 } }, { { 12, 4, 9 }, { -16, 9, 1 }, { 0, 5, -21 } } };

float planar(Vec3 a)
{
    return std::hypot(a.x, a.z);
}

bool valid(const TideLog& log)
{
    return log.pearls <= 511 && log.endings <= 3 && log.unlocked >= 0 && log.unlocked <= 2
        && (!log.endings || log.unlocked == 2)
        && std::all_of(log.scores.begin(), log.scores.end(), [](int s) { return s >= 0; })
        && std::all_of(log.best.begin(), log.best.end(), [](int t) { return t >= 0 && t <= 8640000; });
}
}

TideLog TideLog::load(const std::filesystem::path& folder)
{
    std::ifstream in(folder / Slot);
    int version;
    TideLog log;
    if (!(in >> version >> log.pearls >> log.endings >> log.unlocked >> log.companion) || version != 1)
        return { };
    for (auto& time : log.best)
        if (!(in >> time)) return { };
    for (auto& score : log.scores)
        if (!(in >> score)) return { };
    in >> std::ws;
    return in.eof() && valid(log) ? log : TideLog { };
}

bool TideLog::save(const std::filesystem::path& folder) const
{
    if (!valid(*this)) return false;
    auto path = folder / Slot;
    auto temp = folder / ("tide-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(temp);
    if (!out) return false;
    out << "1 " << pearls << ' ' << endings << ' ' << unlocked << ' ' << companion;
    for (int time : best)
        out << ' ' << time;
    for (int score : scores)
        out << ' ' << score;
    out << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(temp, path, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(temp, ec);
    return false;
}

Dive::Dive(int sea, unsigned treasures, bool shallows, bool wander)
    : zone(std::clamp(sea, 0, 2))
    , pearls(treasures & 511u)
    , high(zone == 2 && shallows)
    , freeSwim(wander)
{
    if (zone == 0)
        route = { { 0, 5, 10 }, { 10, 8, 3 }, { -10, 3, 0 }, { 0, 4, -10 } };
    else if (zone == 1)
        route = { { -4, 4, 9 }, { -8, 8, -6 }, { 8, 3, -10 }, { 16, 7, 4 }, { 0, 5, 0 } };
    else {
        route = { { 0, 5, 11 }, { 9, 7, 4 }, { 18, 9, -4 }, { 12, 8, -16 }, { 1, 6, -17 }, { -10, 8, -20 },
            { -18, 10, -8 }, { -12, 8, 5 }, { 0, 6, 0 }, { 0, 5, -11 } };
        if (!high) {
            for (auto& p : route) {
                p.x = -p.x;
                p.y = std::max(2.6f, 11.f - p.y);
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        treasure[i] = Pearls[zone][i];
        friends[i] = zone == 0 && !freeSwim ? route[i] : Vec3 { 1.92f, 5.55f, 21.9f };
    }
    vents = { Vec3 { 5, 0, 5 }, Vec3 { -12, 0, 10 }, Vec3 { 1, 0, -13 } };
    for (int i = 0; i < 17; ++i)
        body.push_back({ 0, 5, 21 + .44f * i });
    air = capacity();
    seeking = freeSwim && nearestPearl() >= 0;
    drift();
}

int Dive::nearestPearl() const
{
    int best = -1;
    for (int i = 0; i < 3; ++i)
        if (!found(i) && (best < 0 || distance(head(), treasure[i]) < distance(head(), treasure[best])))
            best = i;
    return best;
}

Vec3 Dive::target() const
{
    if (hunt) return hunt->fruit[hunt->nearest(head())];
    int pearl = seeking ? nearestPearl() : -1;
    return pearl >= 0 ? treasure[pearl] : route[goal];
}

// A chain of fixed-length links lets the snake turn vertically and hover without collapsing its tail.
void Dive::swim(float dt, Swim in)
{
    auto delta = target() - head();
    float turn = float(in.right) - float(in.left);
    float climb = float(in.rise) - float(in.sink);
    float pace = in.fast ? 8.6f : 5.4f;
    if (!hunt && in.guide && !turn && (!freeSwim || seeking)) {
        float error = std::remainder(std::atan2(delta.x, -delta.z) - yaw, 2 * Pi);
        turn = std::clamp(error * 2.6f, -1.f, 1.f);
        if (!climb) climb = std::clamp(delta.y * .65f, -1.f, 1.f);
        pace *= std::clamp(1.5f - std::abs(error), 0.f, 1.f);
        if (planar(delta) < 1.4f || (!seeking && zone == 1 && gap() < reach() * .72f)) pace = 0;
        if (planar(delta) < 1.1f) turn = 0;
    }
    if (in.dash && dashCooldown <= 0) {
        surge = .37f;
        dashCooldown = 2.5f;
        events.push_back(TideEvent::Boost);
    }
    yaw = std::remainder(yaw + 2.95f * turn * dt, 2 * Pi);
    speed += ((in.brake ? 0 : surge > 0 ? 15.5f : pace) - speed) * (1 - std::exp(-10 * dt));
    lift += (climb * 5.8f - lift) * (1 - std::exp(-9 * dt));
    auto& p = body.front();
    p += (forward(yaw) * speed + Upward * lift) * dt;
    p.y = std::clamp(p.y, 1.4f, 12.f);
    if (float r = planar(p); r > 32.f) {
        p.x *= 32.f / r;
        p.z *= 32.f / r;
    }
    for (int i = 1; i < int(body.size()); ++i) {
        auto v = body[i] - body[i - 1];
        if (i <= 3) v -= forward(yaw) * ((4 - i) * .91f * dt);
        body[i] = body[i - 1] + normalized(v) * .44f;
    }
    for (int i = 0; i < 3; ++i) {
        if (zone == 0 && goal <= i && !freeSwim) continue;
        float offset = i == 2 ? 0 : (i ? -1 : 1) * 1.92f;
        auto dest = p + forward(yaw + Pi / 2) * offset - forward(yaw) * (i == 2 ? 2.35f : .9f)
            + Upward * (i == 2 ? 1.2f : .55f);
        friends[i] += (dest - friends[i]) * (1 - std::exp(-3.1f * dt));
    }
}

void Dive::drift()
{
    constexpr Vec3 shoal[] = { { 6, 6, 6 }, { -6, 4, -2 }, { 10, 6, -13 }, { -14, 5, 12 }, { 0, 4, 3 },
        { -8, 7, -11 }, { -16, 5, -5 }, { 15, 7, -7 } };
    for (int i = 0; i < jellyCount(); ++i) {
        float t = seconds * (.61f + i * .032f) + i * 3.7f;
        jellies[i] = shoal[i] + Vec3 { 2.9f * std::sin(t), 1.75f * std::cos(t * 1.46f), 1.7f * std::cos(t) };
    }
}

void Dive::tick(float dt, Swim in)
{
    auto decay = [dt](float& v) { v = std::max(0.f, v - dt); };
    seconds += dt;
    decay(hurt);
    decay(dashCooldown);
    decay(surge);
    decay(cooldown);
    decay(pulse);
    decay(flash);
    drift();
    swim(dt, in);
    if (in.ping && !cooldown) {
        origin = head();
        pulse = .8f;
        cooldown = reach() > 5 ? 1.3f : 2.2f;
        events.push_back(TideEvent::Sonar);
    }
    bool jellyHit = false;
    for (int i = 0; i < jellyCount(); ++i) {
        decay(stunned[i]);
        if (pulse && distance(origin, jellies[i]) < reach() + 1) stunned[i] = 3.5f;
        if (freeSwim || hurt || stunned[i] || surge || distance(head(), jellies[i]) > 1.65f) continue;
        hurt = 2.4f;
        ++stings;
        jellyHit = true;
        if (!hunt) air -= 21;
        events.push_back(TideEvent::Sting);
    }
    if (hunt) {
        auto& h = *hunt;
        int eaten = h.eaten;
        bool calm = h.anger == 0;
        h.tick(dt, head(), forward(yaw) * speed + Upward * lift, surge > 0, pulse > 0, origin, reach(),
            jellyHit);
        if (calm && h.anger > 0) events.push_back(TideEvent::Charge);
        if (h.hit) {
            hurt = 1.25f;
            events.push_back(TideEvent::Shark);
        }
        if (h.eaten > eaten) {
            flash = .82f;
            glow = head();
            if (body.size() < 40) body.push_back(body.back() * 2 - body[body.size() - 2]);
            events.push_back(TideEvent::Apple);
        }
        if (h.remaining <= 0) {
            state = DiveState::Stranded;
            events.push_back(TideEvent::Out);
        }
        return;
    }
    for (int i = 0; i < 3; ++i) {
        if (found(i) || distance(head(), treasure[i]) > 1.8f) continue;
        pearls |= 1u << (zone * 3 + i);
        if (nearestPearl() < 0) seeking = false;
        glow = treasure[i];
        flash = .95f;
        air = capacity();
        events.push_back(TideEvent::Pearl);
    }
    bool refill = head().y > 11.4f;
    for (auto v : vents)
        refill |= planar(head() - v) < 1.95f;
    if (refill && !refilling_ && air < capacity() - 10) events.push_back(TideEvent::Refill);
    refilling_ = refill;
    air = std::clamp(air + dt * (refill ? 53.f : -1.8f), 0.f, capacity());
    if (freeSwim) {
        air = capacity();
        return;
    }
    if (!low_ && air < 24) events.push_back(TideEvent::Low);
    low_ = air < 24;
    if (!air) {
        state = DiveState::Stranded;
        events.push_back(TideEvent::Out);
        return;
    }
    if (zone == 1) {
        if (!pulse || distance(origin, route[goal]) > reach()) return;
    } else if (distance(head(), route[goal]) > (zone == 2 ? 2.45f : 2.15f))
        return;

    glow = route[goal];
    flash = .8f;
    air = std::min(capacity(), air + 8);
    if (atExit()) {
        state = DiveState::Clear;
        events.push_back(TideEvent::Won);
        return;
    }
    if (zone == 2) {
        surge = .28f;
        dashCooldown = 0;
    }
    events.push_back(zone == 0 ? TideEvent::Rescue : zone == 1 ? TideEvent::Echo : TideEvent::Ring);
    ++goal;
}

void Dive::step(float dt, Swim in)
{
    events.clear();
    if (!(dt > 0) || !std::isfinite(dt) || state != DiveState::Swimming) return;
    if (!started
        && !(in.fast || in.left || in.right || in.rise || in.sink || in.guide || in.ping || in.dash
            || in.brake))
        return;
    started = true;
    dt = std::min(dt, 1.f);
    int steps = int(std::ceil(dt * 120));
    for (int i = 0; i < steps && state == DiveState::Swimming; ++i) {
        tick(dt / steps, in);
        in.dash = in.ping = false;
    }
}

bool Dive::finish(TideLog& log) const
{
    if (hunt) {
        if (state != DiveState::Stranded || hunt->score <= log.scores[zone]) return false;
        log.scores[zone] = hunt->score;
        return true;
    }
    if (state != DiveState::Clear || freeSwim) return false;
    log.pearls |= pearls;
    log.unlocked = std::max(log.unlocked, std::min(zone + 1, 2));
    if (zone == 2) log.endings |= high ? 2u : 1u;
    auto& best = log.best[zone + int(high)];
    int time = int(std::clamp(std::round(seconds * 100), 1.f, 8640000.f));
    if (best && time >= best) return false;
    best = time;
    return true;
}
} // namespace snakecraft::wild
