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
    fs::path dir =
        fs::temp_directory_path() / ("snakecraft-ocean-" + std::to_string(std::random_device { }()));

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

    void pauseAndPhotograph()
    {
        const Dive& d = app.dive();
        tap(SDLK_TAB);
        check(d.seeking && d.nearestPearl() >= 0 && d.target() == d.treasure[d.nearestPearl()],
            "seek treasure");
        tap(SDLK_TAB);
        check(!d.seeking && d.target() == d.route.front(), "resume the route");
        tap(SDLK_ESCAPE);
        page(Page::DivePause, "pause a dive");
        tap(SDLK_RETURN);
        page(Page::Diving, "resume via pause menu");
        key(SDLK_e, true);
        app.advance(.08);
        check(d.started && d.seconds > 0, "steering assist starts the dive");
        SDL_Event blur { };
        blur.type = SDL_WINDOWEVENT;
        blur.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        app.event(blur);
        key(SDLK_e, false);
        page(Page::DivePause, "pause on focus loss");
        float stamp = d.seconds;
        app.advance(1);
        check(d.seconds == stamp, "pause stops the clock");
        tap(SDLK_ESCAPE);
        tap(SDLK_h);
        page(Page::Photo, "underwater photo mode");
        tap(SDLK_RIGHT);
        tap(SDLK_TAB);
        tap(SDLK_RETURN);
        app.advance(1);
        app.render();
        fs::directory_iterator file(dir / "photos");
        check(file != fs::directory_iterator { }, "photo saved");
        Surface image(IMG_Load(file->path().string().c_str()));
        check(image && image->w == ScreenW && image->h == ScreenH, "decode full resolution underwater photo");
        tap(SDLK_h);
        page(Page::Diving, "return from underwater photo");
        check(d.seconds == stamp, "photo mode stops the clock");
        tap(SDLK_F5);
        tap(SDLK_F9);
        check(app.page() == Page::Diving, "ignore Survival shortcuts during dive");
    }

    void course(int sea, bool high = false)
    {
        page(Page::Prologue, "chapter intro");
        if (high) tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Diving, "start chapter");
        const Dive& d = app.dive();
        check(!d.freeSwim && d.zone == sea && d.high == high && !d.started, "fresh dive on selected route");
        if (sea == 0) pauseAndPhotograph();
        if (sea == 1) {
            auto before = TideLog::load(dir);
            key(SDLK_s, true);
            for (int n = 0; n < 1500 && app.page() == Page::Diving; ++n)
                app.advance(.05);
            key(SDLK_s, false);
            page(Page::Debrief, "out of air");
            check(d.state == DiveState::Stranded && TideLog::load(dir) == before,
                "running out of air grants no records or chapter progress");
            tap(SDLK_r);
            page(Page::Diving, "retry the wreck");
            check(!d.started && d.zone == sea && d.air == d.capacity(), "retry restores air");
        }
        key(SDLK_e, true);
        for (int n = 0; n < 1000 && app.page() == Page::Diving; ++n) {
            if (sea == 1 && d.gap() < d.reach() && !d.cooldown) tap(SDLK_k);
            app.advance(.05);
        }
        key(SDLK_e, false);
        page(Page::Debrief, "finish dive");
        check(d.state == DiveState::Clear && d.atExit(), "reached final objective");
        tap(SDLK_RETURN);
        auto log = TideLog::load(dir);
        check(log.best[sea + int(high)] > 0 && log.unlocked == std::min(sea + 1, 2),
            "persist time and unlock next chapter");
    }

    void tour()
    {
        page(Page::Home, "new profile");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Chart, "open chart");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_UP);
        tap(SDLK_RETURN);
        page(Page::Chart, "locked chapter");
        tap(SDLK_TAB);
        page(Page::Chart, "toggle free swim");
        tap(SDLK_RETURN);
        page(Page::Diving, "free swim skips intro");
        const Dive& d = app.dive();
        check(d.freeSwim && d.zone == 1, "free swim includes locked seas");
        key(SDLK_e, true);
        for (int i = 0; i < 300 && !d.pearls; ++i)
            app.advance(.05);
        key(SDLK_e, false);
        check(d.pearls && d.air == d.capacity(), "collect a pearl without using air");
        tap(SDLK_ESCAPE);
        page(Page::DivePause, "pause free swim");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Diving, "restart free swim");
        check(!d.started && d.freeSwim && d.zone == 1 && d.pearls, "retain treasure on retry");
        tap(SDLK_ESCAPE);
        page(Page::DivePause, "pause after retry");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Chart, "return to chart");
        auto log = TideLog::load(dir);
        check(log.pearls && !log.unlocked && !log.endings && !log.best[1], "free swim only grants treasure");
    }

    void riptide()
    {
        page(Page::Home, "launch arcade game");
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Chart, "arcade chart");
        auto before = TideLog::load(dir);
        tap(SDLK_r);
        tap(SDLK_RETURN);
        page(Page::Diving, "start Riptide");
        check(app.dive().hunt && !app.dive().freeSwim, "Riptide is independent of the campaign");
        key(SDLK_w, true);
        for (int n = 0; n < 20; ++n)
            app.advance(.05);
        key(SDLK_w, false);
        check(app.dive().hunt->eaten == 1 && app.dive().body.size() == 18, "grow on first apple");
        tap(SDLK_ESCAPE);
        page(Page::DivePause, "pause arcade");
        auto time = app.dive().hunt->remaining;
        app.advance(1.);
        check(time == app.dive().hunt->remaining, "freeze countdown");
        tap(SDLK_ESCAPE);
        key(SDLK_s, true);
        for (int n = 0; n < 700 && app.page() == Page::Diving; ++n)
            app.advance(.05);
        key(SDLK_s, false);
        page(Page::Debrief, "time up");
        before.scores[0] = app.dive().hunt->score;
        check(before.scores[0] > 0 && TideLog::load(dir) == before, "only arcade high score changes");
        tap(SDLK_RETURN);
        page(Page::Diving, "restart Riptide");
        check(app.dive().hunt && !app.dive().hunt->score, "retry resets the score");
    }

    void story()
    {
        page(Page::Home, "title");
        auto slot = dir / "survival.txt", songs = dir / "whalesong.txt";
        check(Survival(534).save(slot) && Songbook { 4, 31, 3, true, false, 23 }.save(dir),
            "write unrelated saves");
        auto before = bytes(slot), book = bytes(songs);
        tap(SDLK_DOWN);
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Chart, "dive selection");
        tap(SDLK_RETURN);
        course(0);
        course(1);
        course(2);
        page(Page::Chart, "return from deep route");
        check(TideLog::load(dir).endings == 1, "deep ending");
        tap(SDLK_RETURN);
        course(2, true);
        page(Page::Chart, "return from high route");
        auto log = TideLog::load(dir);
        check(log.endings == 3 && log.companion && log.pearls, "both endings, companion and earlier pearl");
        tap(SDLK_ESCAPE);
        page(Page::Home, "return to title");
        for (int i = 0; i < 6; ++i)
            tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Wardrobe, "open wardrobe");
        tap(SDLK_LEFT); // Solstice
        tap(SDLK_LEFT); // Eclipse
        tap(SDLK_LEFT);
        tap(SDLK_LEFT);
        tap(SDLK_RETURN);
        page(Page::Home, "Moonfin can be equipped");
        tap(SDLK_F9);
        page(Page::Play, "load original survival");
        check(app.game().seed == 534, "original world");
        tap(SDLK_j);
        log.companion = false;
        check(TideLog::load(dir) == log, "Tavi toggle preserves records");
        check(bytes(slot) == before && bytes(songs) == book, "dive leaves Survival and Whalesong untouched");
    }
};
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Tidebound UI tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            openArchive(app);
            Player { app, session.dir }.tour();
        }
        {
            Expedition app(window.get(), canvas, session.dir, 1770);
            openArchive(app);
            Player { app, session.dir }.riptide();
        }
        Expedition app(window.get(), canvas, session.dir, 1770);
        openArchive(app);
        Player { app, session.dir }.story();
    } catch (const std::exception& error) {
        std::cerr << "Tidebound UI test failed: " << error.what() << '\n';
        return 1;
    }
}
