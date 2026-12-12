#include "Adventure.hpp"

#include <SDL_image.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {

using namespace snakecraft;
namespace fs = std::filesystem;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

struct Session {
    fs::path data = fs::temp_directory_path() / ("snakecraft-ui-" + std::to_string(std::random_device { }()));

    Session()
    {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0 || TTF_Init() != 0
            || !(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG))
            throw std::runtime_error(SDL_GetError());
        require(fs::create_directory(data), "Could not create test data directory");
    }

    ~Session()
    {
        std::error_code ec;
        fs::remove_all(data, ec);
        IMG_Quit();
        TTF_Quit();
        SDL_Quit();
    }
};

void play(Adventure& app, const fs::path& data)
{
    auto key = [&](SDL_Keycode k, Uint32 type = SDL_KEYDOWN) {
        SDL_Event e { };
        e.type = type;
        e.key.keysym.sym = k;
        app.event(e);
        app.render();
    };
    auto click = [&](int x, int y) {
        SDL_Event e { };
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = x;
        e.button.y = y;
        app.event(e);
        app.render();
    };
    // Simulate frames until an observable state change. Avoid wall-clock sleeps
    // and assumptions about the exact interval as the game speeds up.
    auto advanceUntil = [&](auto done) {
        for (int i = 0; i < 300 && !done(); ++i)
            app.advance(.02);
        require(done(), "Timed out waiting for a game state change");
        app.render();
    };

    app.render();
    require(app.running() && app.screen() == Screen::Title, "Expected the title screen");
    click(320, 505);
    require(app.screen() == Screen::Guide, "Clicking How to Play should open the guide");
    key(SDLK_ESCAPE);
    key(SDLK_UP);
    key(SDLK_RETURN);
    require(app.screen() == Screen::Settings, "Up wraps to Settings");
    key(SDLK_RIGHT);
    key(SDLK_m);
    int speed;
    bool music, effects, motion;
    require(std::ifstream(data / "settings.txt") >> speed >> music >> effects >> motion && speed == 2
            && !music && effects && motion,
        "Settings must persist");
    key(SDLK_ESCAPE);
    key(SDLK_RETURN);
    const Game& game = app.game();
    app.advance(3);
    require(app.screen() == Screen::Play && app.ready() && game.ticks() == 0,
        "New Adventure waits for a movement or Enter");
    key(SDLK_RETURN);
    key(SDLK_UP);
    key(SDLK_LEFT);
    advanceUntil([&] { return game.ticks() == 1; });
    require(game.direction() == Direction::Up, "First turn was lost");
    advanceUntil([&] { return game.ticks() == 2; });
    require(game.direction() == Direction::Left, "Buffered turn was lost");

    key(SDLK_r);
    key(SDLK_RETURN);
    advanceUntil([&] { return game.foodsEaten() == 1; });
    require(game.score() == 10 && game.questProgress() == 1, "First bite updates the score and quest");
    const auto savedHead = game.snakeHead();
    SDL_Event focus { };
    focus.type = SDL_WINDOWEVENT;
    focus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    app.event(focus);
    app.advance(1);
    app.render();
    require(app.screen() == Screen::Pause && game.snakeHead() == savedHead, "Focus loss pauses play");
    key(SDLK_F5);
    key(SDLK_ESCAPE);
    key(SDLK_r);
    require(game.score() == 0, "Retry clears the score");
    key(SDLK_F9);
    require(app.ready() && game.snakeHead() == savedHead && game.score() == 10, "F9 restores paused save");
    click(1300, 395);
    require(game.selectedBlock() == Tile::Stone, "Clicking the inventory selects stone");

    // A known stretch of rock makes the hold/release test independent of map generation.
    Game tunnel(32, 18, 1);
    const auto p = tunnel.pointAhead();
    tunnel.setTile(p, Tile::Stone);
    tunnel.setTile({ p.x + 1, p.y }, Tile::Ore);
    tunnel.setTile({ p.x + 2, p.y }, Tile::Dirt);
    require(SaveManager(data / "savegame.txt").save(tunnel), "Could not set up mining run");
    key(SDLK_F9);
    key(SDLK_SPACE);
    require(game.inventory().stone == 1, "Mining starts immediately");
    advanceUntil([&] { return game.ticks() == 2; });
    key(SDLK_SPACE, SDL_KEYUP);
    require(game.inventory().ore == 1 && game.minedBlocks() == 2, "Holding Space mines continuously");
    key(SDLK_c);
    require(game.hasShield(), "C equips a shield");
    advanceUntil([&] { return app.ready(); });
    require(!game.hasShield() && game.lives() == 3, "Releasing Space leaves the next block intact");

    for (int lives = 2; lives >= 0; --lives) {
        key(SDLK_RETURN);
        advanceUntil([&] { return app.ready() || app.screen() == Screen::Over; });
        require(game.lives() == lives, "Each crash costs one life");
    }
    const auto scores = (data / "highscores.txt").string();
    require(app.screen() == Screen::Over && ScoreStore(scores).entries().empty(),
        "A reversible death cannot post a score");
    key(SDLK_u);
    require(app.screen() == Screen::Play && app.ready() && game.lives() == 1, "U undoes a death");
    key(SDLK_RETURN);
    advanceUntil([&] { return app.screen() == Screen::Over; });
    key(SDLK_ESCAPE);
    ScoreStore results(scores);
    require(
        app.screen() == Screen::Title && results.entries().size() == 1 && results.bestScore() == game.score(),
        "Leaving the run posts its score once");
    key(SDLK_UP);
    key(SDLK_UP);
    key(SDLK_RETURN);
    require(app.screen() == Screen::Scores, "High Scores should open");
    key(SDLK_ESCAPE);
    key(SDLK_RETURN);
    require(app.screen() == Screen::Play && game.score() == 0 && game.tileAt(p) == Tile::Stone,
        "Continue restores the most recent save");
    key(SDLK_q);
    require(!app.running(), "Q should exit");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Expected path to desktop assets");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Snakecraft tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        Adventure app(window.get(), canvas, session.data, 1770);
        play(app, session.data);
    } catch (const std::exception& e) {
        std::cerr << "Desktop test failed: " << e.what() << '\n';
        return 1;
    }
}
