#include "Archive.hpp"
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

// Frame comparisons use the same renderer and frozen game state.
std::vector<Uint32> view(Expedition& app, SDL_Renderer* renderer,
    SDL_Rect area = { ScreenW / 2 - 160, ScreenH / 2 - 90, 320, 180 })
{
    app.render();
    std::vector<Uint32> frame(area.w * area.h);
    if (SDL_RenderReadPixels(renderer, &area, SDL_PIXELFORMAT_ARGB8888, frame.data(), area.w * 4) != 0)
        throw std::runtime_error(SDL_GetError());
    return frame;
}

void checkPhoto(const fs::path& folder, const std::vector<Uint32>& clean)
{
    fs::path file;
    for (const auto& entry : fs::directory_iterator(folder)) {
        require(file.empty() && entry.path().extension() == ".png", "Expected a single saved PNG");
        file = entry.path();
    }
    auto* source = SDL_RWFromFile(file.string().c_str(), "rb");
    if (!source) throw std::runtime_error(SDL_GetError());
    Surface photo(IMG_LoadPNG_RW(source));
    SDL_RWclose(source);
    require(photo && photo->w == 1440 && photo->h == 810, "Photo should decode at native resolution");
    Surface pixels(SDL_ConvertSurfaceFormat(photo.get(), SDL_PIXELFORMAT_ARGB8888, 0));
    if (!pixels) throw std::runtime_error(SDL_GetError());
    // Ignore alpha and allow for a few rounding differences in additive glows.
    const auto* start = static_cast<const Uint8*>(pixels->pixels);
    std::size_t changed = 0;
    for (int y = 0; y < pixels->h; ++y) {
        auto row = reinterpret_cast<const Uint32*>(start + y * pixels->pitch);
        for (int x = 0; x < pixels->w; ++x)
            changed += ((row[x] ^ clean[y * ScreenW + x]) & 0xffffff) != 0;
    }
    require(changed < clean.size() / 500, "Saved photo should match the scene without guides");
}

void play(Expedition& app, SDL_Renderer* renderer, const fs::path& data)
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
    const SDL_Rect portrait { 850, 160, 320, 240 };
    const SDL_Rect titleSnake { 739, 467, 193, 167 }; // Centre the sample on Sprout's nose in Starcoil.
    const auto defaultTitle = view(app, renderer, titleSnake);
    int row = 5; // Sky Rush follows New Survival.
    for (auto target : { Page::Wardrobe, Page::Help, Page::Options, Page::Classic }) {
        ++row;
        for (int i = 0; i < row; ++i)
            press(SDLK_DOWN);
        press(SDLK_RETURN);
        page(target, "Home navigation opened the wrong screen");
        if (target == Page::Wardrobe) {
            const auto sprout = view(app, renderer, portrait);
            press(SDLK_d);
            const auto lagoon = view(app, renderer, portrait);
            require(lagoon != sprout, "D should preview Lagoon on the snake");
            press(SDLK_a);
            require(view(app, renderer, portrait) == sprout, "A should return to Sprout");
            press(SDLK_d);
            press(SDLK_RETURN);
            page(Page::Home, "Equip Lagoon and return home");
            require(view(app, renderer, titleSnake) != defaultTitle, "Equipping Lagoon should change the title portrait");
            press(SDLK_DOWN);
            press(SDLK_DOWN);
            press(SDLK_DOWN);
            press(SDLK_DOWN);
            press(SDLK_DOWN);
            press(SDLK_DOWN);
            press(SDLK_RETURN);
            page(Page::Wardrobe, "Reopen wardrobe");
            require(view(app, renderer, portrait) == lagoon, "Reopened wardrobe should show equipped Lagoon");
            press(SDLK_d);
            press(SDLK_RETURN);
            page(Page::Wardrobe, "A locked outfit should keep the wardrobe open");
        }
        press(SDLK_ESCAPE);
        page(Page::Home, "Escape should return to Survival");
    }
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_DOWN);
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

    key(SDLK_SPACE, SDL_KEYDOWN);
    frames(38);
    require(game.gliding() && game.airborne(), "Holding Space should glide beyond a normal jump");
    key(SDLK_SPACE, SDL_KEYUP);
    frames(25);
    require(!game.airborne() && !game.gliding(), "Release Space to land");

    key(SDLK_SPACE, SDL_KEYDOWN);
    frames(22);
    const float flightTime = game.elapsed;
    const auto flightPose = game.body;
    press(SDLK_h);
    page(Page::Photo, "H should open Photo Mode during flight");
    frames(50);
    require(
        game.elapsed == flightTime && game.body == flightPose && game.gliding(), "Photo Mode freezes flight");
    const SDL_Rect controls { 295, 733, 850, 54 };
    const auto guided = view(app, renderer, controls);
    press(SDLK_TAB);
    require(view(app, renderer, controls) != guided, "Tab should hide photo controls");
    const auto original = view(app, renderer);
    press(SDLK_d);
    const auto turned = view(app, renderer);
    require(turned != original, "Keyboard orbit should change the photo angle");
    motion.motion.state = SDL_BUTTON_LMASK;
    app.event(motion);
    require(view(app, renderer) != turned, "Mouse drag should orbit in Photo Mode");
    const auto clean = view(app, renderer, { 0, 0, ScreenW, ScreenH });
    press(SDLK_TAB); // Trigger the shutter with guides visible to check the saved image is clean.
    press(SDLK_RETURN);
    app.render();
    checkPhoto(data / "photos", clean);
    press(SDLK_ESCAPE);
    page(Page::Play, "Escape exits Photo Mode");
    require(
        game.elapsed == flightTime && game.body == flightPose, "Photo controls should not move the snake");
    frames(3);
    require(
        game.elapsed > flightTime && game.gliding(), "Keep gliding while Space stays held through a photo");
    press(SDLK_h);
    key(SDLK_SPACE, SDL_KEYUP);
    press(SDLK_h);
    frames(25);
    require(app.page() == Page::Play && !game.airborne(), "Releasing Space in Photo Mode allows landing");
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
            openArchive(app);
            play(app, renderer.get(), session.data);
        }
        Expedition reopened(window.get(), canvas, session.data, 42);
        openArchive(reopened);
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
