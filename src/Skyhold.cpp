#include "Skyhold.hpp"
#include <fstream>
#include <iomanip>
#include <numeric>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr Vec3 above { 0, 1, 0 };
constexpr auto file = "skyhold.txt";
float flat(Vec3 v)
{
    return std::hypot(v.x, v.z);
}
int total(int i)
{
    if (i == 0 || i == 9) return 1;
    if (Trials[i] == SkyTrial::Rings) return i == 1 ? 5 : i == 4 ? 7 : 9;
    if (Trials[i] == SkyTrial::Sparks) return 5;
    return i == 2 ? 2 : i == 5 ? 3 : 4;
}
bool valid(const SkyLedger& l)
{
    if ((l.freed & ~Fleet) || l.chests > 1023 || l.endings > 3 || (l.endings && l.freed != Fleet)
        || l.wood < 0 || l.gems < 0 || l.wood > 9999 || l.gems > 9999 || l.record < 0
        || !std::isfinite(l.clock) || l.clock < 0 || l.clock >= 180)
        return false;
    for (auto v : l.levels)
        if (v < 0 || v > 2) return false;
    for (int i = 0; i < 10; ++i)
        if (l.progress[i] < 0 || l.progress[i] >= total(i)) return false;
    for (auto v : l.respawn)
        if (!std::isfinite(v) || v < 0 || v > 60) return false;
    return true;
}
void supply(SkyLedger& l, int wood, int gems)
{
    l.wood = std::min(9999, l.wood + wood);
    l.gems = std::min(9999, l.gems + gems);
}
}

int SkyLedger::rank() const
{
    return std::accumulate(levels.begin(), levels.end(), 0);
}
bool SkyLedger::build(int i)
{
    if (i < 0 || i >= 6 || levels[i] >= 2) return false;
    auto price = Districts[i];
    int cost = 1 + levels[i];
    if (wood < cost * price.wood || gems < cost * price.gems) return false;
    wood -= cost * price.wood;
    gems -= cost * price.gems;
    ++levels[i];
    return true;
}

bool SkyLedger::save(const std::filesystem::path& dir) const
{
    if (!valid(*this)) return false;
    auto scratch = dir / ("skyhold-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(scratch);
    if (!out) return false;
    out << "SKYHOLD 1 " << freed << ' ' << chests << ' ' << endings << ' ' << wood << ' ' << gems << ' '
        << record << ' ' << std::setprecision(9) << clock << '\n';
    auto write = [&](const auto& values) {
        for (auto v : values)
            out << v << ' ';
        out << '\n';
    };
    write(levels);
    write(progress);
    write(respawn);
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(scratch, dir / file, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(scratch, ec);
    return false;
}

std::optional<SkyLedger> SkyLedger::load(const std::filesystem::path& dir)
{
    SkyLedger l;
    std::ifstream in(dir / file);
    std::string tag;
    int version;
    if (!(in >> tag >> version >> l.freed >> l.chests >> l.endings >> l.wood >> l.gems >> l.record >> l.clock)
        || tag != "SKYHOLD" || version != 1)
        return { };
    for (auto& v : l.levels)
        if (!(in >> v)) return { };
    for (auto& v : l.progress)
        if (!(in >> v)) return { };
    for (auto& v : l.respawn)
        if (!(in >> v)) return { };
    in >> std::ws;
    if (!in.eof() || !valid(l)) return { };
    return l;
}

Skyhold::Skyhold(SkyLedger journal, bool defense)
    : log(journal)
    , patrol(defense)
{
    next();
    warpTo(0);
    if (patrol) patrolWave();
}

void Skyhold::next()
{
    target = 9;
    // A suggested loop. The chart allows the eight rescues in any order.
    for (int i : { 1, 2, 4, 5, 6, 7, 8, 3 })
        if (!log.safe(i)) {
            target = i;
            break;
        }
    if (log.endings) target = 0;
    hunting = false;
}

void Skyhold::warpTo(int i)
{
    region = -1;
    enemies.clear();
    shots.clear();
    hp = maxHp();
    yaw = 0;
    lift = speed = guard = boost = shield = hurt = dash = cooldown = ringTime = flash = 0;
    started = false;
    auto spawn = Isles[i].pos + Vec3 { 0, 5, 9 };
    auto delta = Isles[target].pos - spawn;
    yaw = std::atan2(delta.x, -delta.z);
    body.clear();
    for (int j = 0; j < 17 + log.residents() * 2; ++j)
        body.push_back(spawn - forward(yaw) * (.44f * j));
}
bool Skyhold::select(int i, bool warp)
{
    if (i < 0 || i > 9 || patrol || state != SkyState::Flying || (i == 9 && log.freed != Fleet)) return false;
    if (warp && !log.safe(i)) return false;
    hunting = false;
    if (!warp && i == 9 && region == 9 && enemies.empty()) region = -1;
    if (!warp)
        target = i;
    else
        warpTo(i);
    return true;
}
void Skyhold::resume()
{
    if (state != SkyState::Saved) return;
    state = SkyState::Flying;
    hp = maxHp();
    started = false;
    speed = lift = 0;
    next();
}
void Skyhold::revive()
{
    if (state != SkyState::Down) return;
    state = SkyState::Flying;
    warpTo(0);
}
void Skyhold::conclude(bool freeDragon)
{
    if (state != SkyState::Choice) return;
    log.endings |= freeDragon ? 2u : 1u;
    supply(log, 12, 7);
    state = SkyState::Saved;
}
void Skyhold::patrolWave()
{
    target = 0;
    warpTo(0);
    region = 0;
    for (int j = 0; j < (wave % 5 == 0 ? 1 : std::min(7, wave + 1)); ++j) {
        int type = wave % 5 == 0 ? 3 : (j + wave - 1) % 3;
        int life = type == 3 ? 22 + wave : 2 + type + wave / 3;
        enemies.push_back({ Isles[0].pos + forward(j * 2.4f) * 12 + above * (6.f + 2 * (j % 3)), type, life,
            life, 0, 1.8f + j * .33f, 0, j * 2.4f });
    }
    phase_ = 0;
}
void Skyhold::boon(int choice)
{
    if (state != SkyState::Reward || choice < 0 || choice > 2) return;
    if (choice == 0) ++power;
    if (choice == 1) ++armor;
    if (choice == 2) ++haste;
    ++wave;
    state = SkyState::Flying;
    patrolWave();
}

int Skyhold::count(int i) const
{
    return total(i);
}
int Skyhold::phase() const
{
    if (!isBoss()) return 0;
    auto& e = enemies.front();
    return e.hp * 3 > e.maxHp * 2 ? 1 : e.hp * 3 > e.maxHp ? 2 : 3;
}

float Skyhold::night() const
{
    return std::clamp(-std::cos(log.clock * Pi / 90) * 2.6f, 0.f, 1.f);
}
float Skyhold::dusk() const
{
    return std::max(0.f, 1.f - std::abs(std::cos(log.clock * Pi / 90)) * 3.2f);
}

int Skyhold::current() const
{
    for (int i = 0; i < int(Isles.size()); ++i) {
        Vec3 delta = head() - Isles[i].pos;
        if (flat(delta) < Isles[i].radius + 5 && delta.y < 24 && delta.y > -6) return i;
    }
    return -1;
}

float Skyhold::floor(Vec3 p)
{
    // Lift the snake over each approaching cliff, even when diving at dash speed.
    float low = -4;
    for (const auto& island : Isles) {
        float gap = flat(p - island.pos) - island.radius;
        if (gap < 7) low = std::max(low, island.pos.y + .84f - std::max(0.f, gap) * .58f);
    }
    return low;
}

Vec3 Skyhold::crate(int index)
{
    int i = index / 3;
    return Isles[i].pos + forward(index * 2.09f + .34f * i + 1.f) * (Isles[i].radius * (i ? .45f : .24f))
        + above * (2.15f + index % 3);
}
Vec3 Skyhold::chest(int i)
{
    return Isles[i].pos + forward(i * 2.33f + 2.09f) * (.73f * Isles[i].radius)
        + above * (i % 2 ? 9.5f : 4.5f);
}
Vec3 Skyhold::marker(int i, int index) const
{
    if (!i || Trials[i] == SkyTrial::Battle || i == 9) return Isles[i].pos + above * 5.5f;
    float a = index * (i == 4 ? -1.33f : i == 1 ? 1.18f : 1.71f) + 2.86f + .51f * i;
    return Isles[i].pos + forward(a) * (Isles[i].radius * .57f) + above * (3.f + (index * 5 + i) % 9);
}
int Skyhold::aim() const
{
    int best = -1;
    float gap = range();
    for (int i = 0; i < int(enemies.size()); ++i) {
        float d = distance(head(), enemies[i].p);
        if (d < gap) {
            gap = d;
            best = i;
        }
    }
    return best;
}

Vec3 Skyhold::destination() const
{
    if ((patrol || target == region) && !enemies.empty()) {
        int i = aim();
        return enemies[std::max(0, i)].p;
    }
    if (hunting) return chest(target);
    if (!log.safe(target) && (Trials[target] == SkyTrial::Rings || Trials[target] == SkyTrial::Sparks))
        return marker(target, log.progress[target]);
    return Isles[target].pos + above * 6;
}

void Skyhold::fly(float dt, Pilot in)
{
    auto delta = destination() - head();
    float turn = float(in.right) - float(in.left);
    float climb = float(in.rise) - float(in.sink);
    float pace = (in.fast ? 16.5f : 10.f) + log.levels[1] * 1.4f;
    if (in.guide && !turn) {
        float error = std::remainder(std::atan2(delta.x, -delta.z) - yaw, 2 * Pi);
        turn = std::clamp(error * 2.8f, -1.f, 1.f);
        pace *= std::clamp(1.5f - std::abs(error), 0.f, 1.f);
        if (!climb) climb = std::clamp(.5f * delta.y, -1.f, 1.f);
        if (flat(delta) < 1.65f || ((!enemies.empty() && (patrol || region == target)) && flat(delta) < 12))
            pace = 0;
        if (flat(delta) < 1.12f) turn = 0;
    }
    if (in.dash && !boost) {
        dash = .4f;
        boost = std::max(.75f, 2.6f - .31f * log.levels[1] - .2f * haste);
        events.push_back(SkyEvent::Dash);
    }
    yaw = std::remainder(yaw + turn * dt * 2.94f, 2 * Pi);
    speed += ((in.brake ? 0 : dash ? 30 : pace) - speed) * (1 - std::exp(-dt * 11));
    lift += (climb * 10.2f - lift) * (1 - std::exp(-dt * 8));
    auto& p = body.front();
    p += (forward(yaw) * speed + above * lift) * dt;
    if (float r = flat(p); r > 138) {
        p.x *= 138 / r;
        p.z *= 138 / r;
    }
    p.y = std::clamp(p.y, floor(p), 35.f);
    for (int j = 1; j < int(body.size()); ++j) {
        auto v = body[j] - body[j - 1];
        if (j < 4) v -= forward(yaw) * ((4 - j) * 1.02f * dt);
        body[j] = body[j - 1] + normalized(v) * .44f;
        body[j].y = std::max(body[j].y, floor(body[j]) - .13f);
    }
}

void Skyhold::enter(int i)
{
    enemies.clear();
    shots.clear();
    region = i;
    phase_ = 0;
    if (i < 0) return;
    events.push_back(SkyEvent::Arrival);
    if (!i || (i != 9 && log.safe(i))) return;
    if (i == 9) {
        if (log.freed != Fleet) {
            events.push_back(SkyEvent::Blocked);
            return;
        }
        if (target != 9) return;
        events.push_back(SkyEvent::Dragon);
        enemies.push_back({ Isles[9].pos + above * 7, 3, 56, 56, 0, 2.5f });
    } else if (Trials[i] == SkyTrial::Battle) {
        for (int j = log.progress[i]; j < total(i); ++j) {
            float a = 2 * Pi * j / total(i);
            int kind = (i + j) % 3, life = 3 + kind;
            enemies.push_back({ Isles[i].pos + forward(a) * 10 + above * (6.f + j), kind, life, life, 0,
                1.8f + j * .56f, 0, a });
        }
    }
}

void Skyhold::attack(Raider& e)
{
    int stage = phase();
    Vec3 dir = normalized(head() - e.p);
    Vec3 lateral = normalized(cross(dir, above));
    if (length(lateral) < .1f) lateral = forward(yaw + Pi / 2);
    auto launch = [&](Vec3 v, float velocity) {
        shots.push_back({ e.p + dir * (e.dragon() ? 2.2f : 1.12f), normalized(v) * velocity, 3.1f, 1, true });
    };
    launch(dir, e.dragon() ? 11.f + stage : 8.5f + e.type * 1.3f);
    if (e.type == 1 || stage >= 2)
        for (int sign : { -1, 1 })
            launch(dir + lateral * (.39f * sign), 10.f);
    if (stage == 3)
        for (int sign : { -1, 1 })
            launch(dir + above * (.44f * sign), 12.f);
    if (e.type == 2) launch(dir * .8f + forward(yaw) * (speed * .03f) + above * (lift * .03f), 12.f);
    e.timer = e.dragon() ? 2.35f - .34f * stage : 3.6f - .36f * e.type;
    events.push_back(SkyEvent::Attack);
}

void Skyhold::combat(float dt, bool fire)
{
    if (enemies.empty()) return;
    bool boss = isBoss();
    int stage = phase();
    if (stage != phase_) {
        if (stage > 1) events.push_back(SkyEvent::Fury);
        phase_ = stage;
    }
    for (auto& e : enemies) {
        e.hurt = std::max(0.f, e.hurt - dt);
        float a = e.phase + elapsed * (boss ? .32f : .48f + .04f * e.type);
        Vec3 orbit =
            Isles[region].pos + forward(a) * (boss ? 8.f : 10.f) + above * (7 + 2.5f * std::sin(a * 2.4f));
        if (patrol && distance(head(), Isles[0].pos) > 19) orbit += head() - Isles[0].pos - above * 4;
        if (e.warning() == 0) e.p += (orbit - e.p) * (1 - std::exp(-dt * 1.85f));
        e.p.y = std::max(e.p.y, floor(e.p) + 1.4f);
        auto delta = head() - e.p;
        e.yaw = std::atan2(delta.x, -delta.z);
        e.timer -= dt;
        if (e.timer <= 0) attack(e);
    }
    int lock = aim();
    if (lock >= 0) {
        auto shoot = [&](Vec3 pos, int damage) {
            auto dir = normalized(enemies[lock].p - pos);
            shots.push_back({ pos + dir * .72f, dir * 38, 1.34f, damage, false });
        };
        if (fire && cooldown <= 0) {
            shoot(head() + above * .35f, 1 + power + log.levels[0]);
            cooldown = std::max(.15f, .44f - .045f * haste);
            events.push_back(SkyEvent::Fire);
        }
        if (log.levels[4] && !ally_) {
            shoot(head() + forward(yaw + 1.57f) * 2.5f + above * 1.7f, log.levels[4]);
            ally_ = 1.13f;
        }
    }
    for (auto& shot : shots) {
        shot.life -= dt;
        shot.p += shot.velocity * dt;
        if (shot.hostile) {
            float gap = distance(shot.p, head());
            if (shield && gap < 3.3f) {
                shot.hostile = false;
                shot.velocity = normalized(enemies.front().p - shot.p) * 36;
                shot.damage = 3;
                shot.life = 1.4f;
                events.push_back(SkyEvent::Reflected);
            } else if (gap < 1.1f) {
                shot.life = 0;
                if (!hurt && !dash) {
                    hurt = 1.12f;
                    --hp;
                    events.push_back(SkyEvent::Hit);
                    if (!hp) break;
                }
            }
        } else {
            for (auto& e : enemies) {
                if (e.hp <= 0 || distance(shot.p, e.p) > (e.dragon() ? 3.2f : 1.66f)) continue;
                shot.life = 0;
                e.hp -= shot.damage;
                e.hurt = .16f;
                if (e.hp <= 0) {
                    burst = e.p;
                    flash = .8f;
                    events.push_back(SkyEvent::Destroy);
                    if (patrol)
                        score += boss ? 1000 : 100 * (1 + e.type);
                    else if (!boss)
                        ++log.progress[region];
                }
                break;
            }
        }
    }
    std::erase_if(shots, [](auto& s) { return s.life <= 0; });
    std::erase_if(enemies, [](auto& e) { return e.hp <= 0; });
    if (enemies.empty())
        complete();
    else if (!hp) {
        shots.clear();
        state = patrol ? SkyState::Over : SkyState::Down;
        if (patrol) log.record = std::max(score, log.record);
    }
}

void Skyhold::complete()
{
    shots.clear();
    ringTime = 0;
    if (patrol) {
        score += 50 * wave;
        log.record = std::max(score, log.record);
        state = SkyState::Reward;
    } else if (region == 9)
        state = SkyState::Choice;
    else {
        log.progress[region] = 0;
        log.freed |= 1u << region;
        supply(log, 6, 3);
        for (int i = 0; i < 2; ++i)
            body.push_back(body.back() * 2 - body[body.size() - 2]);
        state = SkyState::Saved;
    }
}

void Skyhold::settle()
{
    for (int j = 0; j < 30; ++j) {
        if (log.respawn[j] || distance(head(), crate(j)) > 2.25f) continue;
        log.respawn[j] = 46;
        supply(log, j % 3 == 2 ? 0 : 3, j % 3 == 2 ? 2 : 0);
        events.push_back(SkyEvent::Resource);
    }
    for (int j = 0; j < 10; ++j) {
        if (log.chests & (1u << j) || distance(head(), chest(j)) > 2.35f) continue;
        log.chests |= 1u << j;
        if (j == target) hunting = false;
        supply(log, 4, 4);
        burst = head();
        flash = .9f;
        events.push_back(SkyEvent::Treasure);
    }
    if (region < 1 || region == 9 || log.safe(region) || Trials[region] == SkyTrial::Battle) return;
    auto& progress = log.progress[region];
    if (distance(head(), marker(region, progress)) > 2.85f) return;
    burst = marker(region, progress);
    flash = .73f;
    if (Trials[region] == SkyTrial::Rings) {
        ringTime = 10.f;
        boost = 0;
    } else
        hp = std::min(maxHp(), hp + 1);
    events.push_back(SkyEvent::Gate);
    if (++progress == total(region)) complete();
}

void Skyhold::tick(float dt, Pilot in)
{
    auto decay = [&](float& v) { v = std::max(0.f, v - dt); };
    elapsed += dt;
    log.clock = std::fmod(log.clock + dt, 180.f);
    for (auto& v : log.respawn)
        decay(v);
    decay(cooldown);
    decay(guard);
    decay(shield);
    decay(ally_);
    decay(hurt);
    decay(boost);
    decay(dash);
    decay(flash);
    if (!patrol && hp < maxHp() && (log.levels[2] || region == 0)) {
        regen_ += dt;
        if (regen_ > (region == 0 ? 1.f : 10.f / log.levels[2])) {
            ++hp;
            regen_ = 0;
        }
    }
    if (in.shield && guard <= 0) {
        shield = 1.45f;
        guard = std::max(2.f, 5.1f - log.levels[5] * 1.08f - haste * .29f);
        events.push_back(SkyEvent::Shield);
    }
    fly(dt, in);
    if (!patrol) {
        int i = current();
        if (region != i) {
            ringTime = 0;
            if (!in.guide && !hunting && i > 0 && !log.safe(i) && (i != 9 || log.freed == Fleet)) target = i;
            enter(i);
            if (i > 0 && Trials[i] == SkyTrial::Rings && log.progress[i]) ringTime = 10.f;
        }
        if (ringTime > 0) {
            decay(ringTime);
            if (!ringTime && region > 0) {
                log.progress[region] = 0;
                events.push_back(SkyEvent::Restart);
            }
        }
        settle();
    }
    combat(dt, in.shoot);
}

void Skyhold::step(float dt, Pilot in)
{
    events.clear();
    if (!(dt > 0) || !std::isfinite(dt) || state != SkyState::Flying) return;
    if (!started
        && !(in.left || in.right || in.fast || in.brake || in.rise || in.sink || in.dash || in.guide
            || in.shoot || in.shield))
        return;
    started = true;
    dt = std::min(dt, 1.f);
    int ticks = int(std::ceil(dt * 120));
    for (int i = 0; i < ticks && state == SkyState::Flying; ++i) {
        tick(dt / ticks, in);
        in.shield = in.dash = false;
    }
}
} // namespace snakecraft::wild
