#pragma once

#include <memory>

namespace snakecraft {

enum class Cue {
    Select, Start, Bite, Gold, Poison, Mine, Build, Hit, Shield, Quest, Undo, Over, Save, Error,
    Jump, Fire, Howl, Hurt, Victory,
    Glide, Star, Hatch, Unlock, Photo, Pulse, Danger, Evolve, Town, Coins, Boss, Dash, Gate, Perfect, Frenzy, LowBell, MidBell, HighBell, SkyBell, Whale,
    Sonar, Bubble, Rescue
};

// Construct after SDL audio initialization and destroy before SDL_Quit.
class Audio {
public:
    Audio();
    ~Audio();

    [[nodiscard]] bool available() const;
    void setMusic(bool enabled);
    void setEffects(bool enabled);
    void setPaused(bool paused);
    void setWilderness(bool enabled);
    void setStory(bool enabled);
    void setRacing(bool enabled);
    void setOcean(int zone); // -1 returns to the land score
    void setNight(float darkness); // 0 = daylight, 1 = night
    void play(Cue cue);

private:
    struct Mixer;
    std::unique_ptr<Mixer> mixer_;
};

} // namespace snakecraft
