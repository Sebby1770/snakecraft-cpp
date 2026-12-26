#pragma once

#include "Wildsong.hpp"
#include "Dragonwake.hpp"

#include <array>
#include <bit>
#include <deque>
#include <filesystem>
#include <optional>
#include <vector>

namespace snakecraft::wild {

inline constexpr std::array<const char*, RegionCount> RangeGifts { "Rescues heal two hearts",
    "Stars give double dust", "Longer pulse shield", "Faster swimming", "Faster pulse recharge",
    "Pulse restores energy", "Faster sprint", "Attract distant stars", "Hunters drop double dust",
    "Faster flight", "Stars recharge your pulse", "Stars heal one heart" };

inline constexpr float CruiseHeight = 22, SummitHeight = 116;

struct RangeKeys {
    bool left = false, right = false, fast = false, brake = false;
    bool guide = false, soar = false, pulse = false, dash = false;
};

enum class RangeGoal { Nest, Beacon, Town, Boss, Pin, Song };
struct RangeTarget {
    RangeGoal kind = RangeGoal::Nest;
    int region = 0, index = 0;
    Vec3 p;
};

struct RangeSnake {
    // Centres in metres. Head is canonical, the trail stays contiguous even across a seam.
    Vec3 p;
    std::vector<Vec3> body;
    float yaw = 0, speed = 0, lift = 0, energy = 100;
    float cooldown = 0, pulse = 0, hurt = 0, down = 0;
    int hp = 6, spirit = -1;
    float race = 0, dash = 0, recharge = 0, flash = 0;
    bool aspect(int family) const { return spirit >= 0 && spirit % 4 == family; }
    RangeTarget target;
    bool tired = false, arrived = false;
};
struct RangeHunter {
    Vec3 p;
    float yaw = 0, respawn = 0, charge = 0;
    int region = 0;
    Vec3 home;
    float phase = 0;
};
struct RangeSpark {
    Vec3 p;
    float respawn = 0;
};
enum class RangeEvent {
    Collect,
    Rescue,
    Beacon,
    Relic,
    Visit,
    Pulse,
    Defeat,
    Hit,
    Down,
    Revive,
    Warning,
    Strike,
    Victory,
    Arrive,
    Dash,
    Gate,
    Befriend,
    Wonder,
    Updraft,
    FinishSong
};
struct RangeNotice {
    RangeEvent type;
    int player, region;
    int nest = 0;
};

struct Evercoil {
    explicit Evercoil(int players = 1);
    int players;
    bool started = false, won = false;
    float elapsed = 0;
    std::array<RangeSnake, 2> snakes;
    std::array<unsigned, RegionCount> rescued { };
    unsigned visited = 1, beacons = 0, relics = 0, wonders = 0;
    std::array<int, RegionCount> best { };
    unsigned buildings = 0, chorus = 0;
    std::array<int, DragonCount> dragonStars { };
    std::array<int, 2> dragonForm { -1, -1 };
    int freedDragons() const;
    bool atRoost(int kind) const;
    bool dragonFlying(int player) const { return dragonForm[player]>=0 && snakes[player].lift>2; }
    bool inPulse(int player, Vec3 target) const;
    float dashDelay(int player) const;
    float pulseDelay(int player) const;
    int completeFlight(const DragonFlight& flight);
    bool equipDragon(int player, int kind);
    int dust = 0, defeated = 0;
    std::array<int, 3> level { };
    std::vector<RangeHunter> hunters;
    std::vector<RangeSpark> sparks;
    std::vector<RangeNotice> events;
    Vec3 boss;
    int bossHp = 6;
    float bossTimer = 4, bossHurt = 0;

    int cubs() const;
    int songs() const;
    int medals() const;
    bool built(int slot) const { return buildings & (1u << slot); }
    bool build(int slot);
    bool bond(int player, int region);
    void startSong(int player, int region);
    int maxHp() const { return 6 + 2 * level[0]; }
    float pulseTime() const { return 2.8f - .4f * level[2]; }
    float pulseRange() const { return 24.f + 6 * level[2]; }
    bool bossActive() const { return std::popcount(beacons) == RegionCount && !won; }
    int region(int player) const;
    int town(int player) const; // -1 when outside the town's sanctuary
    int price(int slot) const;
    bool upgrade(int player, int slot);
    void setPlayers(int count);
    void towardTown(int player, int region);
    void cycle(int player);
    void select(int player, int region);
    void mark(int player, Vec3 p);
    void step(float seconds, std::array<RangeKeys, 2> keys);
    bool save(const std::filesystem::path& dir) const;
    static std::optional<Evercoil> load(const std::filesystem::path& dir, int players = 1);

private:
    bool secondJoined_ = false;
    std::array<std::deque<Vec3>, 2> path_;
    std::array<float, 2> protection_ { };
    void place(int player, Vec3 p, float yaw);
    void trail(int player);
    void populate();
    void choose(int player);
    void tick(float dt, std::array<RangeKeys, 2> keys);
    void move(int player, float dt, RangeKeys keys);
    void gather(int player);
    void combat(float dt);
    void hurt(int player);
    void songStep(int player, float dt);
};
} // namespace snakecraft::wild
