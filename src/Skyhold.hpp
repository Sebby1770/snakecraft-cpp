#pragma once
#include "SkyMap.hpp"
#include <bit>
#include <filesystem>
#include <optional>
#include <vector>

namespace snakecraft::wild {

struct District {
    const char *name, *effect;
    int wood, gems;
};

inline constexpr District Districts[] = { { "Forge", "Stronger firebolts", 4, 2 },
    { "Windmill", "Faster flight and dashes", 4, 1 }, { "Orchard", "Regrow lost hearts", 5, 1 },
    { "Observatory", "Longer aim and treasure radar", 3, 3 },
    { "Dragon roost", "Hatch a fire-breathing ally", 6, 4 },
    { "Lighthouse", "Faster shield recharge", 4, 2 } };
inline constexpr const char* Crew[] { "Postmaster", "Juniper", "Flint", "Tinsel", "Coco", "Sol", "Moss",
    "Ash", "Lyra" };
enum class SkyTrial { Town, Rings, Battle, Sparks, Dragon };
inline constexpr SkyTrial Trials[] { SkyTrial::Town, SkyTrial::Rings, SkyTrial::Battle, SkyTrial::Sparks,
    SkyTrial::Rings, SkyTrial::Battle, SkyTrial::Sparks, SkyTrial::Battle, SkyTrial::Rings,
    SkyTrial::Dragon };
inline constexpr unsigned Fleet = 0x1fe;

struct SkyLedger {
    unsigned freed = 0, chests = 0, endings = 0;
    int wood = 0, gems = 0, record = 0;
    std::array<int, 6> levels { };
    std::array<int, 10> progress { };
    std::array<float, 30> respawn { };
    float clock = 0;
    bool operator==(const SkyLedger&) const = default;
    int residents() const { return std::popcount(freed); }
    int rank() const;
    bool safe(int i) const { return i == 0 || (i == 9 ? endings != 0 : (freed & (1u << i)) != 0); }
    bool build(int site);
    bool save(const std::filesystem::path& dir) const;
    static std::optional<SkyLedger> load(const std::filesystem::path& dir);
};

struct Pilot {
    bool left = false, right = false, fast = false, brake = false, rise = false, sink = false;
    bool guide = false, shoot = false, dash = false, shield = false;
};
struct Raider {
    Vec3 p;
    int type, hp, maxHp;
    float yaw = 0, timer = 0, hurt = 0, phase = 0;
    bool dragon() const { return type == 3; }
    float warning() const { return std::clamp(1.f - timer / .88f, 0.f, 1.f); }
};

struct Bolt {
    Vec3 p, velocity;
    float life;
    int damage;
    bool hostile;
};

enum class SkyEvent {
    Resource,
    Treasure,
    Gate,
    Restart,
    Hit,
    Shield,
    Dash,
    Fire,
    Attack,
    Destroy,
    Arrival,
    Blocked,
    Dragon,
    Fury,
    Reflected
};
enum class SkyState { Flying, Saved, Down, Choice, Reward, Over };
struct Skyhold {
    explicit Skyhold(SkyLedger journal = { }, bool defense = false);
    SkyLedger log;
    bool patrol = false, started = false, hunting = false;
    SkyState state = SkyState::Flying;
    int target = 1, region = -1, wave = 1, score = 0, power = 0, armor = 0, haste = 0;
    int hp = 6;
    float yaw = 0, speed = 0, lift = 0, elapsed = 0, cooldown = 0, shield = 0, guard = 0, hurt = 0, dash = 0,
          boost = 0;
    float flash = 0, ringTime = 0;
    Vec3 burst;
    std::vector<Vec3> body;
    std::vector<Raider> enemies;
    std::vector<Bolt> shots;
    std::vector<SkyEvent> events;
    Vec3 head() const { return body.front(); }
    int maxHp() const { return 6 + armor * 2 + log.residents() / 3; }
    int count(int isle) const;
    int aim() const;
    int current() const;
    Vec3 destination() const;
    Vec3 marker(int island, int index) const;
    static Vec3 crate(int index);
    static Vec3 chest(int island);
    static float floor(Vec3 p);
    float night() const;
    float dusk() const;
    float range() const { return 22.f + log.levels[3] * 6; }
    int phase() const;
    bool isBoss() const { return !enemies.empty() && enemies.front().dragon(); }
    void step(float dt, Pilot pilot);
    bool select(int isle, bool warp = false);
    void resume();
    void revive();
    void conclude(bool freeDragon);
    void boon(int choice);
    void next();

private:
    float regen_ = 0, ally_ = 0;
    int phase_ = 0;
    void warpTo(int i);
    void patrolWave();
    void tick(float dt, Pilot pilot);
    void fly(float dt, Pilot in);
    void enter(int island);
    void combat(float dt, bool fire);
    void attack(Raider& enemy);
    void complete();
    void settle();
};
} // namespace snakecraft::wild
