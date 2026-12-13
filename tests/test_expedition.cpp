#include "Expedition.hpp"

#include <SDL_image.h>

#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

using namespace snakecraft;
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

struct Session {
    fs::path data =
        fs::temp_directory_path() / ("snakecraft-island-" + std::to_string(std::random_device { }()));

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

// Read the center of the viewport, away from the HUD. Comparing frames from
// the same run avoids relying on a platform-specific reference image.
std::vector<Uint32> view(Expedition& app, SDL_Renderer* renderer)
{
    app.render();
    SDL_Rect area { ScreenW / 2 - 160, ScreenH / 2 - 90, 320, 180 };
    std::vector<Uint32> frame(area.w * area.h);
    if (SDL_RenderReadPixels(renderer, &area, SDL_PIXELFORMAT_ARGB8888, frame.data(), area.w * 4) != 0)
        throw std::runtime_error(SDL_GetError());
    return frame;
}

void play(Expedition& app, SDL_Renderer* renderer)
{
    auto key = [&](SDL_Keycode k, Uint32 type) {
        SDL_Event e { };
        e.type = type;
        e.key.keysym.sym = k;
        app.event(e);
    };
    auto press = [&](SDL_Keycode k) {
        key(k, SDL_KEYDOWN);
        key(k, SDL_KEYUP);
    };
    auto frames = [&](int count) {
        for (int i = 0; i < count; ++i)
            app.advance(.03);
    };
    auto page = [&](Page next, const char* message) {
        require(app.page() == next, message);
        app.render(); // Layout the next set of buttons before sending menu input.
    };

    page(Page::Home, "Expected Survival home screen");
    int row = 0;
    for (auto target : { Page::Help, Page::Options, Page::Classic }) {
        ++row;
        for (int i = 0; i < row; ++i)
            press(SDLK_DOWN);
        press(SDLK_RETURN);
        page(target, "Home navigation opened the wrong screen");
        press(SDLK_ESCAPE);
        page(Page::Home, "Escape should return to Survival");
    }
    press(SDLK_RETURN);
    page(Page::Play, "New Survival should launch the island");
    frames(30);
    const auto& game = app.game();
    require(app.running() && app.ready() && game.elapsed == 0, "Ready screen must wait for input");
    const auto front = view(app, renderer);
    key(SDLK_z, SDL_KEYDOWN);
    require(view(app, renderer) != front, "Z should look behind the snake");
    key(SDLK_z, SDL_KEYUP);
    require(view(app, renderer) == front, "Release Z to restore the chase camera");
    SDL_Event drag { };
    drag.type = SDL_MOUSEBUTTONDOWN;
    drag.button.button = SDL_BUTTON_RIGHT;
    app.event(drag);
    SDL_Event motion { };
    motion.type = SDL_MOUSEMOTION;
    motion.motion.xrel = 160;
    app.event(motion);
    require(view(app, renderer) != front, "Right drag should orbit the snake");
    drag.type = SDL_MOUSEBUTTONUP;
    app.event(drag);
    press(SDLK_v);
    require(app.ready() && game.elapsed == 0, "Looking around should not start the run");
    press(SDLK_v);
    press(SDLK_v);
    const auto initialLength = game.body.size();
    key(SDLK_e, SDL_KEYDOWN);
    frames(8);
    auto before = view(app, renderer);
    frames(102);
    key(SDLK_e, SDL_KEYUP);
    auto after = view(app, renderer);
    std::size_t changed = 0;
    for (std::size_t i = 0; i < before.size(); ++i)
        changed += before[i] != after[i];
    require(changed > before.size() / 10, "Moving through the island should change the rendered view");
    require(
        !app.ready() && game.eaten == 2 && game.body.size() == initialLength + 2, "Opening fruit and growth");
    require(game.wood >= FireCost && game.ore >= ShieldCost, "Holding E should gather both recipes");

    key(SDLK_s, SDL_KEYDOWN);
    press(SDLK_c);
    frames(1);
    press(SDLK_b);
    frames(10);
    require(
        game.shield && game.fires.size() == 1 && game.protectedByFire(), "Craft shield and light campfire");
    require(game.speed == 0, "Holding S should stop the snake");
    const Vec3 camp = game.head();
    key(SDLK_a, SDL_KEYDOWN);
    frames(8);
    key(SDLK_a, SDL_KEYUP);
    require(game.yaw < 0, "A should steer left");
    key(SDLK_d, SDL_KEYDOWN);
    frames(10);
    key(SDLK_d, SDL_KEYUP);
    require(game.yaw > 0 && game.head() == camp, "D should turn right while stopped");
    press(SDLK_SPACE);
    frames(10);
    require(game.airborne() && game.head().y > camp.y, "Space should lift the snake");
    frames(30);
    key(SDLK_s, SDL_KEYUP);
    require(!game.airborne() && game.head() == camp, "Jump should land back at camp");

    const auto savedTime = game.elapsed;
    press(SDLK_F5);
    key(SDLK_w, SDL_KEYDOWN);
    frames(18);
    require(game.speed > 6 && game.stamina < 100, "Sprint should spend stamina");
    SDL_Event lost { };
    lost.type = SDL_WINDOWEVENT;
    lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    app.event(lost);
    page(Page::Paused, "Losing focus should pause the run");
    const auto pausedTime = game.elapsed;
    frames(30);
    require(game.elapsed == pausedTime, "Focus pause should freeze time");
    press(SDLK_ESCAPE);
    frames(10);
    require(app.page() == Page::Play && game.elapsed > pausedTime && game.speed < 6,
        "Resume should clear held sprint even if focus loss swallowed key-up");
    press(SDLK_ESCAPE);
    page(Page::Paused, "Escape should pause");
    press(SDLK_r);
    page(Page::Play, "Restart from pause");
    require(app.ready() && app.game().elapsed == 0, "Restart should wait at the start");
    press(SDLK_F9);
    require(app.game().head() == camp && app.game().elapsed == savedTime && app.game().shield
            && app.game().protectedByFire(),
        "F9 should restore the run saved with F5");

    // Stay at camp through dusk, then wait for the fire to burn out.
    key(SDLK_s, SDL_KEYDOWN);
    frames(1450);
    require(app.game().night() && !app.game().wolves.empty(), "Wolves should arrive at night");
    app.render();
    auto atNight = game.elapsed;
    key(SDLK_x, SDL_KEYDOWN);
    frames(10);
    require(game.elapsed > atNight + 1.4f && game.head() == camp, "Rest speeds up time at camp");
    frames(44);
    require(!game.protectedByFire(), "Rest still consumes firewood");
    auto afterFire = game.elapsed;
    frames(10);
    require(game.elapsed < afterFire + .31f, "Rest ends when the fire goes out");
    key(SDLK_x, SDL_KEYUP);
    frames(1800);
    key(SDLK_s, SDL_KEYUP);
    page(Page::End, "An idle snake eventually dies");
    require(app.game().status == Status::Dead, "Death should end the survival run");
    press(SDLK_r);
    page(Page::Play, "Restart from end screen");
    require(app.ready() && app.game().health == 100, "Retry restores health and waits for input");
    press(SDLK_RETURN);
    frames(4);
    require(!app.ready() && app.game().elapsed > 0, "Enter starts the simulation");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Expected path to desktop assets");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Expedition tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        {
            Expedition app(window.get(), canvas, session.data, 1770);
            play(app, renderer.get());
        }
        Expedition reopened(window.get(), canvas, session.data, 42);
        reopened.render();
        SDL_Event enter { };
        enter.type = SDL_KEYDOWN;
        enter.key.keysym.sym = SDLK_RETURN;
        reopened.event(enter);
        require(reopened.page() == Page::Play && reopened.game().seed == 1770 && reopened.game().shield,
            "Continue Survival should be the default after relaunching with a save");
        SDL_Event quit { };
        quit.type = SDL_QUIT;
        reopened.event(quit);
        require(!reopened.running(), "SDL quit should exit the application");
    } catch (const std::exception& e) {
        std::cerr << "Expedition test failed: " << e.what() << '\n';
        return 1;
    }
}
