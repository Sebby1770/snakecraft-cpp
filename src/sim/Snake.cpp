#include "sim/Snake.hpp"

#include <cmath>
#include <algorithm>

namespace snakecraft {

void Snake::seedBody()
{
    body_.clear();
    body_.reserve(static_cast<std::size_t>(maxSeg_));
    const float backX = -std::sin(yaw_);
    const float backZ = std::cos(yaw_);
    for (int i = maxSeg_ - 1; i >= 0; --i) {
        body_.push_back(Seg {
            x_ + backX * kSpacing * static_cast<float>(i),
            z_ + backZ * kSpacing * static_cast<float>(i),
        });
    }
}

void Snake::reset(float x, float z, float yaw)
{
    x_ = x;
    z_ = z;
    yaw_ = yaw;
    speed_ = 0.f;
    maxSeg_ = 10;
    seedBody();
}

void Snake::setPose(float x, float z, float yaw)
{
    x_ = x;
    z_ = z;
    yaw_ = yaw;
    speed_ = 0.f;
    seedBody();
}

void Snake::place(float x, float z)
{
    x_ = x;
    z_ = z;
}

void Snake::integrate(float dt, float throttle, float steer, float speedMul)
{
    const float clampedSteer = std::clamp(steer, -1.f, 1.f);
    const float clampedThrottle = std::clamp(throttle, -0.35f, 1.f);
    yaw_ += clampedSteer * kTurnRate * dt;
    const float target = clampedThrottle * kBaseSpeed * std::max(0.2f, speedMul);
    const float accel = 6.f * dt;
    if (speed_ < target) {
        speed_ = std::min(target, speed_ + accel);
    } else {
        speed_ = std::max(target, speed_ - accel);
    }
    x_ += std::sin(yaw_) * speed_ * dt;
    z_ += -std::cos(yaw_) * speed_ * dt;
}

void Snake::nudge(float dx, float dz)
{
    x_ += dx;
    z_ += dz;
}

void Snake::record()
{
    if (body_.empty()) {
        seedBody();
        return;
    }
    Seg& head = body_.back();
    const float dx = x_ - head.x;
    const float dz = z_ - head.z;
    if (dx * dx + dz * dz >= kSpacing * kSpacing) {
        body_.push_back(Seg { x_, z_ });
        while (static_cast<int>(body_.size()) > maxSeg_) {
            body_.erase(body_.begin());
        }
    } else {
        head = Seg { x_, z_ };
    }
}

void Snake::grow(int extra)
{
    if (extra <= 0) {
        return;
    }
    maxSeg_ += extra;
    if (body_.empty()) {
        seedBody();
        return;
    }
    const Seg tail = body_.front();
    body_.insert(body_.begin(), static_cast<std::size_t>(extra), tail);
}

void Snake::forceOverlap()
{
    maxSeg_ = 16;
    body_.assign(16, Seg { x_, z_ });
}

bool Snake::hitSelf() const
{
    if (body_.size() < 8) {
        return false;
    }
    const Seg& head = body_.back();
    const std::size_t limit = body_.size() - 6;
    for (std::size_t i = 0; i < limit; ++i) {
        const float dx = head.x - body_[i].x;
        const float dz = head.z - body_[i].z;
        if (dx * dx + dz * dz < 0.10f * 0.10f) {
            return true;
        }
    }
    return false;
}

} // namespace snakecraft
