#include "Archive.hpp"
#include "Expedition.hpp"

#include <SDL_image.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace snakecraft;
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* reason)
{
    if (!condition) throw std::runtime_error(reason);
}

struct Session {
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-rush-" + std::to_string(std::random_device { }()));

    Session()
    {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0 || TTF_Init() != 0
            || !(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG))
            throw std::runtime_error(SDL_GetError());
        check(fs::create_directory(dir), "create temporary player profile");
    }
    ~Session()
    {
        std::error_code ec;
        fs::remove_all(dir, ec);
        IMG_Quit();
        TTF_Quit();
        SDL_Quit();
    }
};

std::string bytes(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), { } };
}

struct Player {
    Expedition& app;
    SDL_Renderer* renderer;

    void key(SDL_Keycode code, bool down)
    {
        SDL_Event e { };
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = code;
        app.event(e);
    }
    void tap(SDL_Keycode code)
    {
        key(code, true);
        key(code, false);
    }
    void page(Page expected, const char* message)
    {
        check(app.page() == expected, message);
        app.render(); // Populate the menu before sending navigation keys.
    }
    std::vector<Uint32> track()
    {
        app.render();
        SDL_Rect box { ScreenW / 2 - 220, 230, 440, 320 };
        std::vector<Uint32> frame(box.w * box.h);
        if (SDL_RenderReadPixels(renderer, &box, SDL_PIXELFORMAT_ARGB8888, frame.data(), box.w * 4))
            throw std::runtime_error(SDL_GetError());
        return frame;
    }

    // Steer solely through keyboard events using the currently active gate.
    void finish(bool sprint)
    {
        tap(SDLK_RETURN);
        key(SDLK_w, sprint);
        for (int i = 0; i < 350 && app.page() == Page::Play; ++i) {
            auto race = app.race();
            check(race && !race->finished(), "race active until finish screen");
            auto delta = race->gates.at(race->passed).center - app.game().head();
            float turn = std::remainder(std::atan2(delta.x, -delta.z) - app.game().yaw, 2 * Pi);
            key(SDLK_a, turn < -.12f);
            key(SDLK_d, turn > .12f);
            app.advance(.1);
        }
        key(SDLK_a, false);
        key(SDLK_d, false);
        key(SDLK_w, false);
        page(Page::Finish, "finish screen");
        check(app.race() && app.race()->finished(), "last gate registers");
    }
};

void play(Player player, const fs::path& dir)
{
    auto& app = player.app;
    player.page(Page::Home, "fresh profile");
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_RETURN);
    player.page(Page::Courses, "select Sky Rush");
    player.tap(SDLK_RETURN);
    player.page(Page::Play, "select first course");
    app.advance(1);
    check(app.ready() && app.race() && app.race()->course == 0 && !app.race()->elapsed,
        "clock waits for a movement key");

    // Set up a real save after testing the no-save menu layout.
    Survival survival(77);
    survival.step(5.5f, { .mine = true });
    const auto slot = dir / "survival.txt";
    check(survival.save(slot), "create unrelated survival save");
    const auto previous = bytes(slot);
    player.tap(SDLK_LSHIFT);
    app.advance(.1);
    check(app.game().dashRemaining > 0 && app.race()->elapsed > 0, "dash launches the run");
    player.tap(SDLK_F5);
    player.tap(SDLK_F9);
    player.tap(SDLK_u);
    player.tap(SDLK_TAB);
    check(app.race() && app.page() == Page::Play, "survival shortcuts disabled during a race");
    player.tap(SDLK_ESCAPE);
    player.page(Page::Paused, "pause during a race");
    auto time = app.race()->elapsed;
    app.advance(1);
    check(app.race()->elapsed == time, "pause stops race clock");
    player.tap(SDLK_F5);
    player.tap(SDLK_ESCAPE);
    player.tap(SDLK_r);
    check(app.ready() && app.race() && !app.race()->elapsed && !app.game().dashCooldown, "instant restart");

    player.finish(true);
    auto best = FlightRecord::load(dir, 0);
    check(best.seconds == app.race()->elapsed && best.splits.size() == app.race()->gates.size()
            && !best.samples.empty(),
        "record time, splits and ghost");
    player.tap(SDLK_RETURN);
    player.page(Page::Play, "retry from the result screen");
    check(app.ready() && app.race() && !app.race()->elapsed, "fresh timer on retry");

    // Stay still so the replay is ahead. Toggling it without advancing the
    // simulation must change the view of the track and then restore it.
    player.key(SDLK_s, true);
    app.advance(1.1);
    player.key(SDLK_s, false);
    const auto visible = player.track();
    player.tap(SDLK_g);
    check(player.track() != visible, "hide ghost on the track");
    player.tap(SDLK_g);
    check(player.track() == visible, "show ghost again");
    player.finish(false);
    check(app.race()->elapsed > best.seconds && FlightRecord::load(dir, 0).samples == best.samples,
        "slower lap preserves best ghost");
    player.tap(SDLK_ESCAPE);
    player.page(Page::Courses, "return to course picker");
    player.tap(SDLK_DOWN);
    player.page(Page::Courses, "preview next course");
    check(app.race() && app.race()->course == 1 && !FlightRecord::load(dir, 1).seconds,
        "separate course records");
    player.tap(SDLK_RETURN);
    player.finish(true);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_RETURN);
    check(app.ready() && app.race() && app.race()->course == 2, "next course after finishing");
    player.finish(true);
    player.tap(SDLK_ESCAPE);
    player.page(Page::Courses, "return to last course");
    check(app.race() && app.race()->course == 2, "last course stays selected");
    player.tap(SDLK_ESCAPE);
    player.page(Page::Home, "leave Sky Rush");
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    check(!app.race() && bytes(slot) == previous, "racing leaves survival slot untouched");

    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_DOWN);
    player.tap(SDLK_RETURN);
    player.page(Page::Wardrobe, "open wardrobe after racing");
    player.tap(SDLK_LEFT); // Solstice
    player.tap(SDLK_LEFT); // Eclipse
    player.tap(SDLK_LEFT); // Stormheart
    player.tap(SDLK_LEFT); // Moonfin
    player.tap(SDLK_LEFT); // Aurora.
    player.tap(SDLK_RETURN);
    player.page(Page::Home, "finishing every course unlocks the Aurora outfit");
    player.tap(SDLK_F9);
    check(app.page() == Page::Play && !app.race() && app.game().body == survival.body,
        "resume survival after racing");
}
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Sky Rush UI tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        Expedition app(window.get(), canvas, session.dir, 1770);
        openArchive(app);
        play({ app, renderer.get() }, session.dir);
    } catch (const std::exception& error) {
        std::cerr << "Sky Rush UI test failed: " << error.what() << '\n';
        return 1;
    }
}
