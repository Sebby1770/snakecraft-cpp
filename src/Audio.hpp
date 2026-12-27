#pragma once

#include <memory>

namespace snakecraft {

enum class Cue {
    Select, Start, Bite, Gold, Poison, Mine, Build, Hit, Shield, Quest, Undo, Over, Save, Error,
    Jump, Fire, Howl, Hurt, Victory,
    Glide, Star, Hatch, Unlock, Photo, Pulse, Danger, Evolve, Town, Coins, Boss, Dash, Gate, Perfect, Frenzy, LowBell, MidBell, HighBell, SkyBell, Whale,
    Sonar, Bubble, Rescue, Launch, Firebolt, Roar, Loop, Orbit, NovaBurst, CountIn, Downbeat, Upbeat,
    DragonCall, DragonHit, DragonDodge, DragonFree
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
    void setConcert(bool enabled);
    void setRacing(bool enabled);
    void setCosmos(int mode); // -1 off, 0 explore, 1 action, 2 guardian
    void setSky(int mode); // -1 off, 0 flight, 1 combat, 2 dragon
    // -1 returns to the world score. Higher intensity adds tempo, drums and counterpoint.
    void setDragon(int kind, float intensity);
    void setWildheart(int biome, float tension); // -1 off, biomes 0..11, tension 0 calm to 1 boss
    void setOcean(int zone); // -1 returns to the land score
    void setNight(float darkness); // 0 = daylight, 1 = night
    void play(Cue cue);

private:
    struct Mixer;
    std::unique_ptr<Mixer> mixer_;
};

} // namespace snakecraft
