#pragma once
#include "Survival.hpp"
#include <string_view>

namespace snakecraft::wild {

enum class Scene { Intro, Journey, Listen, Echo, Reply, Choice, Finale };
enum class Shot { Friends, Calf, Capital, Village, Citadel, Storm, Pod, Flight };
struct LineOfStory {
    const char* speaker;
    const char* first;
    const char* second;
    Shot shot;
};
struct Chapter {
    const char* title;
    const char* goal;
    const char* tip;
    const char* melody;
    float hour;
};
inline constexpr std::array<Chapter, 5> Chapters { { { "The fallen star", "Find the lost notes",
                                                         "Follow the gold trail to the royal bell.", "132",
                                                         16 },
    { "The lantern post", "Catch the letters", "Scoop up the paper lanterns along the coast.", "2142", 38 },
    { "A voice under glass", "Break the ice", "Press K near each frozen bell to free its voice.", "31423",
        43 },
    { "The heart of the gale", "Free the sky", "Pulse the storm eyes with K. Jump the red waves.", "431243",
        55 },
    { "The fourth note", "Guide the pod home", "Catch the guiding stars above the island.", "132413",
        65 } } };

// The campaign stores chapter checkpoints separately from Survival and the time trials.
struct Songbook {
    int unlocked = 0;
    unsigned perfect = 0, endings = 0;
    bool highRoute = false, companion = true;
    unsigned letters = 0;
    bool save(const std::filesystem::path& dir) const;
    static Songbook load(const std::filesystem::path& dir);
};

struct Letter {
    const char* task;
    const char* title;
    std::array<const char*, 4> lines;
};
inline constexpr std::array<Letter, 5> Letters {
    { { "Jump through a note", "Two ends of a scarf",
          { "I taught you to fly with a red scarf.", "You bit one end and I took the other.",
              "You flew halfway to the moon before I", "noticed you had let go." } },
        { "Dash into a lantern", "Return address",
            { "Pip says I must put an address on these.", "I wrote the place I remember best.",
                "A little hollow behind my right fin,", "exactly the size of you." } },
        { "Pulse a bell in midair", "Thin ice",
            { "Skadi sent up a recording of the ice.", "I can hear the boats bumping together.",
                "Between the second and third knocks,", "someone very small is humming." } },
        { "Dodge every shockwave", "The day the sea rose",
            { "I asked Saffron to cut the ropes.", "Each peal pulled the tide higher.",
                "If she still blames herself, tell her", "I asked twice. She saved the harbour." } },
        { "Hold Space to climb to a star", "The fourth note",
            { "I never taught you that last note.", "I heard it first the day you were born.",
                "You sang it once in your sleep.", "I've been singing it back ever since." } } }
};
struct Whalesong {
    Scene scene = Scene::Intro;
    int chapter = 0, line = 0, goal = 0, played = 0, missed = 0, listening = 0, lit = -1;
    bool highRoute = false, started = false, hint = false, assisted = false, letter = false, struck = false;
    float age = 0, pulse = 0, cooldown = 0, stagger = 0, grace = 0, beat = 0, flash = 0, error = 0;
    float elapsed = 0, waveClock = 0;
    Vec3 origin;
    std::vector<Vec3> path;
    const Chapter& info() const { return Chapters[chapter]; }
    std::string_view melody() const;
    LineOfStory speech() const;
    bool flying() const { return chapter == 4; }
    bool challenge() const { return chapter == 2 || chapter == 3; }
    Vec3 destination() const { return path[std::min(int(path.size()) - 1, goal)]; }
    float range(Vec3 point) const;
    float waveRadius() const;
    void begin(Survival& game, int index, bool high);
    void turnPage();
    void replay();
    int listen(float dt);
    bool strike(int note);
    void step(Survival& game, float dt, Input controls, bool follow);
};
}
