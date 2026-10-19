#pragma once

#include <cstdint>

namespace snakecraft {

struct Vec2 {
    float x = 0.f;
    float z = 0.f;
};

// 80 m of jungle floor. Height and moisture are pure functions of the seed.
class Jungle {
public:
    static constexpr float kHalf = 40.f;
    static constexpr float kRiverZ = 18.f;
    static constexpr float kRiverHalfWidth = 3.2f;

    explicit Jungle(unsigned seed);

    [[nodiscard]] unsigned seed() const { return seed_; }
    [[nodiscard]] float height(float x, float z) const;
    [[nodiscard]] float moisture(float x, float z) const;
    [[nodiscard]] bool inRiver(float x, float z) const;
    [[nodiscard]] bool onVine(float x, float z) const;
    [[nodiscard]] bool inThorns(float x, float z) const;
    [[nodiscard]] Vec2 nest() const { return nest_; }
    [[nodiscard]] Vec2 thorn(int index) const;
    [[nodiscard]] int thornCount() const { return 3; }

private:
    [[nodiscard]] float hash(int ix, int iz, float salt) const;
    [[nodiscard]] float noise(float x, float z, float salt) const;

    unsigned seed_ = 1;
    Vec2 nest_ { 0.f, -6.f };
};

} // namespace snakecraft
