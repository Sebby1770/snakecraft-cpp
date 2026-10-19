#pragma once

#include <vector>

namespace snakecraft {

struct Seg {
    float x = 0.f;
    float z = 0.f;
};

// body_.back() is the head. Facing is yaw, via Frame::forwardFromYaw.
class Snake {
public:
    void reset(float x, float z, float yaw = 0.f);
    void setPose(float x, float z, float yaw);
    void place(float x, float z);
    void integrate(float dt, float throttle, float steer, float speedMul);
    void nudge(float dx, float dz);
    void record();
    void grow(int extra);
    void forceOverlap();

    [[nodiscard]] bool hitSelf() const;
    [[nodiscard]] float x() const { return x_; }
    [[nodiscard]] float z() const { return z_; }
    [[nodiscard]] float yaw() const { return yaw_; }
    [[nodiscard]] float speed() const { return speed_; }
    [[nodiscard]] int length() const { return maxSeg_; }
    [[nodiscard]] const std::vector<Seg>& body() const { return body_; }

private:
    void seedBody();

    float x_ = 0.f;
    float z_ = 0.f;
    float yaw_ = 0.f;
    float speed_ = 0.f;
    int maxSeg_ = 10;
    std::vector<Seg> body_;
    static constexpr float kSpacing = 0.075f;
    static constexpr float kBaseSpeed = 1.65f;
    static constexpr float kTurnRate = 2.4f;
};

} // namespace snakecraft
