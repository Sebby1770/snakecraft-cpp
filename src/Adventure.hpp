#pragma once

#include "Audio.hpp"
#include "SaveManager.hpp"
#include "ScoreStore.hpp"
#include "World.hpp"

#include <optional>

namespace snakecraft {

enum class Screen { Title, Play, Pause, Over, Guide, Scores, Settings };

class Adventure {
public:
    Adventure(SDL_Window* window, Canvas& canvas, const std::filesystem::path& data,
        std::optional<unsigned> seed = { });
    ~Adventure();
    void event(const SDL_Event& e);
    void advance(double seconds);
    void render();
    bool running() const { return running_; }
    Screen screen() const { return screen_; }
    const Game& game() const { return game_; }
    bool ready() const { return ready_; }

private:
    enum class Command {
        New,
        Load,
        Save,
        Guide,
        Scores,
        Settings,
        Back,
        Resume,
        Title,
        Restart,
        Undo,
        Craft,
        Speed,
        Music,
        Effects,
        Motion,
        Fullscreen,
        Pause,
        Wrap,
        Dirt,
        Stone,
        Wood,
        Sand
    };
    struct Button {
        SDL_Rect area;
        Command command;
    };
    struct Settings {
        int speed = 1;
        bool music = true, effects = true, motion = true;
    };

    void change(Screen screen);
    void activate(Command cmd);
    void key(SDL_Keycode key);
    void turn(Action action);
    void mine(bool held);
    void tick();
    void begin(Game game);
    void record();
    void rewind();
    void reward(int before);
    void notify(const std::string& text, Cue cue);
    void storeSettings() const;
    double interval() const;
    bool fullscreen() const;

    void title();
    void hud();
    void overlay();
    void guide();
    void scoreboard();
    void options();
    void button(Command cmd, const std::string& label, SDL_Rect rect, Sprite icon = Sprite::Count,
        const std::string& value = "");
    void control(int x, const std::string& key, const std::string& label, Color color = Ivory);
    int hit(SDL_Point at) const;

    SDL_Window* window_;
    Canvas& c_;
    World world_;
    Audio audio_;
    ScoreStore scores_;
    SaveManager saves_;
    std::filesystem::path preferences_;
    Settings settings_;
    std::optional<unsigned> seed_;
    Game game_;
    Screen screen_ = Screen::Title, parent_ = Screen::Title;
    bool running_ = true, ready_ = true, mining_ = false, saved_ = false;
    bool pendingScore_ = false;
    Action buffered_ = Action::None;
    std::vector<Button> buttons_;
    int focus_ = 0, hover_ = -1;
    double elapsed_ = 0, clock_ = 0, beat_ = 0, noticeUntil_ = 0;
    std::string notice_, prompt_;
};

} // namespace snakecraft
