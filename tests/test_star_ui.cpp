#include "Archive.hpp"
#include "Expedition.hpp"
#include "Starcoil.hpp"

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
        fs::temp_directory_path() / ("snakecraft-star-" + std::to_string(std::random_device { }()));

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

enum class HubItem { Farfield, LostSuns, Rally, Workshop, Crew, Maker, Home };

struct Pilots {
    Expedition& app;
    SDL_Renderer* renderer;
    fs::path dir;

    void key(SDL_Keycode code, bool down)
    {
        SDL_Event event { };
        event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        event.key.keysym.sym = code;
        app.event(event);
    }
    void tap(SDL_Keycode code)
    {
        key(code, true);
        key(code, false);
    }
    void click(int x, int y)
    {
        SDL_Event event { };
        event.type = SDL_MOUSEBUTTONDOWN;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x;
        event.button.y = y;
        app.event(event);
        event.type = SDL_MOUSEBUTTONUP;
        app.event(event);
    }
    void page(Page expected, const char* message)
    {
        check(app.page() == expected, message);
        app.render(); // Lay out the buttons before navigating the next page.
    }

    void hub()
    {
        page(Page::Home, "title");
        tap(SDLK_RETURN);
        page(Page::StarHub, "open Starcoil");
    }

    void choose(HubItem item)
    {
        check(app.page() == Page::StarHub, "select from Starcoil hub");
        for (int j = 0; j < int(item); ++j)
            tap(SDLK_DOWN);
        tap(SDLK_RETURN);
    }

    std::vector<Uint32> sample(SDL_Rect rect)
    {
        std::vector<Uint32> pixels(rect.w * rect.h);
        if (SDL_RenderReadPixels(renderer, &rect, SDL_PIXELFORMAT_ARGB8888, pixels.data(), rect.w * 4) != 0)
            throw std::runtime_error(SDL_GetError());
        check(std::any_of(pixels.begin(), pixels.end(), [&](auto p) { return p != pixels.front(); }),
            "empty scene");
        return pixels;
    }

    void launchpad()
    {
        // Don't advance the clock. Only the player's actions should change the preview.
        auto preview = [&] {
            page(Page::Home, "browse worlds without leaving the title");
            return sample({ 650, 112, 655, 405 });
        };
        auto first = preview();
        tap(SDLK_RIGHTBRACKET);
        auto next = preview();
        check(first != next, "next planet must change the live preview");
        tap(SDLK_LEFTBRACKET);
        check(preview() == first, "previous planet must return to the same scene");

        SDL_Event drag { };
        drag.type = SDL_MOUSEMOTION;
        drag.motion.x = 980;
        drag.motion.y = 275;
        drag.motion.xrel = 150;
        drag.motion.state = SDL_BUTTON_LMASK;
        app.event(drag);
        check(preview() != first, "drag should rotate the globe");
        click(1360, 50);
        check(preview() == next, "clicking the next arrow selects the same planet and resets rotation");
        tap(SDLK_RIGHT);
        check(preview() != next, "browsing the adventures changes the live scene");
        tap(SDLK_LEFT);
        click(300, 465);
        page(Page::StarHub, "launch Starcoil from the title button");
        click(202, 181);
        page(Page::Planets, "open the Farfield ticket");
        click(405, 150);
        page(Page::Planets, "switch to The Lost Suns by mouse");
        tap(SDLK_RETURN);
        page(Page::StarIntro, "read the first Lost Suns chapter");
        tap(SDLK_RETURN);
        page(Page::StarPlay, "launch the selected planet");
        check(app.star().world == 0, "sector click should launch Petalhome");
    }

    // Sample only the scenery, omitting the status bars and divider. Each half
    // must have its own camera and both images must be fully drawn.
    void split()
    {
        auto left = sample({ 270, 320, 180, 130 });
        auto right = sample({ 990, 320, 180, 130 });
        check(left != right, "both players see the same camera");
    }

    void start(bool coop, int first)
    {
        hub();
        if (coop) tap(SDLK_2);
        choose(first ? HubItem::Farfield : HubItem::LostSuns);
        page(Page::Planets, "open the atlas");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Planets, "locked planets stay closed");
        tap(SDLK_UP);
        tap(SDLK_RETURN);
        page(Page::StarIntro, "read the first chapter");
        tap(SDLK_RETURN);
        page(Page::StarPlay, "arrive on the first planet");
        const auto& game = app.star();
        check(game.world == first && game.players == (coop ? 2 : 1), "story player count and planet");
        app.advance(.2);
        check(!game.started, "wait for movement");
        if (coop) split();

        key(SDLK_e, true);
        app.advance(.08);
        key(SDLK_e, false);
        float before = game.elapsed;
        tap(SDLK_ESCAPE);
        page(Page::StarPause, "pause Starcoil");
        app.advance(.5);
        check(before > 0 && game.elapsed == before, "time advanced during pause");
        tap(SDLK_ESCAPE);
        page(Page::StarPlay, "resume Starcoil");
        if (!coop) {
            tap(SDLK_h);
            page(Page::Photo, "solo photo studio");
            tap(SDLK_RIGHT);
            app.advance(.8);
            tap(SDLK_h);
            page(Page::StarPlay, "leave photo studio");
            check(game.elapsed == before, "time advanced in photo studio");
        }
    }

    void completePlanet()
    {
        const auto& game = app.star();
        bool coop = game.players == 2;
        key(SDLK_e, true);
        key(SDLK_w, true);
        key(SDLK_SPACE, true);
        if (coop) {
            key(SDLK_PERIOD, true);
            key(SDLK_UP, true);
            key(SDLK_SLASH, true);
        }
        constexpr SDL_Keycode pulse[] { SDLK_x, SDLK_COMMA };
        bool guardian = false, secondCoil = false;
        for (int i = 0; i < 2700 && app.page() == Page::StarPlay; ++i) {
            if (game.boss() && !guardian) {
                guardian = true;
                app.render();
                if (coop) split();
            }
            if (coop && game.snakes[1].progress > 0) secondCoil = true;
            for (int p = 0; p < game.players; ++p) {
                const auto& snake = game.snakes[p];
                bool fire = game.boss() ? snake.progress >= .5f && !snake.tuned : i % 90 == 0;
                if (fire && !snake.cooldown) key(pulse[p], true);
            }
            app.advance(1. / 30);
            key(SDLK_x, false);
            if (coop) key(SDLK_COMMA, false);
        }
        for (auto k : { SDLK_e, SDLK_w, SDLK_SPACE, SDLK_UP, SDLK_PERIOD, SDLK_SLASH })
            key(k, false);
        check(guardian && game.state == OrbitState::Cleared && game.count() == 3 && game.locks == 3,
            "rescue three cubs and free the guardian");
        check(!coop || secondCoil, "player two could not form a coil");
    }

    StarBook rescue(bool coop, int first)
    {
        start(coop, first);
        completePlanet();
        page(Page::StarResult, "finish the first planet");
        auto book = StarBook::load(dir);
        check(book && book->cleared() == 1 && book->open(first + 1) && book->friendId == first
                && !book->open(first ? 1 : SectorSize + 1),
            "save crew and unlock planets only in the selected sector");
        tap(SDLK_RETURN);
        page(Page::Planets, "return from result to atlas");
        if (first && coop) {
            tap(SDLK_RETURN);
            page(Page::StarIntro, "next chapter after restoring Sunspoke");
            tap(SDLK_RETURN);
            page(Page::StarPlay, "launch Lanternfen");
            check(app.star().world == 7 && app.star().players == 2, "keep both sector and party after victory");
            tap(SDLK_ESCAPE);
            page(Page::StarPause, "pause the second planet");
            tap(SDLK_UP);
            tap(SDLK_RETURN);
        } else
            tap(SDLK_ESCAPE);
        page(Page::StarHub, "return to hub");
        return *book;
    }

    void maker()
    {
        hub();
        choose(HubItem::Maker);
        page(Page::Maker, "open planet maker");
        tap(SDLK_LEFTBRACKET);
        check(PlanetCode::load(dir).value().world == 11, "wrap from Petalhome to Everdawn");
        tap(SDLK_RIGHTBRACKET);
        check(PlanetCode::load(dir).value().world == 0, "wrap back to Petalhome");
        tap(SDLK_3);
        tap(SDLK_DOWN);
        tap(SDLK_SPACE);
        auto placed = PlanetCode::load(dir).value();
        check(placed.world == 2 && placed.cells[0] != 48, "set biome and move a nest");
        tap(SDLK_6);
        tap(SDLK_RIGHTBRACKET);
        page(Page::Maker, "preview a Farfield course");
        tap(SDLK_RETURN);
        page(Page::StarPlay, "launch new circuit");
        check(app.star().circuit() && app.star().world == 6 && app.star().sites[0] == placed.site(0),
            "race the edited planet on Sunspoke");
        key(SDLK_e, true);
        key(SDLK_w, true);
        key(SDLK_SPACE, true);
        for (int j = 0; j < 1700 && app.page() == Page::StarPlay; ++j) {
            if (j % 140 == 0) tap(SDLK_x);
            app.advance(1. / 30.);
        }
        page(Page::StarResult, "finish custom solo race");
        check(app.star().count() == 3 && PlanetCode::load(dir)->best[0] > 0, "save solo circuit time");
        tap(SDLK_ESCAPE);
        page(Page::Maker, "return to course");
        tap(SDLK_ESCAPE);
        page(Page::StarHub, "leave maker");
        check(!StarBook::load(dir), "custom course never unlocks campaign");
    }

    void solo()
    {
        auto expected = rescue(false, 0);
        choose(HubItem::Workshop);
        page(Page::Workshop, "enter workshop");
        check(expected.upgrade(0), "earned enough to upgrade");
        tap(SDLK_RETURN);
        check(StarBook::load(dir) == expected, "persist new level and dust cost");
        tap(SDLK_ESCAPE);
        page(Page::StarHub, "leave workshop");
    }

    void reload()
    {
        auto saved = StarBook::load(dir).value();
        hub();
        choose(HubItem::Crew);
        page(Page::Crew, "open crew");
        tap(SDLK_ESCAPE);
        page(Page::StarHub, "leave crew");
        choose(HubItem::Farfield);
        page(Page::Planets, "reopen Farfield atlas");
        tap(SDLK_TAB);
        page(Page::Planets, "switch back to the original sector");
        tap(SDLK_RETURN);
        page(Page::StarIntro, "read chapter after restart");
        tap(SDLK_RETURN);
        page(Page::StarPlay, "resume after restart");
        check(app.star().world == 1 && app.star().book == saved && app.star().maxHp() == 7,
            "Tab finds the next open planet with upgrades and companion intact");
    }

    void crew()
    {
        hub();
        choose(HubItem::Crew);
        page(Page::Crew, "show companions from the active sector");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        check(StarBook::load(dir).value().friendId == 7, "move from Fenn to Wick");
        tap(SDLK_TAB);
        page(Page::Crew, "show companions from the original sector");
        tap(SDLK_RETURN);
        check(StarBook::load(dir).value().friendId == 0, "choose a Lost Suns companion");
        tap(SDLK_TAB);
        page(Page::Crew, "return to the Farfield crew");
        tap(SDLK_RETURN);
        check(StarBook::load(dir).value().friendId == 6, "choose a Farfield companion");
        tap(SDLK_ESCAPE);
        page(Page::StarHub, "leave crew");
        choose(HubItem::Home);
        page(Page::Home, "leave Starcoil via main menu button");
    }

    void ending(bool replay, int first)
    {
        hub();
        choose(first ? HubItem::Farfield : HubItem::LostSuns);
        page(Page::Planets, "atlas before finale");
        // The first visit selects the last unfinished world. After a full
        // clear the atlas wraps back to the finale from the first planet.
        if (replay) tap(SDLK_UP);
        tap(SDLK_RETURN);
        page(Page::StarIntro, "read the final chapter");
        tap(SDLK_RETURN);
        page(Page::StarPlay, "start the finale");
        const auto& game = app.star();
        check(game.world == first + SectorSize - 1
                && game.mode == (replay ? OrbitMode::Remix : OrbitMode::Story),
            "finale story and replay modes");
        if (!replay) check(game.boss() && game.locks == 2, "resume at final lock");
        completePlanet();
        page(Page::StarEnding, "choose the fate of the suns");
        tap(SDLK_ESCAPE);
        check(app.page() == Page::StarEnding, "escape should not make the ending choice");
        auto before = StarBook::load(dir).value();
        check((first ? before.farEndings : before.endings) == (replay ? 1u : 0u),
            "wait for an ending decision");
        if (replay) tap(SDLK_RIGHT);
        tap(SDLK_RETURN);
        page(Page::StarResult, "show the selected ending");
        auto book = StarBook::load(dir);
        check(book && (first ? book->farEndings : book->endings) == (replay ? 3u : 1u)
                && (first ? book->endings : book->farEndings) == 0 && book->cleared() == 6
                && book->cubs() == 18,
            "retain both endings and rescues independently from the other sector");
    }

    void outfit(Trim reward)
    {
        page(Page::Home, "relaunch after both endings");
        for (int i = 0; i < 6; ++i)
            tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        page(Page::Wardrobe, "open wardrobe after the finale");
        // This profile has never changed outfits. Count forward from Sprout.
        for (auto& suit : Outfits) {
            if (suit.trim == reward) break;
            tap(SDLK_RIGHT);
        }
        tap(SDLK_RETURN);
        page(Page::Home, "equip the reward after restart");
        std::ifstream file(dir / "survival-settings.txt");
        int music, effects, motion, zoom, score;
        unsigned owned, wearing;
        check((file >> music >> effects >> motion >> zoom >> score >> owned >> wearing)
                && wearing < Outfits.size() && Outfits[wearing].trim == reward && (owned & (1u << wearing)),
            "persist the unlocked and equipped reward");
        Trim other = reward == Trim::Eclipse ? Trim::Solstice : Trim::Eclipse;
        for (unsigned i = 0; i < Outfits.size(); ++i)
            if (Outfits[i].trim == other) check(!(owned & (1u << i)), "other sector's reward stays locked");
    }

    void rally()
    {
        auto expected = StarBook::load(dir).value();
        hub();
        tap(SDLK_2);
        choose(HubItem::Rally);
        page(Page::StarPlay, "start two-player Star Rally");
        const auto& game = app.star();
        check(game.rally() && game.players == 2, "two-player race");
        split();
        auto before = game.snakes[1].heading;
        key(SDLK_RIGHT, true);
        key(SDLK_COMMA, true);
        app.advance(.1);
        key(SDLK_RIGHT, false);
        key(SDLK_COMMA, false);
        check(game.snakes[1].pulse > 0 && game.snakes[0].pulse == 0
                && distance(before, game.snakes[1].heading) > .1f,
            "second player's steering and pulse act independently");
        key(SDLK_UP, true);
        key(SDLK_PERIOD, true);
        key(SDLK_SLASH, true);
        for (int i = 0; i < 1000 && app.page() == Page::StarPlay; ++i)
            app.advance(.1);
        page(Page::StarResult, "rally time limit");
        check(game.state == OrbitState::Time && game.snakes[1].loops > 0,
            "rally finishes with a second-player score");
        expected.best = std::max(game.snakes[0].score, game.snakes[1].score);
        check(StarBook::load(dir) == expected, "rally changes only the high score");
    }
};
} // namespace

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "expected asset path");
        Session session;
        Owned<SDL_Window> window(SDL_CreateWindow("Starcoil", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        auto solo = session.dir / "solo", duo = session.dir / "duo";
        check(fs::create_directory(solo) && fs::create_directory(duo), "create separate profiles");
        SkyLedger sky;
        sky.wood = 42;
        check(sky.save(solo), "seed previous campaign save");
        auto play = [&](const fs::path& dir, auto test) {
            Expedition app(window.get(), canvas, dir, 1770);
            openArchive(app);
            Pilots pilots { app, renderer.get(), dir };
            test(pilots);
        };
        play(solo, [](Pilots& p) { p.launchpad(); });
        play(solo, [](Pilots& p) { p.solo(); });
        play(solo, [](Pilots& p) { p.reload(); });
        play(duo, [](Pilots& p) { p.rescue(true, 0); });
        play(duo, [](Pilots& p) { p.rally(); });
        for (bool coop : { false, true }) {
            auto far = session.dir / (coop ? "far-duo" : "far-solo");
            check(fs::create_directory(far), "create Farfield profile");
            play(far, [coop](Pilots& p) { p.rescue(coop, SectorSize); });
        }
        auto maker = session.dir / "maker";
        check(fs::create_directory(maker), "make course profile");
        play(maker, [](Pilots& p) { p.maker(); });
        for (int first : { 0, SectorSize }) {
            auto finale = session.dir / (first ? "everdawn" : "nightbloom");
            StarBook checkpoint;
            std::fill_n(checkpoint.rescued.begin() + first, SectorSize, 7);
            std::fill_n(checkpoint.locks.begin() + first, SectorSize, 3);
            checkpoint.locks[first + SectorSize - 1] = 2;
            checkpoint.level.fill(3);
            checkpoint.friendId = first;
            check(fs::create_directory(finale) && checkpoint.save(finale), "seed final guardian checkpoint");
            play(finale, [first](Pilots& p) { p.ending(false, first); });
            play(finale, [first](Pilots& p) { p.ending(true, first); });
            play(finale, [first](Pilots& p) { p.outfit(first ? Trim::Solstice : Trim::Eclipse); });
        }
        auto crew = session.dir / "crew";
        StarBook full;
        full.rescued.fill(7);
        full.locks.fill(3);
        full.friendId = 6;
        check(fs::create_directory(crew) && full.save(crew), "unlock both sets of companions");
        play(crew, [](Pilots& p) { p.crew(); });
        check(SkyLedger::load(solo) == sky, "preserve Skyhold campaign");
    } catch (const std::exception& e) {
        std::cerr << "Starcoil UI test failed: " << e.what() << '\n';
        return 1;
    }
}
