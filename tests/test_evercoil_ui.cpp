#include "Expedition.hpp"
#include "RangeGuide.hpp"

#include <SDL_image.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
using namespace snakecraft;
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

struct Session {
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-evercoil-ui-" + std::to_string(std::random_device {}()));

    Session()
    {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0 || TTF_Init() != 0
            || !(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG))
            throw std::runtime_error(SDL_GetError());
        check(fs::create_directory(dir), "create temporary profile");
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

struct Journey {
    Expedition& app;
    SDL_Renderer* renderer;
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
    void click(int x, int y, Uint8 button = SDL_BUTTON_LEFT)
    {
        SDL_Event e {};
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = button;
        e.button.x = x;
        e.button.y = y;
        app.event(e);
        e.type = SDL_MOUSEBUTTONUP;
        app.event(e);
    }
    void show(Page expected, const char* message)
    {
        check(app.page() == expected, message);
        app.render();
    }
    std::vector<Uint32> sample(int x)
    {
        SDL_Rect area { x, 260, 220, 180 };
        std::vector<Uint32> pixels(area.w * area.h);
        if (SDL_RenderReadPixels(renderer, &area, SDL_PIXELFORMAT_ARGB8888, pixels.data(), area.w * 4))
            throw std::runtime_error(SDL_GetError());
        check(std::any_of(pixels.begin(), pixels.end(), [&](auto p) { return p != pixels.front(); }),
            "camera drew a blank scene");
        return pixels;
    }

    void start()
    {
        show(Page::RangeTitle, "Evercoil is the default title");
        auto before = sample(960);
        tap(SDLK_RIGHTBRACKET);
        show(Page::RangeTitle, "browse the next city");
        check(sample(960) != before, "city preview did not change");
        click(285, 564);
        show(Page::RangeGuide, "open the field guide from the title");
        tap(SDLK_ESCAPE);
        show(Page::RangeTitle, "return from guide");
        tap(SDLK_l);
        show(Page::Home, "earlier adventures remain accessible");
        tap(SDLK_ESCAPE);
        show(Page::RangeTitle, "return from earlier adventures");
        tap(SDLK_RETURN);
        show(Page::RangePlay, "enter the world with the default button");
        app.advance(.2);
        const auto& g = app.range();
        check(g.players == 1 && !g.started && !g.cubs() && g.region(0) == 0,
            "previewing another city must not change the starting point");
    }

    void city()
    {
        const auto& g = app.range();
        key(SDLK_w, true);
        for (int i = 0; i < 25 && !g.cubs(); ++i) app.advance(.1);
        key(SDLK_w, false);
        auto rescue = Evercoil::load(dir);
        check(rescue && rescue->rescued[0] == 1 && g.cubs() == 1, "first rescue autosaves the journey");

        tap(SDLK_t);
        check(app.page() == Page::RangePlay && g.snakes[0].target.kind == RangeGoal::Town,
            "T outside a town sets the route");
        key(SDLK_e, true);
        for (int i = 0; i < 100 && !g.snakes[0].arrived; ++i) app.advance(.1);
        key(SDLK_e, false);
        check(g.town(0) == 0 && g.snakes[0].arrived, "guide reaches Bloomhaven");
        tap(SDLK_t);
        show(Page::RangeShop, "T inside the town opens the shop");
        int balance = g.dust - g.price(0);
        tap(SDLK_RETURN);
        auto purchase = Evercoil::load(dir);
        check(purchase && purchase->dust == balance && purchase->level[0] == 1 && g.snakes[0].hp == 8,
            "buy and save Heartwood using the stardust from the first rescue");
        tap(SDLK_t);
        check(app.page() == Page::RangePlay, "leave the shop");
    }

    void photo()
    {
        float before = app.range().elapsed;
        tap(SDLK_h);
        show(Page::RangePhoto, "solo photo studio");
        tap(SDLK_RIGHT);
        tap(SDLK_TAB);
        tap(SDLK_RETURN);
        app.advance(.5);
        tap(SDLK_h);
        check(app.page() == Page::RangePlay && app.range().elapsed == before, "photo mode freezes gameplay");
        auto photos = fs::directory_iterator(dir / "photos");
        check(photos != fs::directory_iterator() && photos->path().extension() == ".png", "write a PNG");
        Surface photo(IMG_Load(photos->path().string().c_str()));
        check(photo && photo->w == ScreenW && photo->h == ScreenH, "decode full-size Evercoil photo");
    }

    void map()
    {
        const auto& g = app.range();
        auto before = g.snakes[0].p;
        tap(SDLK_g);
        show(Page::RangeMap, "open world map");
        app.advance(.5);
        tap(SDLK_RIGHT);
        tap(SDLK_RETURN);
        const auto& target = g.snakes[0].target;
        check(app.page() == Page::RangePlay && target.kind == RangeGoal::Nest && target.region == 7
                && g.snakes[0].p == before,
            "choose Wickwater's next cub without moving the snake");
        tap(SDLK_g);
        click(ChartArea.x + ChartArea.w / 8, ChartArea.y + ChartArea.h / 6);
        click(ChartTown.x + ChartTown.w / 2, ChartTown.y + ChartTown.h / 2);
        check(app.page() == Page::RangePlay && target.kind == RangeGoal::Town
                && rangeDistance(target.p, cityAt(2)) == 0,
            "select Frostgate with the mouse");
        tap(SDLK_F5);
        auto saved = Evercoil::load(dir);
        check(saved && saved->snakes[0].target.p == target.p, "manual save records the new destination");
    }

    void pause()
    {
        const auto& g = app.range();
        float before = g.elapsed;
        tap(SDLK_ESCAPE);
        show(Page::RangePause, "pause the journey");
        tap(SDLK_g);
        show(Page::RangeMap, "map shortcut works from pause");
        tap(SDLK_g);
        tap(SDLK_ESCAPE);
        show(Page::RangePause, "pause after map");
        app.advance(.5);
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePlay && g.elapsed == before, "resume at the same instant");
        app.advance(.2);
        tap(SDLK_i);
        show(Page::RangeGuide, "open guide while playing");
        auto checkpoint = Evercoil::load(dir);
        check(checkpoint && checkpoint->elapsed == g.elapsed, "preserve progress when quitting from guide");
        tap(SDLK_ESCAPE);
        show(Page::RangePlay, "return from guide to the journey");
        app.advance(.2);
        SDL_Event e {};
        e.type = SDL_WINDOWEVENT;
        e.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        app.event(e);
        show(Page::RangePause, "pause on focus loss");
        auto saved = Evercoil::load(dir);
        check(saved && saved->elapsed == g.elapsed && g.elapsed > before, "focus loss saves recent movement");
        tap(SDLK_UP);
        tap(SDLK_RETURN);
        show(Page::RangeTitle, "save and leave");
    }

    void together()
    {
        show(Page::RangeTitle, "relaunch");
        tap(SDLK_2);
        const auto& g = app.range();
        const auto& one = g.snakes[0];
        const auto& two = g.snakes[1];
        check(app.page() == Page::RangePlay && g.players == 2 && g.cubs() == 1 && g.level[0] == 1
                && one.hp == 8 && two.hp == 8 && one.target.region == 2,
            "second player joins the saved solo journey with the shared upgrade");
        tap(SDLK_h);
        check(app.page() == Page::RangePlay, "photo mode is solo only");
        tap(SDLK_g);
        show(Page::RangeMap, "open shared map");
        tap(SDLK_2);
        click(ChartArea.x + ChartArea.w * 3 / 4, ChartArea.y + ChartArea.h / 4, SDL_BUTTON_RIGHT);
        Vec3 pin { RangeWidth * .75f, 0, RangeDepth * .25f };
        check(app.page() == Page::RangePlay && two.target.kind == RangeGoal::Pin
                && rangeDistance(two.target.p, pin) < .01f && one.target.kind == RangeGoal::Town,
            "drop an independent pin for player two");
        key(SDLK_a, true);
        key(SDLK_RIGHT, true);
        key(SDLK_SLASH, true);
        tap(SDLK_COMMA);
        app.advance(.3);
        for (auto k : { SDLK_a, SDLK_RIGHT, SDLK_SLASH }) key(k, false);
        check(one.yaw < 0 && two.yaw > 0 && two.lift > 0 && !one.lift && two.pulse && !one.pulse,
            "split-screen controls turn, fly and pulse independently");
        show(Page::RangePlay, "render both views");
        check(sample(250) != sample(250 + ScreenW / 2), "each half should have its own camera");
        tap(SDLK_F5);
        auto saved = Evercoil::load(dir, 2);
        check(saved && saved->snakes[1].target.p == two.target.p && saved->snakes[0].p == one.p
                && saved->snakes[1].p == two.p,
            "save both positions and player two's marker");
    }
};
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(SDL_CreateWindow("Evercoil", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        SkyLedger sky;
        sky.wood = 42;
        StarBook stars;
        stars.rescued[0] = 5;
        check(sky.save(session.dir) && stars.save(session.dir), "seed older campaigns");
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            Journey test { app, renderer.get(), session.dir };
            test.start();
            test.city();
            test.photo();
            test.map();
            test.pause();
        }
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            Journey { app, renderer.get(), session.dir }.together();
        }
        {
            auto broken = session.dir / "broken";
            check(fs::create_directory(broken), "create damaged profile");
            auto path = broken / "evercoil.txt";
            std::ofstream(path) << "EVERCOIL 1 incomplete";
            Expedition app(window.get(), canvas, broken, 1770);
            Journey test { app, renderer.get(), broken };
            test.tap(SDLK_1);
            test.tap(SDLK_x);
            app.advance(.2);
            test.tap(SDLK_F5);
            test.tap(SDLK_ESCAPE);
            std::string contents;
            std::getline(std::ifstream(path), contents);
            check(app.page() == Page::RangePause && app.range().started && contents == "EVERCOIL 1 incomplete",
                "manual save and pause leave an unreadable journey intact");
        }
        check(SkyLedger::load(session.dir) == sky && StarBook::load(session.dir) == stars,
            "Evercoil must preserve Skyhold and Starcoil progress");
    } catch (const std::exception& e) {
        std::cerr << "Evercoil UI test failed: " << e.what() << '\n';
        return 1;
    }
}
