#pragma once
#include "RangeMap.hpp"
#include <vector>

namespace snakecraft::wild {
struct Dragon {
    const char* name;
    const char* title;
    const char* story;
    const char* ending;
    const char* gift;
    const char* warning;
    int region;
    int seals;
    unsigned color;
};

inline constexpr int DragonCount = 4;
inline constexpr Dragon Dragons[DragonCount] {
    { "Cindra", "Keeper of the forge", "Her first flame lit every hearth in Haven.",
        "The forge sings again. Nobody sleeps cold tonight.", "Dashes recharge one second faster",
        "Watch for the walls of fire.", 4, 9, 0xff9454 },
    { "Nival", "Keeper of the tides", "He froze the sea to save a single fishing boat.",
        "The ice cracks. A little boat sails home.", "Flight costs half the energy",
        "Ice splits the sky down the middle.", 2, 11, 0x63eafa },
    { "Voltara", "Keeper of thunder", "She hid the last note of spring inside a storm.",
        "The storm breaks into a thousand birdsongs.", "Pulse recharges twice as fast",
        "Lightning sweeps from side to side.", 10, 13, 0xc098ff },
    { "Yara", "Keeper of the canopy", "Every forest grew from a seed beneath his wing.",
        "The roots let go. Four shadows cross the sun.", "Stars restore one heart",
        "Thorns close in from both sides.", 11, 15, 0x9ef48c }
};

inline constexpr float CrossingTime = 2.45f;
inline constexpr int LaneCount = 5;
enum class SkyObject { Star, Spike, Heart };
struct SkyDrop {
    SkyObject type;
    int lane;
    float remaining;
};
struct FlightPilot {
    int lane = 2, charge = 0, catches = 0, strikes = 0;
    float x = 2, bank = 0, shield = 0, reload = 0, hurt = 0, glow = 0;
};
enum class ClashCue { Star, Impact, Shield, Bolt, Counter, Heart, Win, Loss };
struct ClashEffect {
    int pilot, lane;
    ClashCue cue;
    float age = 0;
    bool sounded = false;
};

// One flight is a short, self-contained event over the living map. Both
// pilots see the same hazards and share the flock's health and objective.
struct DragonFlight {
    int kind = 0, players = 1, life = 0, maxLife = 0, seals = 0, goal = 0, wave = 0, deflected = 0;
    float time = 0, nextWave = 0, hit = 0, impact = 0;
    bool assist = false;
    std::array<FlightPilot, 2> pilots;
    std::vector<SkyDrop> drops;
    std::vector<ClashEffect> effects;
    static constexpr float Limit = 60;
    void begin(int dragon, int count, bool gentle = false);
    bool won() const { return goal > 0 && seals == 0; }
    bool done() const { return won() || life <= 0 || time >= Limit; }
    float progress() const { return goal ? 1.f - float(seals) / goal : 0; }
    void steer(int player, int direction);
    bool pulse(int player);
    void step(float seconds);
    int medals() const;

private:
    void sendWave();
    void breakSeal(int player, int amount);
    void collide(const SkyDrop& item);
    void tick(float dt);
};
} // namespace snakecraft::wild
