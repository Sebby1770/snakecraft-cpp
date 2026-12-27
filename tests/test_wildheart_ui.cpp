#include "Expedition.hpp"

#include <SDL_image.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>

namespace {
using namespace snakecraft;
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

std::string contents(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    check(bool(file), "read test journal");
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

struct Session {
    fs::path dir = fs::temp_directory_path()
        / ("snakecraft-wildheart-ui-" + std::to_string(std::random_device {}()));

    Session()
    {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0 || TTF_Init() != 0
            || !(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG))
            throw std::runtime_error(SDL_GetError());
        check(fs::create_directory(dir), "create independent survival profile");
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

// Use the same events as a player. The only seeded game data is a different
// campaign's save, which the new campaign must leave byte-for-byte intact.
struct Journey {
    Expedition& app;
    fs::path dir;

    void key(SDL_Keycode k, bool down)
    {
        SDL_Event e {};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = k;
        app.event(e);
    }
    void tap(SDL_Keycode k)
    {
        key(k, true);
        key(k, false);
    }
    void show(Page expected, const char* message)
    {
        check(app.page() == expected, message);
        app.render();
    }
    void run(int frames)
    {
        for (int n = 0; n < frames; ++n) app.advance(1. / 60);
    }
    void frozen(Page expected, const char* message)
    {
        const auto& g = app.heart();
        auto at = g.snakes[0].p;
        double age = g.age;
        float fuel = g.dens.empty() ? 0 : g.dens.front().fuel;
        show(expected, message);
        run(60);
        check(g.age == age && g.snakes[0].p == at && (g.dens.empty() || g.dens.front().fuel == fuel),
            "menus freeze the clock, campfire and snake");
    }
    void hatch()
    {
        const auto& g = app.heart();
        const auto& snake = g.snakes[0];
        auto nest = clutchAt(districtAt(snake.p));
        int berries = g.bag[0];
        check(berries > 0 && !g.hatched && g.companion[0] == -1, "prepare Sprig's berry offering");
        tap(SDLK_n);
        frozen(Page::HeartBook, "open the hatchling collection");
        tap(SDLK_RIGHT);
        tap(SDLK_LEFT);
        tap(SDLK_RETURN);
        show(Page::HeartPlay, "track the nearby nest from the collection");
        check(snake.trail == Trail::Marker && frontierDistance(g.destination(0).p, nest) < .01f
                && g.bag[0] == berries && !g.hatched,
            "tracking Sprig's nest sets the guide without spending the offering");
        key(SDLK_e, true);
        for (int n = 0; n < 360 && frontierDistance(snake.p, nest) > 3; ++n) run(1);
        key(SDLK_e, false);
        check(frontierDistance(snake.p, nest) <= 3, "guided movement reaches the clutch");
        tap(SDLK_n);
        tap(SDLK_RETURN);
        show(Page::HeartPlay, "hatch Sprig and render the new companion");
        check(g.hatched == 1 && g.companion[0] == 0 && g.bag[0] == berries - 1
                && snake.trail == Trail::Quest,
            "hatching spends one berry, equips Sprig and restores the quest");
        int xp = snake.xp;
        tap(SDLK_n);
        tap(SDLK_RETURN);
        check(g.companion[0] == -1 && g.hatched == 1, "rest the companion without losing it");
        tap(SDLK_n);
        tap(SDLK_RETURN);
        check(g.companion[0] == 0 && g.bag[0] == berries - 1 && snake.xp == xp,
            "recalling Sprig is free and grants no additional XP");
    }
    void solo()
    {
        const auto& g = app.heart();
        const auto& snake = g.snakes[0];
        show(Page::RangeTitle, "start on the title screen");
        tap(SDLK_RETURN);
        show(Page::HeartPlay, "the first title action opens survival");
        check(g.players == 1 && g.dens.empty(), "start solo without a den");
        auto start = snake.p;
        key(SDLK_e, true);
        run(240);
        key(SDLK_e, false);
        check(g.started && g.age > 0 && frontierDistance(snake.p, start) > 10 && g.harvested >= 4,
            "follow the starter trail and gather the opening supplies");
        int wood = g.bag[2], stone = g.bag[3];
        check(wood >= 4 && stone >= 2, "starter route supplies enough wood and stone");
        tap(SDLK_b);
        frozen(Page::HeartBook, "open the crafting book");
        tap(SDLK_RETURN);
        check(g.dens.size() == 1 && g.dens.front().level == 1 && g.dens.front().fuel > 0
                && g.denNear(0) == 0 && g.bag[2] == wood - 4 && g.bag[3] == stone - 2,
            "craft a lit campfire at the player's position and spend the materials once");
        tap(SDLK_ESCAPE);
        show(Page::HeartPlay, "close crafting and see the new camp");
        hatch();
        tap(SDLK_g);
        frozen(Page::HeartMap, "open the survival map");
        tap(SDLK_RIGHT);
        tap(SDLK_RETURN);
        show(Page::HeartPlay, "confirm a waypoint and resume");
        check(snake.trail == Trail::Marker && districtAt(snake.marker) != districtAt(snake.p)
                && g.destination(0).p == snake.marker,
            "the selected district becomes the guide destination");

        tap(SDLK_ESCAPE);
        frozen(Page::HeartPause, "pause with Escape");
        tap(SDLK_ESCAPE);
        show(Page::HeartPlay, "resume with Escape");
        double before = g.age;
        run(15);
        check(g.age > before, "resume advances the survival clock");
        SDL_Event loss {};
        loss.type = SDL_WINDOWEVENT;
        loss.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        app.event(loss);
        frozen(Page::HeartPause, "focus loss pauses survival");
        tap(SDLK_ESCAPE);
        run(18);
        tap(SDLK_F5);
        auto saved = Wildheart::load(dir);
        check(saved && saved->players == 1 && saved->age == g.age && saved->bag == g.bag
                && saved->snakes[0].p == snake.p && saved->snakes[0].trail == Trail::Marker
                && frontierDistance(saved->snakes[0].marker, snake.marker) < .01f
                && saved->dens.size() == 1 && saved->dens.front().fuel == g.dens.front().fuel,
            "manual save includes the current state, route, supplies and camp");
        tap(SDLK_ESCAPE);
        tap(SDLK_l);
        show(Page::RangeTitle, "return to the title from the pause screen");
    }
    void duo()
    {
        auto saved = Wildheart::load(dir);
        check(saved && saved->dens.size() == 1, "load the solo journey");
        show(Page::RangeTitle, "reload a profile at the title");
        tap(SDLK_y);
        show(Page::HeartPlay, "Y enters local co-op");
        const auto& g = app.heart();
        const auto& one = g.snakes[0];
        const auto& two = g.snakes[1];
        check(g.players == 2 && g.second && one.p == saved->snakes[0].p && g.bag == saved->bag
                && g.dens.size() == 1 && g.dens.front().p == saved->dens.front().p
                && one.trail == Trail::Marker && one.marker == saved->snakes[0].marker,
            "a partner joins with the saved camp, inventory and route intact");
        check(g.hatched == 1 && g.companion[0] == 0 && g.companion[1] == -1,
            "reload Sprig for the original pilot only");
        auto stock = g.bag;
        tap(SDLK_n);
        tap(SDLK_2);
        tap(SDLK_RETURN);
        check(g.companion[0] == 0 && g.companion[1] == 0 && g.bag == stock,
            "the partner can call an unlocked hatchling without another offering");
        auto p = one.p, q = two.p;
        key(SDLK_w, true);
        key(SDLK_UP, true);
        run(40);
        key(SDLK_w, false);
        key(SDLK_UP, false);
        show(Page::HeartPlay, "render both moving pilots");
        check(frontierDistance(one.p, p) > 2 && frontierDistance(two.p, q) > 2,
            "W and Up move both pilots");
        tap(SDLK_F5);
        auto pair = Wildheart::load(dir);
        check(pair && pair->players == 2 && pair->snakes[0].p == one.p && pair->snakes[1].p == two.p
                && pair->hatched == 1 && pair->companion == g.companion,
            "save both positions and companions in the shared journal");
    }
    void damaged()
    {
        auto file = dir / HeartFile;
        auto original = contents(file);
        show(Page::RangeTitle, "an unreadable profile still opens the title");
        tap(SDLK_RETURN);
        show(Page::HeartPlay, "allow play with an unreadable journal");
        key(SDLK_w, true);
        run(24);
        key(SDLK_w, false);
        tap(SDLK_F5);
        tap(SDLK_ESCAPE);
        tap(SDLK_l);
        check(app.heart().started && contents(file) == original,
            "save, pause and quit preserve the damaged journal");
    }
};
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(SDL_CreateWindow("Wildheart", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        Evercoil original;
        original.dust = 42;
        check(original.save(session.dir), "seed the earlier campaign");
        auto previous = contents(session.dir / "evercoil.txt");
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            Journey { app, session.dir }.solo();
        }
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            Journey { app, session.dir }.duo();
        }
        check(contents(session.dir / "evercoil.txt") == previous, "preserve Evercoil's independent journal");
        auto broken = session.dir / "broken";
        check(fs::create_directory(broken), "create damaged profile");
        std::ofstream(broken / HeartFile) << "WILDHEART 1 incomplete";
        {
            Expedition app(window.get(), canvas, broken, 1770);
            Journey { app, broken }.damaged();
        }
    } catch (const std::exception& e) {
        std::cerr << "Wildheart UI test failed: " << e.what() << '\n';
        return 1;
    }
}
