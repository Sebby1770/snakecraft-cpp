#pragma once

#include "Survival.hpp"

#include <array>
#include <vector>

namespace snakecraft::wild {

struct RushCourse {
    const char* name;
    float gold, silver, bronze;
    int medal(float seconds) const
    {
        if (!(seconds > 0)) return 0;
        return seconds <= gold ? 3 : seconds <= silver ? 2 : seconds <= bronze ? 1 : 0;
    }
};

inline constexpr std::array<RushCourse, 3> RushCourses { {
    { "Sunlit Run", 14, 19, 30 },
    { "Petal Drift", 18, 25, 39 },
    { "Aurora Circuit", 26, 36, 55 },
} };

struct RushGate {
    Vec3 center;
    float radius;
    float yaw; // Forward direction of the course at the gate.
};

struct SkyRush {
    int course = 0;
    std::vector<RushGate> gates;
    int passed = 0;
    float elapsed = 0;
    int perfect = 0; // Accurate airborne passes.
    float boost = 0; // Seconds left in a perfect pass speed boost.

    // Replaces the supplied game with an isolated race world.
    void begin(Survival& game, int courseIndex);
    static int gateCount(int courseIndex);
    void step(Survival& game, float seconds, Input input);
    bool finished() const { return !gates.empty() && passed == int(gates.size()); }
    int medal() const { return finished() ? RushCourses[course].medal(elapsed) : 0; }

private:
    double clock_ = 0;
};

} // namespace snakecraft::wild
