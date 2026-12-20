#pragma once

#include "Terrain.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <vector>

namespace snakecraft::wild {
inline constexpr int SectorSize = 6;
inline constexpr int PlanetCount = 2 * SectorSize;
inline constexpr float GlobeRadius = 12;
constexpr float planetRadius(int world) { return world < SectorSize ? GlobeRadius : 18.f; }

struct Constellation {
    const char *name, *cub, *gift;
};
inline constexpr std::array<Constellation, PlanetCount> Planets { { { "Petalhome", "Pip", "One extra heart" },
    { "Honeycomb", "Nectar", "Double stardust from stars" }, { "Snowbell", "Floe", "Longer pulse shield" },
    { "Prism Deep", "Pearl", "Attract stars from further away" },
    { "Emberforge", "Flint", "Recharge pulse faster" }, { "Nightbloom", "Luna", "Close loops faster" },
    { "Sunspoke", "Fenn", "Surf faster with a star" },
    { "Lanternfen", "Wick", "Pulse to pull in stars" },
    { "Clockwork", "Cog", "Double hunter stun time" },
    { "Cloudreef", "Nimbus", "Pulse for a burst of speed" },
    { "Stormspire", "Zip", "Stars recharge pulse by 1 s" },
    { "Everdawn", "Halo", "Heal two hearts per loop" } } };
struct StarBook {
    std::array<unsigned, PlanetCount> rescued { }, locks { };
    std::array<int, 4> level { };
    int dust = 0, friendId = -1, best = 0;
    unsigned endings = 0, farEndings = 0;
    bool operator==(const StarBook&) const = default;
    int cleared() const;
    int cleared(int sector) const;
    int cubs() const;
    bool open(int world) const;
    bool upgrade(int i);
    int price(int i) const { return 5 + level[i] * 5; }
    bool save(const std::filesystem::path& dir) const;
    static std::optional<StarBook> load(const std::filesystem::path& dir);
};

struct CoilKeys {
    bool left = false, right = false, fast = false, brake = false, guide = false, coil = false, pulse = false;
};
struct StarSnake {
    // Positions are unit surface normals. Heading and camera are tangent vectors.
    Vec3 p, heading, camera;
    std::vector<Vec3> body;
    int hp = 5, score = 0, loops = 0, target = 0, binding = -1;
    float progress = 0, pulse = 0, cooldown = 0, invulnerable = 0, stun = 0, down = 0, speed = 0, hurt = 0;
    Vec3 radial;
    Vec3 focus;
    float framing = 0;
    bool powered = false, tuned = false;
};
struct Hunter {
    Vec3 p, heading;
    float timer = 0, stun = 0;
    int player = 0;
};
struct Meteor {
    Vec3 p, heading;
    float life = 0;
};
struct Spark {
    Vec3 p;
    float respawn = 0;
};
enum class OrbitEvent { Collect, Bind, Rescue, Lock, Shield, Hit, Down, Revive, Warning, Strike, Repel };
enum class OrbitState { Playing, Cleared, Lost, Time };
enum class OrbitMode { Story, Remix, Rally, Circuit };
struct PlanetCode;

struct Starcoil {
    explicit Starcoil(StarBook book = { }, int planet = 0, int players = 1, OrbitMode mode = OrbitMode::Story,
        unsigned seed = 1770);
    explicit Starcoil(int players, const PlanetCode& course);
    StarBook book;
    int world, players;
    OrbitMode mode;
    unsigned seed;
    OrbitState state = OrbitState::Playing;
    bool started = false;
    std::array<StarSnake, 2> snakes;
    std::array<Vec3, 3> sites;
    std::vector<Hunter> hunters;
    std::vector<Meteor> meteors;
    std::vector<Spark> sparks;
    std::vector<OrbitEvent> events;
    float weather = 0, elapsed = 0, burst = 0, waveTimer = 4, wave = 0;
    Vec3 flash, origin;
    unsigned rescued = 0;
    int locks = 0;
    bool rally() const { return mode == OrbitMode::Rally; }
    bool circuit() const { return mode == OrbitMode::Circuit; }
    bool boss() const { return !rally() && !circuit() && rescued == 7; }
    int count() const;
    int maxHp() const;
    float pulseTime() const;
    float goalRadius() const { return boss() ? 4.4f : 3.3f; }
    float remaining() const { return std::max(0.f, 90.f - elapsed); }
    Vec3 goal(int player) const;
    bool inReach(int player) const;
    void cycle(int player);
    void step(float seconds, std::array<CoilKeys, 2> keys);

private:
    unsigned rng_;
    Vec3 along(Vec3 p, Vec3 dir, float meters) const;
    float gap(Vec3 p, Vec3 q) const;
    float random();
    Vec3 randomPoint();
    void choose(int player);
    void populate();
    void spawn();
    void tick(float dt, std::array<CoilKeys, 2> keys);
    void steer(int player, float dt, CoilKeys input);
    void close(int player);
    void defend(float dt);
    void climate(float dt, const std::array<CoilKeys, 2>& keys);
    void hit(int player);
    void award(int player, int amount);
};
} // namespace snakecraft::wild
