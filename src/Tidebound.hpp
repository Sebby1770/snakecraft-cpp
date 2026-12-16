#pragma once

#include "Riptide.hpp"
#include "Terrain.hpp"
#include <array>
#include <bit>
#include <filesystem>
#include <optional>
#include <vector>

namespace snakecraft::wild {

constexpr const char* Seas[] { "Sunlace Reef", "The Wreck of the Wren", "Bellhaven" };
constexpr const char* Hatchlings[] { "Tavi", "Fig", "Violet" };

struct TideLog {
    unsigned pearls = 0, endings = 0;
    int unlocked = 0;
    bool companion = true;
    std::array<int, 4> best { }; // hundredths, separate runs for each final route
    std::array<int, 3> scores { };
    static TideLog load(const std::filesystem::path& folder);
    bool save(const std::filesystem::path& folder) const;
    bool operator==(const TideLog&) const = default;
};

struct Swim {
    bool left = false, right = false, fast = false, brake = false, rise = false, sink = false;
    bool guide = false, dash = false, ping = false;
};

enum class TideEvent {
    Pearl,
    Sting,
    Rescue,
    Echo,
    Ring,
    Boost,
    Refill,
    Low,
    Sonar,
    Won,
    Out,
    Apple,
    Shark,
    Charge
};
enum class DiveState { Swimming, Clear, Stranded };

struct Dive {
    explicit Dive(int sea = 0, unsigned treasures = 0, bool shallows = false, bool wander = false);
    void step(float dt, Swim controls);
    bool finish(TideLog& journal) const;
    std::optional<Riptide> hunt;
    int zone;
    unsigned pearls;
    bool high, freeSwim;
    DiveState state = DiveState::Swimming;
    bool started = false, seeking = false;
    int goal = 0, stings = 0;
    std::vector<Vec3> route;
    std::vector<Vec3> body;
    Vec3 head() const { return body.front(); }
    float yaw = 0, speed = 0, lift = 0, seconds = 0;
    float air = 100, hurt = 0, surge = 0, dashCooldown = 0, pulse = 0, cooldown = 0;
    float flash = 0;
    Vec3 origin, glow;
    std::array<Vec3, 3> treasure, vents;
    std::array<Vec3, 8> jellies;
    std::array<float, 8> stunned { };
    std::array<Vec3, 3> friends;
    int jellyCount() const { return 4 + zone * 2; }
    float capacity() const { return std::popcount(pearls) >= 3 ? 135 : 100; }
    float reach() const { return std::popcount(pearls) >= 6 ? 7 : 5; }
    bool found(int i) const { return pearls & (1u << (3 * zone + i)); }
    bool atExit() const { return goal == int(route.size()) - 1; }
    int nearestPearl() const;
    Vec3 target() const;
    float gap() const { return distance(head(), target()); }
    std::vector<TideEvent> events;

private:
    void swim(float dt, Swim in);
    void tick(float dt, Swim in);
    void drift();
    bool low_ = false, refilling_ = false;
};
} // namespace snakecraft::wild
