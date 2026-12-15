#include "Survival.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <random>
#include <system_error>

namespace snakecraft::wild {
namespace {

constexpr float Shore = Radius - HeadRadius;
constexpr float SampleStep = .115f;
constexpr std::size_t MaxLinks = 72;
constexpr float Walk = 4.5f, Sprint = 8.4f;
constexpr float HitCooldown = 1.7f;
constexpr float JumpCost = 15.f;
constexpr float GlideDuration = 3.f, GlideCost = 25.f;
constexpr float StarReach = 2.1f, MagnetReach = 3.5f;
constexpr float Reach = 2.65f;

Vec3 base(float x, float z)
{
    return { x, ground(x, z), z };
}

float planar(Vec3 v)
{
    return std::sqrt(v.x * v.x + v.z * v.z);
}

Vec3 flat(Vec3 v)
{
    return { v.x, 0, v.z };
}

float facing(Vec3 v)
{
    return std::atan2(v.x, -v.z);
}

bool fruit(Kind kind)
{
    return kind == Kind::Apple || kind == Kind::Golden;
}

Node object(Kind kind, float x, float z, float scale = 1)
{
    const float radius = fruit(kind) ? .52f : kind == Kind::Tree ? .46f : kind == Kind::Ore ? .9f : 1.f;
    return { kind, base(x, z), scale * radius, scale };
}

bool clearOf(const std::vector<Node>& nodes, Vec3 pos, float space)
{
    for (const auto& n : nodes) {
        if (planar(n.pos - pos) < n.radius + space) return false;
    }
    return true;
}

bool nearShrine(const Survival& game, Vec3 pos, float space)
{
    return std::any_of(game.stars.begin(), game.stars.end(), [&](Vec3 p) { return planar(p - pos) < space; });
}

float townDistance(Vec3 p)
{
    float gap = Radius;
    for (const Town& town : Towns)
        gap = std::min(gap, planar(p - Vec3 { town.x, 0, town.z }) - TownRadius);
    return gap;
}

} // namespace

Survival::Survival(unsigned seed)
    : seed(seed)
    , rng_(seed ? seed : 0xa54ff53au)
{
    prepare();
}

// Fixed algorithm keeps island layouts and loot respawns consistent across
// platforms. The next random draw needs just one word in the save file.
float Survival::random()
{
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return float(rng_ >> 8) / 16777216.f;
}

float Survival::phase() const
{
    return std::fmod(elapsed, CycleSeconds);
}

void Survival::prepare()
{
    body.resize(13);
    body.front() = base(0, 11);
    body.front().y += HeadRadius;
    for (int i = 0; i < 72; ++i) {
        const float d = i * SampleStep;
        trail_.push_back({ .46f * std::sin(1.2f * d) * std::min(d, 1.f), 0, 11 + d });
    }
    followTrail(0);

    // The first straight is a short foraging lesson. Even a novice holding
    // mine can find fruit and enough materials for both recipes on any seed.
    nodes = {
        object(Kind::Apple, 0, 6),
        object(Kind::Apple, 0, 0),
        object(Kind::Ore, 2.8f, 2.3f),
        object(Kind::Tree, -2.7f, 4.2f),
        object(Kind::Tree, -2.45f, -1.8f, 1.12f),
        object(Kind::Tree, 6.3f, 7, 1.28f),
        object(Kind::Tree, -7.2f, 9, 1.28f),
        object(Kind::Rock, 5.5f, -2.5f, 1.1f),
        object(Kind::Golden, 2.5f, -6),
    };
    for (int i = 0; i < 63; ++i)
        spawn(Kind::Tree);
    for (int i = 0; i < 25; ++i)
        spawn(Kind::Rock);
    for (int i = 0; i < 16; ++i)
        spawn(Kind::Ore);
    for (int i = 0; i < 31; ++i)
        spawn(i % 7 == 0 ? Kind::Golden : Kind::Apple);
    placeStars();
    populate();
}

void Survival::placeStars()
{
    // A separate stream keeps existing island layouts and loot rolls intact.
    // The tutorial location can already be occupied in an older save.
    std::mt19937 scatter(seed ^ 0x125a17e5u);
    auto offset = [&]() { return float(scatter() >> 8) / 8388608.f - 1.f; };
    constexpr std::array<Vec3, 3> centers { Vec3 { 0, 0, -5.1f }, { -22, 0, 11 }, { 22, 0, -11 } };
    for (std::size_t i = 0; i < stars.size(); ++i) {
        float best = -1.f;
        for (int attempt = 0; attempt < 128; ++attempt) {
            Vec3 p = centers[i];
            if (i || attempt) {
                p.x += offset() * 6.f;
                p.z += offset() * 7.f;
            }
            float gap = std::min(Radius - planar(p), townDistance(p));
            for (const auto& n : nodes)
                gap = std::min(gap, planar(n.pos - p) - n.radius);
            for (const auto& f : fires)
                gap = std::min(gap, planar(f.pos - p) - 1.f);
            if (gap > best) {
                best = gap;
                stars[i] = base(p.x, p.z);
            }
            // A boulder just beyond the reserved lane can be as close as
            // 1.7 units to the first star, safely beyond the pickup path.
            if (gap >= (!i && !attempt ? 1.7f : StarReach)) break;
        }
    }
}

void Survival::collectStar()
{
    for (std::size_t i = 0; i < stars.size(); ++i) {
        const unsigned bit = 1u << i;
        if ((starMask & bit) || planar(head() - stars[i]) > StarReach) continue;
        starMask |= bit;
        realm.coins += 4;
        realm.xp += 12;
        stamina = 100;
        score += 100;
        if (hasCompanion())
            announce(Event::Hatch, "Nova hatched!  Apple magnet");
        else
            announce(Event::Star, starCount() == 1 ? "Star 1 of 3  +100" : "Star 2 of 3  +100");
        break;
    }
}

bool Survival::spawn(Kind kind)
{
    for (int i = 0; i < 150; ++i) {
        const float angle = 2 * Pi * random(), r = (Radius - 2) * std::sqrt(random());
        const Vec3 p = forward(angle) * r;
        const float townGap = townDistance(p);
        if (townGap < 1.f || (std::abs(p.x) < 2.5f && p.z < -7 && p.z > -12)) continue;
        if (elapsed < 4.f
            && ((std::abs(p.x) < 6 && p.z > 7 && p.z < 20) || (std::abs(p.x) < 4 && p.z > -8 && p.z <= 7)))
            continue;
        const float scale = fruit(kind) ? 1.f : .82f + random() * (kind == Kind::Tree ? .6f : .38f);
        const Node n = object(kind, p.x, p.z, scale);
        if (townGap < n.radius + 1.f) continue;
        if (!clearOf(nodes, p, n.radius + (fruit(kind) ? 1.f : 1.9f))) continue;
        if (elapsed > 0 && nearShrine(*this, p, n.radius + StarReach)) continue;
        if (planar(head() - p) < 8.f) continue;
        if (std::any_of(body.begin(), body.end(), [&](Vec3 point) { return planar(point - p) < 2.5f; }))
            continue;
        if (std::any_of(
                fires.begin(), fires.end(), [&](const Fire& fire) { return planar(fire.pos - p) < 2.5f; }))
            continue;
        if (std::any_of(
                wolves.begin(), wolves.end(), [&](const Wolf& wolf) { return planar(wolf.pos - p) < 2.f; }))
            continue;
        if (std::any_of(realm.enemies.begin(), realm.enemies.end(),
                [&](const Enemy& e) { return planar(e.pos - p) < n.radius + 1.5f; }))
            continue;
        nodes.push_back(n);
        return true;
    }
    return false;
}

void Survival::announce(Event cue, const char* text)
{
    events.push_back(cue);
    // Keep the hunt readable when Nova immediately grabs a golden apple,
    // or the player passes another resource while holding harvest.
    if (messageTime > 0
        && (cue == Event::Glide
            || (starAnnouncement_
                && (cue == Event::Mine || cue == Event::Gold || (cue == Event::Visit && hasCompanion())))))
        return;
    starAnnouncement_ = cue == Event::Star || cue == Event::Hatch;
    message = text;
    messageTime = 2.3f;
}

void Survival::step(float seconds, Input input)
{
    events.clear();
    if (!std::isfinite(seconds) || seconds <= 0 || status != Status::Playing) return;
    input.turn = std::clamp(input.turn, -1.f, 1.f);
    // Small steps prevent high speed tunnelling at low frame rates. One-shot
    // actions are consumed by the first substep, even on a slow render frame.
    const int steps = static_cast<int>(std::ceil(std::min(seconds, 300.f) * 120.f));
    const float dt = std::min(seconds, 300.f) / steps;
    for (int i = 0; i < steps && status == Status::Playing; ++i) {
        simulate(dt, input);
        input.jump = input.craft = input.build = input.pulse = input.dash = false;
    }
}

void Survival::simulate(float dt, Input input)
{
    const bool wasNight = night();
    chainTime = std::max(0.f, chainTime - dt);
    if (chainTime == 0) chain = 0;
    frenzy = std::max(0.f, frenzy - dt);
    time_ += dt;
    elapsed = static_cast<float>(time_);
    messageTime = std::max(0.f, messageTime - dt);
    hurt = std::max(0.f, hurt - dt);
    harvestDelay_ = std::max(0.f, harvestDelay_ - dt);
    for (auto& fire : fires)
        fire.remaining -= dt;
    std::erase_if(fires, [](const Fire& f) { return f.remaining <= 0; });

    if (input.mine && harvestDelay_ <= 0) gather();
    if (input.craft) {
        if (shield)
            announce(Event::Error, "Shield already equipped");
        else if (ore < ShieldCost)
            announce(Event::Error, "Mine a crystal for ore");
        else {
            ore -= ShieldCost;
            shield = true;
            score += 20;
            announce(Event::Shield, "Shield ready");
        }
    }
    if (input.build) build();
    move(dt, input);
    if (health <= 0) return;
    updateRealm(dt, input.pulse);
    if (health <= 0) return;

    const float before = hunger;
    hunger = std::max(0.f, hunger - dt * (1.52f + .09f * std::min(day() - 1, 5) + (speed > 6 ? .38f : 0)));
    if (before > 20 && hunger <= 20) announce(Event::Error, "Hungry! Find an apple");
    if (hunger <= 0) {
        health = std::max(0.f, health - dt * 6.f);
        if (health <= 0) {
            status = Status::Dead;
            announce(Event::Death, "You ran out of food");
            return;
        }
    }
    if (!wasNight && night()) {
        releasePack();
        announce(Event::Dusk, "Wolves hunt at night. Stay near a fire!");
    } else if (wasNight && !night()) {
        wolves.clear();
        realm.coins += 8;
        realm.xp += 20;
        populate();
        score += 250;
        if (day() == 4 && !endless) {
            status = Status::Won;
            announce(Event::Win, "Three nights survived!");
        } else
            announce(Event::Dawn, "Dawn! Wolves have retreated");
    }
    if (night()) encounter(dt);
}

void Survival::continueEndless()
{
    if (status != Status::Won) return;
    endless = true;
    status = Status::Playing;
    events.clear();
    messageTime = 0;
}

void Survival::move(float dt, Input input, float skyHeight)
{
    dashCooldown = std::max(0.f, dashCooldown - dt);
    dashRemaining = std::max(0.f, dashRemaining - dt);
    if (input.dash && dashCooldown == 0 && !input.brake) {
        dashRemaining = DashTime;
        dashCooldown = DashDelay;
        events.push_back(Event::Dash);
    }
    if (input.brake) dashRemaining = 0;
    if (input.jump && skyHeight == 0 && !airborne()) {
        if (stamina >= JumpCost) {
            verticalSpeed_ = 9.6f;
            stamina -= JumpCost;
            events.push_back(Event::Jump);
        } else
            announce(Event::Error, "Recover stamina to jump");
    }
    // Only crossing the apex opens the wings. Releasing and pressing again
    // during descent, or collecting a star, cannot renew the flight timer.
    const float gravity = 20.f * dt;
    if (!input.glide || input.brake || stamina <= 0)
        glideRemaining_ = 0;
    else if (verticalSpeed_ > 0 && verticalSpeed_ <= gravity) {
        glideRemaining_ = realm.form == Form::Tempest ? 5.f : GlideDuration;
        verticalSpeed_ = 0;
        announce(Event::Glide, "Gliding! Release Space to land");
    }
    if (stamina <= 0) exhausted_ = true;
    if (stamina >= 24) exhausted_ = false;
    const bool boosting = input.sprint && !exhausted_ && !input.brake && !gliding();
    const float recharge = gliding() ? -GlideCost : boosting ? -19.f : airborne() ? 0.f : 11.f;
    stamina = std::clamp(stamina + dt * recharge * (recharge < 0 ? realm.staminaScale() : 1.f), 0.f, 100.f);
    const float goal = input.brake ? 0.f : (boosting || gliding()) ? Sprint : Walk;
    speed += std::clamp(goal - speed, -24.f * dt, 15.f * dt);
    yaw = std::remainder(yaw + input.turn * 2.65f * dt, 2 * Pi);

    if (skyHeight > 0) {
        lift_ += std::clamp(skyHeight - lift_, -4.f * dt, 4.f * dt);
        verticalSpeed_ = 0;
    } else if (gliding())
        glideRemaining_ = stamina > 0 ? std::max(0.f, glideRemaining_ - dt) : 0.f;
    else {
        verticalSpeed_ -= gravity;
        lift_ = std::max(0.f, lift_ + verticalSpeed_ * dt);
        if (lift_ == 0) verticalSpeed_ = 0;
    }
    // Keep the normal speed underneath the burst so steering and braking
    // resume immediately. The swept movement still uses every collision step.
    float pace = dashRemaining > 0 ? 16.5f : speed;
    travel_ = std::fmod(travel_ + pace * dt * 1.25f, 2 * Pi);
    Vec3 heading = forward(yaw + .29f * std::sin(travel_));
    Vec3 next = flat(head()) + heading * (pace * dt);
    // Glancing hits slide along the tangent. Even a head-on impact steers
    // toward a clear side instead of trapping the player inside the obstacle.
    auto deflect = [&](Vec3 normal, const char* reason) {
        if (dot(heading, normal) >= 0) return;
        Vec3 tangent { -normal.z, 0, normal.x };
        if (dot(tangent, heading) < 0) tangent = -tangent;
        heading = normalized(tangent + .45f * normal);
        yaw = facing(heading);
        speed *= .55f;
        if (reason) damage(13, reason);
        dashRemaining = 0;
    };
    if (planar(next) > Shore) {
        Vec3 inward = -normalized(next);
        next = -inward * Shore;
        deflect(inward, "Shoreline! Turn inland");
    }
    if (int village = townAt(next); skyHeight == 0 && village >= 0) {
        for (const auto& lot : Lots) {
            const Vec3 center { Towns[village].x + lot.x, 0, Towns[village].z + lot.z };
            const auto delta = next - center;
            if (planar(delta) >= lot.radius + HeadRadius) continue;
            Vec3 normal = planar(delta) < .0001f ? -heading : normalized(delta);
            next = center + normal * (lot.radius + HeadRadius);
            deflect(normal, nullptr);
        }
    }
    for (const auto& n : nodes) {
        if (skyHeight > 0 || fruit(n.kind)) continue;
        if (n.kind != Kind::Tree && lift_ > n.size) continue;
        const float gap = n.radius + HeadRadius;
        const Vec3 delta = next - flat(n.pos);
        if (planar(delta) >= gap) continue;
        const Vec3 normal = planar(delta) < 1e-5f ? -heading : normalized(delta);
        next = flat(n.pos) + normal * gap;
        deflect(normal, n.kind == Kind::Rock ? "Rock! Jump with Space" : "Hold E to harvest");
    }
    next.y = ground(next.x, next.z) + HeadRadius + lift_;
    body.front() = next;
    followTrail(dt);
    for (std::size_t i = 5; !gliding() && i < body.size() && hurt <= 0; ++i) {
        if (distance(next, body[i]) < .76f) {
            damage(15, "You crossed your own trail");
            break;
        }
    }
    if (health <= 0) return;
    collectStar();
    if (lift_ >= 1.35f && !hasCompanion() && frenzy <= 0) return;
    const float pickup = frenzy > 0 ? 5.5f : hasCompanion() ? MagnetReach : 1.17f;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (fruit(nodes[i].kind) && planar(next - nodes[i].pos) <= pickup) {
            eat(i);
            break;
        }
    }
}

void Survival::followTrail(float dt)
{
    // Follow the distance actually travelled, not a chain of springs. This
    // keeps the tail on the same path through bends at every frame rate.
    // Jump height travels down the spine and settles even if the player stops.
    // Bound the vertical slope between links so a stationary leap cannot
    // detach the head or leave a suspended arch behind the player.
    for (Vec3& point : trail_)
        point.y = std::max(0.f, point.y - dt * 1.3f);
    const Vec3 tip { head().x, lift_, head().z };
    if (planar(tip - trail_.front()) >= SampleStep) trail_.push_front(tip);
    Vec3 from = tip;
    std::size_t cursor = 0;
    float covered = 0;
    for (std::size_t i = 1; i < body.size(); ++i) {
        const float target = i * LinkSpacing;
        while (cursor + 1 < trail_.size() && covered + planar(trail_[cursor] - from) <= target) {
            covered += planar(trail_[cursor] - from);
            from = trail_[cursor++];
        }
        Vec3 delta = trail_[cursor] - from;
        Vec3 p = from + delta * std::min(1.f, (target - covered) / std::max(.0001f, planar(delta)));
        p.y += ground(p.x, p.z) + .42f;
        body[i] = p;
    }

    // When the head has vaulted a boulder, support the rest of the snake
    // on its curved top, even if the player stops halfway across.
    for (const auto& n : nodes) {
        if (n.kind != Kind::Rock && n.kind != Kind::Ore) continue;
        for (std::size_t i = 1; i < body.size(); ++i) {
            Vec3 d = flat(body[i] - n.pos);
            if (dot(d, d) >= n.radius * n.radius) continue;
            const float cap = std::sqrt(1.f - dot(d, d) / (n.radius * n.radius));
            const float height = n.kind == Kind::Rock ? .32f + .82f * cap : .3f + 1.68f * cap;
            body[i].y = std::max(body[i].y, n.pos.y + height * n.size + .36f);
        }
    }
    constexpr float rise = .36f;
    for (std::size_t i = body.size() - 1; i > 1; --i)
        body[i - 1].y = std::max(body[i - 1].y, body[i].y - rise);
    for (std::size_t i = 1; i < body.size(); ++i)
        body[i].y = std::clamp(body[i].y, body[i - 1].y - rise, body[i - 1].y + rise);

    // Keep a little spare path so a new segment can grow immediately.
    if (trail_.size() > cursor + 16) trail_.resize(cursor + 16);
}

void Survival::damage(float amount, const char* reason)
{
    if (hurt > 0 || health <= 0 || dashRemaining > 0) return;
    hurt = HitCooldown;
    if (shield) {
        shield = false;
        announce(Event::Block, "Shield absorbed the hit");
        return;
    }
    health = std::max(0.f, health - amount * realm.damageScale());
    if (health > 0)
        announce(Event::Hit, reason);
    else {
        status = Status::Dead;
        announce(Event::Death, reason);
    }
}

void Survival::eat(std::size_t i)
{
    const bool golden = nodes[i].kind == Kind::Golden;
    realm.coins += (golden ? 4 : 2) * (frenzy > 0 ? 2 : 1);
    realm.xp += golden ? 12 : 6;
    health = std::min(100.f, health + (golden ? 20.f : 6.f));
    hunger = std::min(100.f, hunger + (golden ? 48.f : 26.f));
    score += (golden ? 85 : 35) * (frenzy > 0 ? 2 : 1);
    ++eaten;
    if (frenzy <= 0) {
        chainTime = 6;
        if (++chain == 4) {
            chain = 0;
            chainTime = 0;
            frenzy = 8;
            announce(Event::Frenzy, "Fruit frenzy!  Double coins and score");
        }
    }
    if (body.size() < MaxLinks) {
        body.push_back(body.back());
        followTrail(0);
    }
    if (golden && frenzy == 8)
        events.push_back(Event::Gold);
    else if (golden)
        announce(Event::Gold, frenzy > 0 ? "Golden apple  +170" : "Golden apple  +85");
    else
        events.push_back(Event::Bite);
    const auto kind = nodes[i].kind;
    nodes.erase(nodes.begin() + i);
    spawn(kind);
}

const Node* Survival::miningTarget() const
{
    if (lift_ > 1) return nullptr;
    float nearest = Reach;
    const Node* result = nullptr;
    for (const auto& n : nodes) {
        if (n.kind != Kind::Tree && n.kind != Kind::Ore) continue;
        const float dist = planar(n.pos - head()) - n.radius;
        if (dist <= nearest) {
            result = &n;
            nearest = dist;
        }
    }
    return result;
}

void Survival::gather()
{
    const Node* node = miningTarget();
    if (!node) return;
    const Kind kind = node->kind;
    nodes.erase(nodes.begin() + (node - nodes.data()));
    harvestDelay_ = .45f;
    if (kind == Kind::Tree) {
        ++wood;
        announce(Event::Mine, "+1 wood");
    } else {
        ++ore;
        announce(Event::Mine, "+1 ore");
    }
    score += 12;
    spawn(kind);
}

float Survival::fireProtectionSeconds() const
{
    float seconds = 0;
    for (const auto& fire : fires) {
        if (planar(fire.pos - head()) <= FireRadius) seconds = std::max(seconds, fire.remaining);
    }
    return seconds;
}

void Survival::build()
{
    if (wood < FireCost) {
        announce(Event::Error, "Harvest two trees for wood");
        return;
    }
    if (airborne()) {
        announce(Event::Error, "Land before building");
        return;
    }
    // Try both sides so a tree on one flank cannot prevent building.
    for (float angle : { Pi / 2, -Pi / 2, Pi / 4, -Pi / 4, 0.f, 3 * Pi / 4, -3 * Pi / 4 }) {
        const Vec3 p = head() + forward(yaw + angle) * 2.f;
        if (planar(p) > Shore || townDistance(p) < .95f || !clearOf(nodes, p, .95f)
            || nearShrine(*this, p, 2.f))
            continue;
        if (std::any_of(fires.begin(), fires.end(), [&](const Fire& f) { return planar(f.pos - p) < 2.f; }))
            continue;
        wood -= FireCost;
        score += 45;
        fires.push_back({ base(p.x, p.z) });
        announce(Event::Fire, "Campfire lit! Wolves keep away");
        return;
    }
    announce(Event::Error, "Find open ground to build");
}

void Survival::releasePack()
{
    const int count = std::min(day() + 1, 8);
    for (int attempt = 0; attempt < 100 && int(wolves.size()) < count; ++attempt) {
        const Vec3 p = forward(random() * 2 * Pi) * (Radius - 2.f);
        if (planar(p - head()) < 14 || !clearOf(nodes, p, .7f) || townDistance(p) < 1.f) continue;
        if (std::any_of(realm.enemies.begin(), realm.enemies.end(),
                [&](const Enemy& e) { return planar(e.pos - p) < 2.f; }))
            continue;
        if (std::any_of(wolves.begin(), wolves.end(), [&](const Wolf& w) { return planar(w.pos - p) < 6; }))
            continue;
        wolves.push_back({ base(p.x, p.z), facing(head() - p) });
    }
}

void Survival::encounter(float dt)
{
    for (auto& w : wolves) {
        w.stun = std::max(0.f, w.stun - dt);
        const Vec3 delta = flat(head() - w.pos);
        Vec3 chase = normalized(delta + forward(yaw) * (std::min(1.2f, planar(delta) * .06f) * speed));
        for (const auto& other : wolves) {
            if (&other == &w) continue;
            Vec3 away = flat(w.pos - other.pos);
            if (planar(away) < 2) chase += normalized(away) * (2 - planar(away));
        }
        for (const auto& fire : fires) {
            Vec3 away = flat(w.pos - fire.pos);
            const float margin = planar(away) - FireRadius;
            if (margin >= 3) continue;
            // Circle a lit camp instead of alternating between charge and
            // retreat at its boundary. Wolves can still pursue fleeing prey.
            Vec3 out = normalized(away);
            Vec3 tangent { -out.z, 0, out.x };
            const float influence = std::min(1.f, 3.f - margin);
            chase -= out * (std::min(0.f, dot(chase, out)) * influence);
            chase += (tangent * .72f + out * std::clamp(1.4f - margin, -.5f, 2.f)) * influence;
        }
        if (w.stun > 0) chase = -normalized(delta);
        const float pace = 4.1f + .38f * std::min(day() - 1, 6);
        Vec3 p = flat(w.pos) + normalized(chase) * (pace * dt);
        for (const auto& n : nodes) {
            if (fruit(n.kind)) continue;
            Vec3 away = p - flat(n.pos);
            if (planar(away) < n.radius + .4f) {
                const Vec3 normal = normalized(away);
                p = flat(n.pos) + normal * (n.radius + .4f);
                const Vec3 tangent { -normal.z, 0, normal.x };
                p += tangent * (dot(tangent, chase) < 0 ? -dt : dt) * 2.f;
            }
        }
        if (planar(p) > Shore) p = normalized(p) * Shore;
        for (const auto& town : Towns) {
            Vec3 center { town.x, 0, town.z };
            Vec3 delta = p - center;
            if (planar(delta) < TownRadius + .6f) p = center + normalized(delta) * (TownRadius + .6f);
        }
        w.pos = base(p.x, p.z);
        const float turn = std::remainder(facing(chase) - w.yaw, 2 * Pi);
        w.yaw = std::remainder(w.yaw + std::clamp(turn, -9 * dt, 9 * dt), 2 * Pi);
        if (w.stun <= 0 && planar(head() - w.pos) < 1.32f && !protectedByFire() && townAt(head()) < 0) {
            w.stun = 1.1f;
            if (lift_ < 1.f) damage(21.f, "Wolf bite! Sprint or light a fire");
        }
    }
}

namespace {

constexpr auto LegacyTag = "SNAKECRAFT_WILD_1";
constexpr auto StarfallTag = "SNAKECRAFT_WILD_2";
constexpr auto KingdomsTag = "SNAKECRAFT_WILD_3";
constexpr auto SaveTag = "SNAKECRAFT_WILD_4";

void writePoint(std::ostream& out, Vec3 point)
{
    out << point.x << ' ' << point.y << ' ' << point.z << '\n';
}

bool readPoint(std::istream& in, Vec3& point)
{
    return (in >> point.x >> point.y >> point.z) && planar(point) <= Radius + .1f && point.y >= -2
        && point.y <= 8;
}

template <typename Container> bool readCount(std::istream& in, Container& items, std::size_t limit)
{
    std::size_t count;
    if (!(in >> count) || count > limit) return false;
    items.resize(count);
    return true;
}

} // namespace

bool Survival::save(const std::filesystem::path& path) const
{
    if (status != Status::Playing) return false;
    auto temp = path;
    temp += ".tmp." + std::to_string(std::random_device { }());
    std::ofstream out(temp);
    if (!out) return false;
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    out << SaveTag << ' ' << seed << ' ' << rng_ << ' ' << time_ << ' ' << endless << '\n'
        << health << ' ' << hunger << ' ' << stamina << ' ' << exhausted_ << ' ' << hurt << '\n'
        << wood << ' ' << ore << ' ' << shield << ' ' << score << ' ' << eaten << '\n'
        << yaw << ' ' << speed << ' ' << lift_ << ' ' << verticalSpeed_ << ' ' << harvestDelay_ << ' '
        << travel_ << '\n';
    out << body.size() << '\n';
    for (auto p : body)
        writePoint(out, p);
    out << trail_.size() << '\n';
    for (auto p : trail_)
        writePoint(out, p);
    out << nodes.size() << '\n';
    for (const Node& n : nodes)
        out << static_cast<int>(n.kind) << ' ' << n.pos.x << ' ' << n.pos.z << ' ' << n.size << '\n';
    out << fires.size() << '\n';
    for (const Fire& f : fires)
        out << f.pos.x << ' ' << f.pos.z << ' ' << f.remaining << '\n';
    out << wolves.size() << '\n';
    for (const Wolf& w : wolves)
        out << w.pos.x << ' ' << w.pos.z << ' ' << w.yaw << ' ' << w.stun << '\n';
    out << starMask << ' ' << glideRemaining_ << '\n';
    for (const auto& p : stars)
        out << p.x << ' ' << p.z << '\n';
    writeRealm(out);
    out << dashRemaining << ' ' << dashCooldown << ' ' << chain << ' ' << chainTime << ' ' << frenzy << '\n';
    out << "END\n";
    out.close();
    // Never truncate a previous save if a write or flush fails.
    std::error_code ec;
    if (out) {
        std::filesystem::rename(temp, path, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(temp, ec);
    return false;
}

std::optional<Survival> Survival::load(const std::filesystem::path& path)
{
    std::error_code ec;
    if (std::filesystem::file_size(path, ec) > 256 * 1024 || ec) return std::nullopt;
    std::ifstream in(path);
    std::string tag;
    unsigned seed;
    if (!(in >> tag >> seed)
        || (tag != SaveTag && tag != KingdomsTag && tag != StarfallTag && tag != LegacyTag))
        return std::nullopt;
    Survival g(seed);
    if (!(in >> g.rng_ >> g.time_ >> g.endless >> g.health >> g.hunger >> g.stamina >> g.exhausted_ >> g.hurt
            >> g.wood >> g.ore >> g.shield >> g.score >> g.eaten >> g.yaw >> g.speed >> g.lift_
            >> g.verticalSpeed_ >> g.harvestDelay_ >> g.travel_))
        return std::nullopt;
    auto valid = [](double value, double max) { return value >= 0 && value <= max; };
    if (g.rng_ == 0 || !valid(g.time_, 10'000'000) || !valid(g.health, 100) || g.health <= 0
        || !valid(g.hunger, 100) || !valid(g.stamina, 100) || !valid(g.hurt, HitCooldown)
        || !valid(g.wood, 1'000'000) || !valid(g.ore, 1'000'000) || !valid(g.score, 1'000'000'000)
        || !valid(g.eaten, 1'000'000) || !valid(std::abs(g.yaw), Pi) || !valid(g.speed, Sprint)
        || !valid(g.lift_, 3) || !valid(std::abs(g.verticalSpeed_), 10) || !valid(g.harvestDelay_, 1)
        || !valid(g.travel_, 2 * Pi))
        return std::nullopt;
    g.elapsed = static_cast<float>(g.time_);
    if (g.endless != (g.day() >= 4)) return std::nullopt;
    if (!readCount(in, g.body, MaxLinks) || g.body.size() < 3) return std::nullopt;
    for (auto& p : g.body) {
        if (!readPoint(in, p)) return std::nullopt;
    }
    if (!readCount(in, g.trail_, 512) || g.trail_.empty()) return std::nullopt;
    for (auto& p : g.trail_) {
        if (!readPoint(in, p) || !valid(p.y, 3)) return std::nullopt;
    }
    if (!readCount(in, g.nodes, 400)) return std::nullopt;
    for (auto& n : g.nodes) {
        float x, z, size;
        int kind;
        if (!(in >> kind >> x >> z >> size) || !valid(kind, static_cast<int>(Kind::Golden))
            || !valid(planar({ x, 0, z }), Radius) || !(size >= .5f && size <= 2))
            return std::nullopt;
        n = object(static_cast<Kind>(kind), x, z, size);
    }
    if (!readCount(in, g.fires, 128)) return std::nullopt;
    for (auto& f : g.fires) {
        if (!(in >> f.pos.x >> f.pos.z >> f.remaining) || !valid(planar(f.pos), Radius)
            || !valid(f.remaining, FireDuration))
            return std::nullopt;
        f.pos.y = ground(f.pos.x, f.pos.z);
    }
    if (!readCount(in, g.wolves, 8) || (!g.night() && !g.wolves.empty())) return std::nullopt;
    for (auto& w : g.wolves) {
        if (!(in >> w.pos.x >> w.pos.z >> w.yaw >> w.stun) || !valid(planar(w.pos), Radius)
            || !valid(std::abs(w.yaw), Pi) || !valid(w.stun, 2))
            return std::nullopt;
        w.pos.y = ground(w.pos.x, w.pos.z);
    }
    if (tag == LegacyTag)
        g.placeStars();
    else {
        if (!(in >> g.starMask >> g.glideRemaining_) || g.starMask > 7
            || !valid(g.glideRemaining_, (tag == SaveTag || tag == KingdomsTag) ? 5.f : GlideDuration)
            || (g.gliding() && (g.lift_ < 2.f || g.verticalSpeed_ != 0 || g.stamina <= 0)))
            return std::nullopt;
        for (std::size_t i = 0; i < g.stars.size(); ++i) {
            float x, z;
            if (!(in >> x >> z) || !valid(planar({ x, 0, z }), Shore)) return std::nullopt;
            g.stars[i] = base(x, z);
            for (std::size_t j = 0; j < i; ++j) {
                if (planar(g.stars[i] - g.stars[j]) < 2 * StarReach) return std::nullopt;
            }
        }
    }
    if (tag == SaveTag || tag == KingdomsTag) {
        if (!g.readRealm(in) || (g.realm.form != Form::Tempest && g.glideRemaining_ > GlideDuration))
            return std::nullopt;
    } else
        g.migrateRealm();
    if (tag == SaveTag) {
        if (!(in >> g.dashRemaining >> g.dashCooldown >> g.chain >> g.chainTime >> g.frenzy)
            || !valid(g.dashRemaining, DashTime) || !valid(g.dashCooldown, DashDelay)
            || g.dashRemaining > g.dashCooldown || !valid(g.chain, 3) || !valid(g.chainTime, 6)
            || !valid(g.frenzy, 8) || (g.chain == 0) != (g.chainTime == 0) || (g.frenzy > 0 && g.chain))
            return std::nullopt;
    }
    if (!(in >> tag) || tag != "END" || !(in >> std::ws).eof()) return std::nullopt;
    return g;
}

} // namespace snakecraft::wild
