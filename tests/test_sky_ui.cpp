#include "Archive.hpp"
#include "Expedition.hpp"

#include <SDL_image.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace snakecraft;
using namespace snakecraft::wild;
namespace fs = std::filesystem;

void check(bool condition, const char* reason)
{
    if (!condition) throw std::runtime_error(reason);
}

struct Session {
    fs::path dir = fs::temp_directory_path() / ("snakecraft-sky-" + std::to_string(std::random_device { }()));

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

std::string bytes(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), { } };
}

struct Player {
    Expedition& app;
    const fs::path& dir;

    void key(SDL_Keycode code, bool held)
    {
        SDL_Event e { };
        e.type = held ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = code;
        app.event(e);
    }

    void tap(SDL_Keycode code)
    {
        key(code, true);
        key(code, false);
    }

    void page(Page expected, const char* reason)
    {
        check(app.page() == expected, reason);
        app.render(); // Set up the new buttons before sending menu input.
    }

    void leave()
    {
        tap(SDLK_ESCAPE);
        page(Page::SkyPause, "pause flight");
        for (int i = 0; i < (app.skyhold().patrol ? 1 : 3); ++i)
            tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Harbor, "return to harbor");
        tap(SDLK_ESCAPE);
        page(Page::Home, "exit Skyhold");
    }

    void photograph()
    {
        const auto& s = app.skyhold();
        key(SDLK_e, true);
        app.advance(.08);
        SDL_Event blur { };
        blur.type = SDL_WINDOWEVENT;
        blur.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        app.event(blur);
        key(SDLK_e, false);
        page(Page::SkyPause, "pause flight on focus loss");
        float stamp = s.elapsed;
        app.advance(1);
        check(stamp > 0 && s.elapsed == stamp, "pause freezes flight");
        tap(SDLK_ESCAPE);
        tap(SDLK_h);
        page(Page::Photo, "open sky photo studio");
        tap(SDLK_RIGHT);
        tap(SDLK_TAB);
        tap(SDLK_RETURN);
        app.advance(1);
        app.render();
        fs::directory_iterator file(dir / "photos");
        check(file != fs::directory_iterator { }, "save sky photo");
        Surface image(IMG_Load(file->path().string().c_str()));
        check(image && image->w == ScreenW && image->h == ScreenH, "decode full resolution sky photo");
        tap(SDLK_h);
        page(Page::Flight, "fly after photo");
        check(stamp == s.elapsed, "photo freezes flight");
    }

    void chart()
    {
        const auto& s = app.skyhold();
        tap(SDLK_TAB);
        page(Page::SkyMap, "open map");
        tap(SDLK_SPACE);
        page(Page::SkyMap, "prevent warp to unsafe island");
        tap(SDLK_s);
        tap(SDLK_RETURN);
        page(Page::Flight, "depart on new heading");
        check(s.target == 2, "change destination");
        tap(SDLK_t);
        check(s.hunting && s.destination() == Skyhold::chest(2), "follow treasure signal");
        tap(SDLK_t);
        check(!s.hunting, "return to course");
        tap(SDLK_TAB);
        page(Page::SkyMap, "reopen chart");
        tap(SDLK_w);
        tap(SDLK_RETURN);
        check(s.target == 1, "restore route");
        tap(SDLK_TAB);
        page(Page::SkyMap, "return to port");
        tap(SDLK_w);
        tap(SDLK_SPACE);
        page(Page::Flight, "warp to home");
        check(!s.started && s.current() == 0 && s.target == 1, "warp preserves course");
    }

    void fly(SkyState expected)
    {
        page(Page::Flight, "depart");
        const auto& s = app.skyhold();
        key(SDLK_e, true);
        key(SDLK_w, true);
        key(SDLK_k, true);
        bool battle = false;
        for (int n = 0; n < 1500 && app.page() == Page::Flight; ++n) {
            if (!s.guard) tap(SDLK_x);
            app.advance(.05);
            if (!battle && !s.enemies.empty()) {
                app.render();
                battle = true;
            }
        }
        key(SDLK_e, false);
        key(SDLK_w, false);
        key(SDLK_k, false);
        page(Page::SkyResult, "arrive at result screen");
        check(s.state == expected, "flight outcome");
    }

    void campaign()
    {
        const auto& s = app.skyhold();
        page(Page::Home, "title");
        tap(SDLK_DOWN); // Skip Continue Survival when an existing save is present.
        tap(SDLK_DOWN); // Skip Starcoil.
        tap(SDLK_RETURN);
        page(Page::Harbor, "open harbor");
        tap(SDLK_RETURN);
        page(Page::Dispatch, "first delivery");
        tap(SDLK_RETURN);
        page(Page::Flight, "start campaign");
        photograph();
        chart();
        for (int i = 0; i < 8; ++i) {
            fly(SkyState::Saved);
            check(s.log.residents() == i + 1 && SkyLedger::load(dir) == s.log, "save new resident");
            tap(SDLK_RETURN);
            if (i == 0) {
                tap(SDLK_b);
                page(Page::Town, "town menu");
                auto expected = s.log;
                check(expected.build(0), "can afford forge");
                tap(SDLK_RETURN);
                check(s.log == expected && SkyLedger::load(dir) == expected, "build forge and persist it");
                tap(SDLK_ESCAPE);
            }
        }
        check(s.target == 9, "head for keep");
        fly(SkyState::Choice);
        tap(SDLK_ESCAPE);
        page(Page::SkyResult, "ending decision required");
        tap(SDLK_RETURN);
        page(Page::SkyResult, "read epilogue");
        check(s.state == SkyState::Saved && s.log.endings == 1 && SkyLedger::load(dir) == s.log,
            "remember ending");
        tap(SDLK_RETURN);
        page(Page::Flight, "free flight");
        tap(SDLK_F5);
        tap(SDLK_F9);
        check(app.page() == Page::Flight, "survival shortcuts isolated");
        leave();
    }

    void courier()
    {
        auto saved = SkyLedger::load(dir).value();
        page(Page::Home, "title after patrol");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Harbor, "return to harbor");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::PostOffice, "select mail route");
        tap(SDLK_RETURN);
        page(Page::Flight, "start courier flight");
        tap(SDLK_TAB);
        tap(SDLK_b);
        tap(SDLK_t);
        check(app.post() && app.page() == Page::Flight, "disable campaign actions in courier flight");
        key(SDLK_e, true);
        app.advance(.5);
        tap(SDLK_ESCAPE);
        page(Page::SkyPause, "pause sky post");
        float stamp = app.post()->time();
        app.advance(.5);
        check(stamp == app.post()->time(), "pause freezes sky post");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        check(app.post()->time() == 0, "restart mail run");
        key(SDLK_e, true);
        key(SDLK_w, true);
        for (int i = 0; i < 1000 && app.page() == Page::Flight; ++i)
            app.advance(.05);
        page(Page::SkyResult, "courier result");
        check(app.post()->medal() > 0 && PostRecords::load(dir).value().best[0] == app.post()->time(),
            "mail time recorded");
        tap(SDLK_ESCAPE);
        page(Page::PostOffice, "choose a different run");
        tap(SDLK_ESCAPE);
        page(Page::Harbor, "return from post office");
        check(!app.post() && SkyLedger::load(dir) == saved, "campaign unchanged after mail run");
    }

    void patrol()
    {
        const auto& s = app.skyhold();
        auto saved = SkyLedger::load(dir).value();
        page(Page::Home, "relaunch game");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Harbor, "reopen harbor");
        check(s.log == saved, "reload campaign");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Flight, "start dawn patrol");
        tap(SDLK_TAB);
        tap(SDLK_b);
        check(s.patrol && s.wave == 1 && app.page() == Page::Flight, "no chart or building in patrol");
        fly(SkyState::Reward);
        saved.record = s.score;
        check(saved.record > 0 && SkyLedger::load(dir) == saved, "only patrol record changes");
        tap(SDLK_RETURN);
        page(Page::Flight, "begin new wave");
        check(s.wave == 2 && s.power == 1, "select firepower boon");
        leave();
        check(SkyLedger::load(dir) == saved, "preserve campaign on patrol exit");
    }
};
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Skyhold UI tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        const auto& dir = session.dir;
        auto slot = dir / "survival.txt";
        TideLog tide { 5, 1, 2 };
        check(Survival(534).save(slot) && tide.save(dir), "prepare unrelated saves");
        auto before = bytes(slot);
        {
            Expedition app(window.get(), canvas, dir, 1770);
            openArchive(app);
            Player { app, dir }.campaign();
        }
        {
            Expedition app(window.get(), canvas, dir, 1770);
            openArchive(app);
            Player { app, dir }.patrol();
            Player { app, dir }.courier();
        }
        check(bytes(slot) == before && TideLog::load(dir) == tide, "preserve survival and dive progress");
    } catch (const std::exception& e) {
        std::cerr << "Skyhold UI test failed: " << e.what() << '\n';
        return 1;
    }
}
