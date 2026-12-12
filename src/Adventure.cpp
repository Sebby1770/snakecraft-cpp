#include "Adventure.hpp"

#include <algorithm>
#include <fstream>
#include <random>

namespace snakecraft {
namespace {

    Action movement(SDL_Keycode key)
    {
        switch (key) {
        case SDLK_w:
        case SDLK_UP:
            return Action::MoveUp;
        case SDLK_s:
        case SDLK_DOWN:
            return Action::MoveDown;
        case SDLK_a:
        case SDLK_LEFT:
            return Action::MoveLeft;
        case SDLK_d:
        case SDLK_RIGHT:
            return Action::MoveRight;
        default:
            return Action::None;
        }
    }

    bool confirm(SDL_Keycode key)
    {
        return key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE;
    }

    bool inside(const Game& g, Point p)
    {
        return p.x >= 0 && p.x < g.width() && p.y >= 0 && p.y < g.height();
    }

} // namespace

Adventure::Adventure(
    SDL_Window* window, Canvas& canvas, const std::filesystem::path& data, std::optional<unsigned> seed)
    : window_(window)
    , c_(canvas)
    , world_(canvas)
    , scores_((data / "highscores.txt").string())
    , saves_(data / "savegame.txt")
    , preferences_(data / "settings.txt")
    , seed_(seed)
    , game_(32, 18, seed.value_or(1770))
{
    Settings s;
    std::ifstream in(preferences_);
    if (in >> s.speed >> s.music >> s.effects >> s.motion && s.speed >= 0 && s.speed <= 2) settings_ = s;
    audio_.setMusic(settings_.music);
    audio_.setEffects(settings_.effects);
    saved_ = saves_.exists();
}

Adventure::~Adventure()
{
    record();
}

void Adventure::storeSettings() const
{
    std::ofstream out(preferences_);
    out << settings_.speed << ' ' << settings_.music << ' ' << settings_.effects << ' ' << settings_.motion
        << '\n';
}

bool Adventure::fullscreen() const
{
    return (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
}

void Adventure::notify(const std::string& text, Cue cue)
{
    audio_.play(cue);
    notice_ = text;
    noticeUntil_ = elapsed_ + 1.8;
}

void Adventure::change(Screen next)
{
    if (next == Screen::Settings || next == Screen::Guide || next == Screen::Scores) parent_ = screen_;
    screen_ = next;
    focus_ = 0;
    hover_ = -1;
    buttons_.clear();
    notice_.clear();
    mining_ = false;
    audio_.setPaused(next != Screen::Play && next != Screen::Title);
}

// A death can be undone. Only file the score once the player leaves that run.
void Adventure::record()
{
    if (!pendingScore_) return;
    scores_.tryAdd(
        game_.score(), static_cast<int>(game_.snakeLength()), game_.minedBlocks(), game_.builtBlocks());
    pendingScore_ = false;
}

void Adventure::begin(Game game)
{
    record();
    game_ = std::move(game);
    world_.reset();
    change(Screen::Play);
    beat_ = 0;
    ready_ = true;
    buffered_ = Action::None;
    prompt_ = "Valley 1  -  " + game_.valleyName();
    audio_.play(Cue::Start);
}

void Adventure::rewind()
{
    if (!game_.undo()) {
        notify(game_.message(), Cue::Error);
        return;
    }
    pendingScore_ = false;
    change(Screen::Play);
    world_.reset();
    beat_ = 0;
    ready_ = true;
    buffered_ = Action::None;
    prompt_ = "Rewound one move";
    audio_.play(Cue::Undo);
}

void Adventure::activate(Command cmd)
{
    switch (cmd) {
    case Command::New:
        begin(Game(32, 18, seed_ ? *seed_ : std::random_device { }()));
        break;
    case Command::Restart:
        begin(Game(game_.width(), game_.height(), game_.seed()));
        break;
    case Command::Title:
        record();
        change(Screen::Title);
        break;
    case Command::Pause:
        change(Screen::Pause);
        break;
    case Command::Resume:
        if (screen_ == Screen::Play) ready_ = false;
        change(Screen::Play);
        break;
    case Command::Guide:
        change(Screen::Guide);
        break;
    case Command::Scores:
        change(Screen::Scores);
        break;
    case Command::Settings:
        change(Screen::Settings);
        break;
    case Command::Back:
        change(parent_);
        break;
    case Command::Save:
        if (saves_.save(game_)) {
            saved_ = true;
            notify("Adventure saved", Cue::Save);
        } else
            notify("Could not save this run", Cue::Error);
        break;
    case Command::Load:
        if (auto loaded = saves_.load()) {
            begin(std::move(*loaded));
            prompt_ = "Adventure restored";
        } else
            notify(saved_ ? "Cannot read saved adventure" : "No saved adventure", Cue::Error);
        break;
    case Command::Undo:
        rewind();
        break;
    case Command::Craft: {
        bool shield = game_.hasShield();
        game_.handle(Action::CraftShield);
        bool made = !shield && game_.hasShield();
        notify(game_.message(), made ? Cue::Shield : Cue::Error);
        if (made && settings_.motion) world_.burst(game_.snakeHead(), Aqua, clock_);
        break;
    }
    case Command::Wrap:
        game_.handle(Action::ToggleWrap);
        notify(game_.message(), Cue::Select);
        break;
    case Command::Speed:
        settings_.speed = (settings_.speed + 1) % 3;
        storeSettings();
        break;
    case Command::Music:
        settings_.music = !settings_.music;
        audio_.setMusic(settings_.music);
        storeSettings();
        break;
    case Command::Effects:
        settings_.effects = !settings_.effects;
        audio_.setEffects(settings_.effects);
        storeSettings();
        break;
    case Command::Motion:
        settings_.motion = !settings_.motion;
        world_.reset();
        storeSettings();
        break;
    case Command::Fullscreen:
        if (SDL_SetWindowFullscreen(window_, fullscreen() ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
            notify("Fullscreen unavailable", Cue::Error);
        break;
    case Command::Dirt:
    case Command::Stone:
    case Command::Wood:
    case Command::Sand:
        for (int i = 0;
            i < 4 && int(game_.selectedBlock()) - int(Tile::Dirt) != int(cmd) - int(Command::Dirt); ++i)
            game_.handle(Action::CycleBlock);
        audio_.play(Cue::Select);
        break;
    }
}

int Adventure::hit(SDL_Point at) const
{
    for (size_t i = 0; i < buttons_.size(); ++i)
        if (SDL_PointInRect(&at, &buttons_[i].area)) return int(i);
    return -1;
}

void Adventure::event(const SDL_Event& e)
{
    if (e.type == SDL_QUIT) running_ = false;
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        if (screen_ == Screen::Play && !ready_) change(Screen::Pause);
        mining_ = false;
    }
    if (e.type == SDL_KEYDOWN && !e.key.repeat) key(e.key.keysym.sym);
    if (e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_SPACE) mining_ = false;
    if (e.type == SDL_MOUSEMOTION) {
        hover_ = hit({ e.motion.x, e.motion.y });
        if (screen_ != Screen::Play && hover_ >= 0 && focus_ != hover_) {
            focus_ = hover_;
            audio_.play(Cue::Select);
        }
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        int at = hit({ e.button.x, e.button.y });
        if (at >= 0) activate(buttons_[at].command);
    }
}

void Adventure::key(SDL_Keycode k)
{
    if (k == SDLK_q) {
        running_ = false;
        return;
    }
    if (k == SDLK_F11 || k == SDLK_f) {
        activate(Command::Fullscreen);
        return;
    }
    if (k == SDLK_m) {
        activate(Command::Music);
        return;
    }
    bool inRun = screen_ == Screen::Play || screen_ == Screen::Pause || screen_ == Screen::Over;
    if (inRun && k == SDLK_u) {
        rewind();
        return;
    }
    if (inRun && k == SDLK_r) {
        activate(Command::Restart);
        return;
    }
    if ((inRun || screen_ == Screen::Title) && k == SDLK_F9) {
        activate(Command::Load);
        return;
    }
    if (inRun && screen_ != Screen::Over && k == SDLK_F5) {
        activate(Command::Save);
        return;
    }

    if (screen_ != Screen::Play) {
        if (k == SDLK_ESCAPE || (k == SDLK_p && screen_ == Screen::Pause)) {
            if (screen_ == Screen::Pause)
                activate(Command::Resume);
            else if (screen_ == Screen::Over)
                activate(Command::Title);
            else if (screen_ != Screen::Title)
                activate(Command::Back);
            return;
        }
        if (buttons_.empty()) return;
        int count = static_cast<int>(buttons_.size());
        if (k == SDLK_UP || k == SDLK_w || k == SDLK_DOWN || k == SDLK_s || k == SDLK_TAB) {
            int step = k == SDLK_UP || k == SDLK_w ? -1 : 1;
            focus_ = (focus_ + step + count) % count;
            hover_ = -1;
            audio_.play(Cue::Select);
        } else if (confirm(k) || (screen_ == Screen::Settings && k == SDLK_RIGHT))
            activate(buttons_[focus_].command);
        return;
    }
    Action action = movement(k);
    if (action != Action::None) {
        turn(action);
        return;
    }
    switch (k) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        ready_ = false;
        break;
    case SDLK_p:
    case SDLK_ESCAPE:
        activate(Command::Pause);
        break;
    case SDLK_t:
        activate(Command::Wrap);
        break;
    case SDLK_SPACE:
        ready_ = false;
        mining_ = true;
        mine(false);
        break;
    case SDLK_c:
        activate(Command::Craft);
        break;
    case SDLK_e:
        if (game_.buildAhead()) {
            audio_.play(Cue::Build);
            if (settings_.motion) world_.burst(game_.pointAhead(), Gold, clock_);
        } else
            notify(game_.message(), Cue::Error);
        break;
    case SDLK_TAB:
        game_.handle(Action::CycleBlock);
        audio_.play(Cue::Select);
        break;
    default:
        break;
    }
}

void Adventure::turn(Action next)
{
    // Buffer a second corner between beats. Never reverse through the neck.
    if (!ready_ && game_.pendingDirection() != game_.direction()) {
        auto d = game_.pendingDirection();
        bool vertical = d == Direction::Up || d == Direction::Down;
        if (vertical != (next == Action::MoveUp || next == Action::MoveDown)) buffered_ = next;
    } else
        game_.handle(next);
    ready_ = false;
}

void Adventure::reward(int before)
{
    if (game_.questsCompleted() <= before) return;
    if (game_.questsCompleted() % 3 == 0) {
        ready_ = true;
        mining_ = false;
        buffered_ = Action::None;
        world_.reset();
        prompt_ = game_.message();
        notify("Quest complete!   +50 points", Cue::Quest);
    } else
        notify(game_.message(), Cue::Quest);
}

void Adventure::mine(bool held)
{
    auto p = game_.pointAhead();
    bool poison = p == game_.food() && game_.foodKind() == FoodKind::Poison;
    auto block = game_.tileAt(p);
    if (held && (!inside(game_, p) || (block == Tile::Empty && !poison))) return;
    int before = game_.questsCompleted();
    if (game_.mineAhead()) {
        if (settings_.motion)
            world_.burst(p, block == Tile::Ore ? Aqua : Gold, clock_, poison ? "Clear!" : "");
        audio_.play(Cue::Mine);
        reward(before);
    }
}

double Adventure::interval() const
{
    constexpr double steps[] = { .265, .182, .127 };
    return steps[settings_.speed] * (1.0 - std::min(.31, game_.score() * .00045));
}

void Adventure::tick()
{
    if (mining_) mine(true);
    const int score = game_.score(), before = game_.questsCompleted();
    const auto fruit = game_.foodKind();
    const bool eating = game_.pointAhead() == game_.food();
    world_.moved(game_.snake());
    bool moved = game_.tick();
    if (game_.isGameOver()) {
        pendingScore_ = true;
        change(Screen::Over);
        audio_.play(Cue::Over);
        world_.reset();
    } else if (!moved) {
        ready_ = true;
        mining_ = false;
        notice_.clear();
        prompt_ = game_.message();
        world_.reset();
        if (settings_.motion) world_.shake(clock_);
        audio_.play(Cue::Hit);
    } else {
        if (eating) {
            bool bad = fruit == FoodKind::Poison;
            int delta = game_.score() - score;
            if (settings_.motion)
                world_.burst(game_.snakeHead(), bad ? Coral : Gold, clock_,
                    (delta > 0 ? "+" : "") + std::to_string(delta));
            audio_.play(bad ? Cue::Poison : fruit == FoodKind::Golden ? Cue::Gold : Cue::Bite);
        }
        reward(before);
        if (buffered_ != Action::None) game_.handle(buffered_);
    }
    buffered_ = Action::None;
}

void Adventure::advance(double seconds)
{
    elapsed_ += seconds;
    if (screen_ != Screen::Play) return;
    if (settings_.motion) clock_ += seconds;
    if (ready_) return;
    beat_ += seconds;
    if (beat_ >= interval()) {
        beat_ -= interval();
        tick();
        if (ready_) beat_ = 0;
    }
}

} // namespace snakecraft
