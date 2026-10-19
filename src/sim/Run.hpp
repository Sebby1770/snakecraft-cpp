#pragma once

#include "sim/Jungle.hpp"
#include "sim/Snake.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace snakecraft {

enum class Upgrade : int {
    LongerBody = 0,
    FastDigest,
    Fangs,
    Venom,
    Armor,
    Iridescence,
    Camouflage,
    HeatPits,
    Tremor,
    Swim,
    Climb,
    Burrow,
    Count
};

struct Intent {
    float throttle = 0.f;
    float steer = 0.f;
    bool lunge = false;
    bool interact = false;
    bool burrow = false;
};

struct Prey {
    float x = 0.f;
    float z = 0.f;
    int kind = 0;
    int biomass = 1;
    bool alive = true;
};

struct Mover {
    float x = 0.f;
    float z = 0.f;
    float yaw = 0.f;
    float hp = 3.f;
};

[[nodiscard]] const char* upgradeName(Upgrade id);
[[nodiscard]] int upgradeCost(Upgrade id);
[[nodiscard]] int upgradeTier(Upgrade id);

class Run {
public:
    static constexpr float kDay = 180.f;

    explicit Run(unsigned seed);

    void tick(float dt, const Intent& intent);
    void resetRun();

    [[nodiscard]] bool dead() const { return dead_; }
    [[nodiscard]] float timeOfDay() const;
    [[nodiscard]] float clock() const { return clock_; }
    [[nodiscard]] int score() const { return score_; }
    [[nodiscard]] int carried() const { return carried_; }
    [[nodiscard]] int bank() const { return bank_; }
    [[nodiscard]] int tier() const;
    [[nodiscard]] int hp() const { return hp_; }
    [[nodiscard]] bool owned(Upgrade id) const;
    [[nodiscard]] unsigned ownedMask() const
    {
        unsigned mask = 0;
        for (int i = 0; i < static_cast<int>(Upgrade::Count); ++i) {
            if (owned_[static_cast<std::size_t>(i)]) {
                mask |= 1u << i;
            }
        }
        return mask;
    }
    [[nodiscard]] bool canBuy(Upgrade id) const;
    bool buy(Upgrade id);
    bool extract();
    void kill();

    [[nodiscard]] const Snake& snake() const { return snake_; }
    [[nodiscard]] const Jungle& jungle() const { return jungle_; }
    [[nodiscard]] const std::vector<Prey>& prey() const { return prey_; }
    [[nodiscard]] float hornbillX() const { return strikeX_; }
    [[nodiscard]] float hornbillZ() const { return strikeZ_; }
    [[nodiscard]] float telegraph() const { return telegraph_; }
    [[nodiscard]] float lastCurrentX() const { return lastCurrentX_; }
    [[nodiscard]] const Mover& rival() const { return rival_; }
    [[nodiscard]] const Mover& ants() const { return ants_; }
    [[nodiscard]] float antRadius() const { return antRadius_; }
    [[nodiscard]] bool preyReveal() const { return owned(Upgrade::HeatPits); }
    [[nodiscard]] bool antsOnCompass() const { return owned(Upgrade::Tremor); }
    [[nodiscard]] float ripple() const { return ripple_; }
    [[nodiscard]] bool armorReady() const { return armorReady_; }
    [[nodiscard]] int burrowCharges() const { return burrowCharges_; }
    [[nodiscard]] const std::array<int, 5>& highScores() const { return high_; }
    [[nodiscard]] unsigned seed() const { return seed_; }
    [[nodiscard]] bool nearNest() const;

    void debugSetPose(float x, float z, float yaw);
    void debugAddBiomass(int amount);
    void debugSpawnPrey(float x, float z, int kind);
    void debugForceSelfOverlap();
    void debugSetClock(float seconds) { clock_ = seconds; }

    bool saveTo(const std::string& dir) const;
    bool loadFrom(const std::string& dir);

private:
    void spawnWorld();
    void hurt(int amount);
    void tickHornbill(float dt);
    void tickEcology(float dt);
    [[nodiscard]] float speedMul() const;

    unsigned seed_ = 1;
    Jungle jungle_;
    Snake snake_;
    std::vector<Prey> prey_;
    Mover rival_ {};
    Mover ants_ {};
    float antRadius_ = 2.4f;
    float clock_ = 0.f;
    int score_ = 0;
    int carried_ = 0;
    int bank_ = 0;
    int extracted_ = 0;
    int hp_ = 5;
    bool dead_ = false;
    bool armorReady_ = true;
    int burrowCharges_ = 0;
    float iframes_ = 0.f;
    float lungeCd_ = 0.f;
    float venom_ = 0.f;
    float ripple_ = 0.f;
    float telegraph_ = 0.f;
    float strikeX_ = 0.f;
    float strikeZ_ = 0.f;
    float attackCooldown_ = 2.5f;
    float lastCurrentX_ = 0.f;
    float hurtCd_ = 0.f;
    bool skipMotion_ = false;
    std::array<bool, static_cast<int>(Upgrade::Count)> owned_ {};
    std::array<int, 5> high_ {};
};

} // namespace snakecraft
