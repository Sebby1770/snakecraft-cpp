#pragma once

#include <memory>

namespace snakecraft {

enum class Cue {
    Select, Start, Bite, Gold, Poison, Mine, Build, Hit, Shield, Quest, Undo, Over, Save, Error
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
    void play(Cue cue);

private:
    struct Mixer;
    std::unique_ptr<Mixer> mixer_;
};

} // namespace snakecraft
