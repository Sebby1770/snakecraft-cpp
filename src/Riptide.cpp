#include "Riptide.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace snakecraft::wild {
namespace {
// Wide, vertically separated lanes stay clear of the central arch, the Wren
// and Bellhaven's gate. The narrow sandy channel supports lower pickups.
bool openWater(int zone, Vec3 p)
{
    float x = std::abs(p.x);
    if (x > 3.5f && p.y < 5.7f) return false;
    if (zone == 0 && std::abs(p.z + 6) < 4 && x < 12 && (x > 4 || p.y > 5.4f)) return false;
    if (zone == 1 && p.x < -8 && p.x > -21 && p.z < 6 && p.z > -16) return false;
    if (zone == 2) {
        if (std::abs(p.z + 12) < 3 && x < 10 && (x > 3.5f || p.y > 5.5f)) return false;
        if (std::abs(x - 7) < 2.5f && p.z > -12 && p.y < 8.5f) return false;
    }
    return true;
}

float heading(Vec3 v, float fallback)
{
    if (std::abs(v.x) + std::abs(v.z) < .001f) return fallback;
    return std::atan2(v.x, -v.z);
}
}

Riptide::Riptide(int zone)
    : zone_(std::clamp(zone, 0, 2))
{
    fruit = { Vec3 { 0, 5, 13 }, Vec3 { -10, 9, 9 }, Vec3 { 11, 8, 15 }, Vec3 { 1, 3, 1 } };
    yaw = heading(Vec3 { 0, 5, 21 } - shark, 0);
}

int Riptide::nearest(Vec3 player) const
{
    int best = 0;
    for (int i = 1; i < int(fruit.size()); ++i)
        if (distance(player, fruit[i]) < distance(player, fruit[best])) best = i;
    return best;
}

void Riptide::replenish(int slot, Vec3 player)
{
    // A bounded search on staggered rings spreads the next fruit out while
    // keeping several routes within one combo. Only the eaten fruit moves.
    std::uint32_t seed = std::uint32_t(eaten) * 2654435761u + zone_ * 793u + slot;
    float best = -std::numeric_limits<float>::infinity();
    Vec3 next;
    for (int i = 0; i < 144; ++i) {
        seed = seed * 1664525u + 1013904223u;
        float height = 3.25f + (seed >> 24) * .029f;
        float a = i * 2.399963f + zone_ * .71f;
        Vec3 p = forward(a) * std::sqrt((i + 1) * 5.3f);
        p.y = height;
        if (!openWater(zone_, p)) continue;
        float gap = distance(p, player);
        float closest = 100, farthest = 0;
        for (int j = 0; j < int(fruit.size()); ++j) {
            if (j == slot) continue;
            float d = distance(fruit[j], p);
            closest = std::min(closest, d);
            farthest = std::max(farthest, d);
        }
        float merit = (seed & 255u) * .028f - std::abs(gap - 12) * .45f - std::abs(closest - 11) * .21f
            - std::max(0.f, 7 - std::min(gap, closest)) * 12 - std::max(0.f, farthest - 18) * 1.2f
            - std::max(0.f, gap - 16) * 3;
        if (merit > best) {
            best = merit;
            next = p;
        }
    }
    fruit[slot] = next;
}

void Riptide::hunt(float dt, Vec3 player, Vec3 velocity, bool dashing)
{
    if (stunned > 0) return;
    float stage = float(std::min(eaten / 5, 8));
    float warning = 1.16f - .058f * stage;
    Vec3 delta = player - shark;
    float gap = length(delta);
    timer_ = std::max(0.f, timer_ - dt);
    if (phase_ == Phase::Stalk) {
        yaw = heading(delta, yaw);
        if (gap > 10) {
            shark += normalized(delta) * (dt * (7.5f + stage));
            return;
        }
        phase_ = Phase::Warn;
        timer_ = warning;
    }
    if (phase_ == Phase::Warn) {
        anger = 1 - .9f * timer_ / warning;
        // Track the swimmer through the first part of the warning, then commit
        // to a straight line. A last-second turn or depth change can dodge it.
        if (timer_ > .32f) {
            direction_ = normalized(delta + velocity * (.32f + gap / (19 + stage)));
            if (length(direction_) < .5f) direction_ = forward(yaw);
            yaw = heading(direction_, yaw);
        }
        if (timer_ > 0) return;
        phase_ = Phase::Lunge;
        timer_ = .92f;
    }
    if (phase_ == Phase::Lunge) {
        shark += direction_ * (dt * (19 + stage));
        // Dodging through the nose spends this attack even if the dash ends
        // while the tail is still passing the player.
        bool contact = distance(player, shark + direction_ * 1.08f) <= 1.97f;
        if (contact && !dashing && !hurt) {
            hit = true;
            hurt = 1.25f;
        }
        if (contact || !timer_ || shark.y < 1.4f || shark.y > 12 || std::hypot(shark.x, shark.z) > 32) {
            phase_ = Phase::Retreat;
            anger = 0;
            timer_ = 1.55f - .07f * stage;
            direction_ = normalized(shark - player);
        }
    } else {
        yaw = heading(direction_, yaw);
        shark += direction_ * (6.f * dt);
        if (!timer_) phase_ = Phase::Stalk;
    }
    shark.y = std::clamp(shark.y, 1.4f, 12.f);
    if (float r = std::hypot(shark.x, shark.z); r > 32) {
        shark.x *= 32 / r;
        shark.z *= 32 / r;
    }
}

void Riptide::tick(
    float dt, Vec3 player, Vec3 velocity, bool dashing, bool pulse, Vec3 origin, float reach, bool jellyHit)
{
    hit = false;
    if (!(dt > 0) || !std::isfinite(dt) || remaining <= 0) return;
    auto decay = [dt](float& value) { value = std::max(0.f, value - dt); };
    decay(remaining);
    if (!remaining) return;
    decay(hurt);
    decay(combo);
    decay(stunned);
    if (!combo) chain = 0;
    if (!stunned && pulse && distance(shark, origin) <= reach + 1) {
        stunned = 2.5f;
        anger = 0;
        phase_ = Phase::Retreat;
        timer_ = .9f;
        direction_ = normalized(shark - origin);
    }
    if (jellyHit) hurt = 2.4f;
    hunt(dt, player, velocity, dashing);
    if (hit || jellyHit) {
        chain = 0;
        combo = 0;
        remaining = std::max(0.f, remaining - (hit ? 6 : 3));
        if (!remaining) return;
    }
    int slot = nearest(player);
    if (distance(player, fruit[slot]) > 1.9f) return;
    combo = 4.5f;
    chain = std::min(5, chain + 1);
    score += 100 * chain;
    remaining = std::min(30.f, remaining + std::max(2.f, 5.f - .5f * (eaten / 5)));
    ++eaten;
    replenish(slot, player);
}

} // namespace snakecraft::wild
