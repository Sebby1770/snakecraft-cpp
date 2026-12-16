#pragma once

#include "Terrain.hpp"
#include <array>

namespace snakecraft::wild {

struct Riptide {
    explicit Riptide(int zone = 0);
    void tick(float dt, Vec3 player, Vec3 velocity, bool dashing, bool pulse, Vec3 origin, float reach,
        bool jellyHit);
    int nearest(Vec3 player) const;

    std::array<Vec3, 4> fruit;
    Vec3 shark { 14, 6, -6 };
    float yaw = 0, anger = 0, stunned = 0, remaining = 25, combo = 0, hurt = 0;
    int score = 0, eaten = 0, chain = 0;
    bool hit = false;

private:
    enum class Phase { Stalk, Warn, Lunge, Retreat };
    Phase phase_ = Phase::Stalk;
    int zone_;
    float timer_ = 0;
    Vec3 direction_;
    void replenish(int slot, Vec3 player);
    void hunt(float dt, Vec3 player, Vec3 velocity, bool dashing);
};

} // namespace snakecraft::wild
