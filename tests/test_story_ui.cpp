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
        fs::temp_directory_path() / ("snakecraft-song-" + std::to_string(std::random_device { }()));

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

    void chapter(int index, bool high)
    {
        auto& s = app.story();
        check(s.scene == Scene::Intro && s.chapter == index, "expected chapter opening");
        for (int i = 0; i < 9 && s.scene == Scene::Intro; ++i)
            tap(SDLK_RETURN);
        check(s.scene == Scene::Journey && !s.started, "journey waits for input");
        if (index == 0) {
            tap(SDLK_ESCAPE);
            page(Page::Intermission, "pause");
            tap(SDLK_RETURN);
            key(SDLK_e, true);
            app.advance(.08);
            SDL_Event blur { };
            blur.type = SDL_WINDOWEVENT;
            blur.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
            app.event(blur);
            check(app.page() == Page::Intermission, "pause on focus loss");
            float stamp = s.elapsed;
            app.advance(1.);
            check(s.elapsed == stamp, "pause freezes the world");
            tap(SDLK_ESCAPE);
            tap(SDLK_F5);
            tap(SDLK_F9);
        }
        key(SDLK_e, true);
        key(SDLK_w, true);
        for (int n = 0; n < 900 && s.scene == Scene::Journey; ++n) {
            if (index == 0 && n == 7) tap(SDLK_SPACE);
            if (index == 1 && n == 4) tap(SDLK_LSHIFT);
            if (index == 4 && !n) key(SDLK_SPACE, true);
            if (s.challenge() && s.range(app.game().head()) < 4.75f && !s.cooldown) {
                if (index == 2) tap(SDLK_SPACE);
                tap(SDLK_k);
            }
            app.advance(.05);
        }
        key(SDLK_e, false);
        key(SDLK_w, false);
        check(s.scene == Scene::Listen, "reach bells with trail assistance");
        auto listen = [&] {
            for (int n = 0; n < 90 && s.scene == Scene::Listen; ++n)
                app.advance(.065);
            check(s.scene == Scene::Echo, "melody stops to accept notes");
        };
        listen();
        if (index == 0) {
            tap(SDLK_4);
            check(s.missed == 1 && s.hint, "missed note shows visual help");
            tap(SDLK_r);
            listen();
        }
        if (index == 1) {
            tap(SDLK_h);
            tap(SDLK_h);
        }
        for (auto n : s.melody())
            tap(SDLK_1 + n - '1');
        check(s.scene == Scene::Reply, "song opens reply");
        for (int i = 0; i < 8 && s.scene == Scene::Reply; ++i)
            tap(SDLK_RETURN);
        if (index == 3) {
            check(s.scene == Scene::Choice, "fork in the story");
            app.render();
            if (high) tap(SDLK_RIGHT);
        } else {
            check(s.scene == Scene::Finale, "story checkpoint");
            app.render();
        }
        tap(SDLK_RETURN);
    }
};
void play(Player p, const fs::path& dir)
{
    p.page(Page::Home, "fresh profile");
    p.tap(SDLK_DOWN);
    p.tap(SDLK_DOWN);
    p.tap(SDLK_DOWN);
    p.tap(SDLK_RETURN);
    p.page(Page::Chapters, "story mode");
    p.tap(SDLK_DOWN);
    p.tap(SDLK_RETURN);
    check(p.app.page() == Page::Chapters, "locked chapter");
    p.tap(SDLK_UP);
    p.tap(SDLK_RETURN);
    p.page(Page::Story, "opening dialogue");
    auto slot = dir / "survival.txt";
    check(Survival(534).save(slot), "write unrelated save");
    auto before = bytes(slot);
    for (int chapter = 0; chapter < 5; ++chapter)
        p.chapter(chapter, false);
    p.page(Page::Chapters, "completed the lantern ending");
    auto book = Songbook::load(dir);
    check(book.unlocked == 4 && book.endings == 1 && book.perfect == 28, "save story and honest stars");
    check((book.letters & 23) == 23, "jump, dash, airborne pulse and climbing letters");
    p.tap(SDLK_l);
    p.page(Page::Chapters, "view letters in chapter select");
    p.tap(SDLK_ESCAPE);
    p.page(Page::Chapters, "return from letters");
    p.tap(SDLK_UP);
    p.tap(SDLK_RETURN);
    p.chapter(3, true);
    check(p.app.story().highRoute, "selected high flight");
    p.chapter(4, true);
    check(Songbook::load(dir).endings == 3, "both endings preserved");
    check(bytes(slot) == before, "story cannot overwrite survival");
    p.tap(SDLK_ESCAPE);
    p.tap(SDLK_F9);
    p.page(Page::Play, "load old survival");
    p.tap(SDLK_l);
    check(!Songbook::load(dir).companion, "toggle companion");
}
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Whalesong UI tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        Expedition app(window.get(), canvas, session.dir, 1770);
        openArchive(app);
        play({ app, renderer.get() }, session.dir);
    } catch (const std::exception& error) {
        std::cerr << "Whalesong UI test failed: " << error.what() << '\n';
        return 1;
    }
}
