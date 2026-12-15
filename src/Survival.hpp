#pragma once

#include "Kingdom.hpp"
#include "Terrain.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace snakecraft::wild {

inline constexpr float CycleSeconds = 75.f, NightStart = 47.f;
inline constexpr float DashTime = .32f, DashDelay = 2.2f;
inline constexpr float FireRadius = 7.f, FireDuration = 50.f;
inline constexpr float HeadRadius = .48f, LinkSpacing = .56f;
inline constexpr int FireCost = 2, ShieldCost = 1;

enum class Kind { Tree, Rock, Ore, Apple, Golden };
enum class Status { Playing, Won, Dead };
enum class Event {
    Bite,
    Gold,
    Mine,
    Shield,
    Fire,
    Jump,
    Hit,
    Block,
    Dusk,
    Dawn,
    Error,
    Win,
    Death,
    Star,
    Hatch,
    Glide,
    Pulse,
    Defeat,
    Boss,
    Visit,
    Warning,
    Dash,
    Frenzy
};

struct Input {
    float turn = 0; // -1 left, +1 right
    bool sprint = false, brake = false, mine = false; // held
    bool jump = false, craft = false, build = false; // pressed
    bool glide = false; // held
    bool pulse = false; // pressed
    bool dash = false; // pressed
};

// Node, Wolf and Fire positions are grounded at their bases. Body points are centers.
struct Node {
    Kind kind;
    Vec3 pos;
    float radius;
    float size;
};
struct Wolf {
    Vec3 pos;
    float yaw = 0;
    float stun = 0;
};
struct Fire {
    Vec3 pos;
    float remaining = FireDuration;
};

class Survival {
public:
    explicit Survival(unsigned seed);
    void step(float seconds, Input input);
    void continueEndless();
    bool upgrade(Upgrade stat);
    bool evolve(Form form);
    bool service(int option);

    [[nodiscard]] Vec3 head() const { return body.front(); }
    [[nodiscard]] float phase() const;
    [[nodiscard]] bool night() const { return phase() >= NightStart; }
    [[nodiscard]] int day() const { return 1 + static_cast<int>(elapsed / CycleSeconds); }
    [[nodiscard]] bool airborne() const { return lift_ > 0; }
    [[nodiscard]] bool gliding() const { return glideRemaining_ > 0; }
    [[nodiscard]] int starCount() const { return std::popcount(starMask); }
    [[nodiscard]] bool hasCompanion() const { return starMask == 7; }
    [[nodiscard]] float fireProtectionSeconds() const;
    [[nodiscard]] bool protectedByFire() const { return fireProtectionSeconds() > 0; }
    [[nodiscard]] const Node* miningTarget() const;
    [[nodiscard]] bool save(const std::filesystem::path& path) const;
    [[nodiscard]] static std::optional<Survival> load(const std::filesystem::path& path);

    unsigned seed;
    Realm realm;
    std::array<Vec3, 3> stars { };
    unsigned starMask = 0;
    std::vector<Vec3> body;
    std::vector<Node> nodes;
    std::vector<Wolf> wolves;
    std::vector<Fire> fires;
    float dashRemaining = 0, dashCooldown = 0;
    float chainTime = 0, frenzy = 0;
    int chain = 0;
    std::vector<Event> events; // New cues from the most recent call to step().
    Status status = Status::Playing;
    bool shield = false, endless = false;
    int wood = 0, ore = 0, score = 0, eaten = 0;
    float yaw = 0, speed = 0, elapsed = 0, hurt = 0;
    float health = 100, hunger = 100, stamina = 100;
    std::string message;
    float messageTime = 0;

private:
    friend struct SkyRush;
    friend struct Whalesong;
    void populate();
    void updateRealm(float dt, bool pulse);
    void castPulse();
    void writeRealm(std::ostream& out) const;
    bool readRealm(std::istream& in);
    void migrateRealm();
    float random();
    bool spawn(Kind kind);
    void prepare();
    void placeStars();
    void collectStar();
    void simulate(float dt, Input input);
    void move(float dt, Input input, float skyHeight = 0);
    void gather();
    void build();
    void encounter(float dt);
    void damage(float amount, const char* reason);
    void announce(Event cue, const char* text);
    void eat(std::size_t index);
    void followTrail(float dt);
    void releasePack();

    std::deque<Vec3> trail_; // Ground-relative head positions, newest first.
    std::uint32_t rng_;
    float lift_ = 0, verticalSpeed_ = 0, harvestDelay_ = 0, travel_ = 0;
    double time_ = 0;
    bool exhausted_ = false;
    float glideRemaining_ = 0;
    bool starAnnouncement_ = false;
};

} // namespace snakecraft::wild
