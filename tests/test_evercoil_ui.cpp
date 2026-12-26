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
    std::vector<Uint32> sample(int x, int y = 260)
    {
        SDL_Rect area { x, y, 220, 180 };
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

    int photos() const
    {
        if (!fs::exists(dir / "photos")) return 0;
        int count = 0;
        for (const auto& entry : fs::directory_iterator(dir / "photos")) {
            if (entry.path().extension() != ".png") continue;
            Surface image(IMG_Load(entry.path().string().c_str()));
            check(image && image->w == ScreenW && image->h == ScreenH, "decode a full-size studio PNG");
            ++count;
        }
        return count;
    }

    void studio(Page page)
    {
        const bool album = page == Page::RangeWonders;
        show(page, "open the studio");
        auto controls = sample(1120, 610);
        tap(SDLK_TAB);
        show(page, "hide the studio controls");
        check(controls != sample(1120, 610), "Tab clears the shutter button from the preview");

        // Compare the scene away from controls and notices. Keep the clock
        // fixed between renders so animations cannot masquerade as a filter.
        auto original = sample(610);
        auto change = [&](SDL_Keycode key, const char* message) {
            auto before = sample(610);
            tap(key);
            show(page, "remain in the studio while composing");
            check(before != sample(610), message);
        };
        if (!album) change(SDLK_v, "portrait framing changes the camera");
        change(SDLK_b, "a film changes the rendered pixels");
        change(SDLK_t, "a lighting preset changes the rendered pixels");
        tap(SDLK_r);
        show(page, "reset framing, lighting and film");
        check(sample(610) == original, "reset recovers the initial composition");
        app.advance(.5);
        show(page, "hold the preview open");
        check((sample(610) != original) == album, "only the album panorama animates");
        tap(album ? SDLK_SPACE : SDLK_RETURN);
        check(photos() == (album ? 1 : 2), "save one clean PNG from each studio");
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePlay, "leave the studio for the world");
    }

    void wonders()
    {
        const auto& g = app.range();
        const auto& pilot = g.snakes[0];
        Vec3 start = pilot.p;
        tap(SDLK_o);
        show(Page::RangeWonders, "open the album from the title");
        auto first = sample(610);
        tap(SDLK_RIGHT);
        show(Page::RangeWonders, "browse the next wonder");
        check(sample(610) != first, "browsing the album changes the landmark");
        tap(SDLK_LEFT);
        show(Page::RangeWonders, "return to the first wonder");
        check(sample(610) == first, "restore the first panorama");
        tap(SDLK_SPACE);
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangeTitle && !g.started && !g.wonders && !photos(),
            "an undiscovered postcard cannot be saved from the title");

        tap(SDLK_o);
        tap(SDLK_RETURN);
        check(app.page() == Page::RangePlay && g.players == 1 && pilot.target.kind == RangeGoal::Pin
                && rangeDistance(pilot.target.p, lookoutAt(0)) == 0 && pilot.p == start,
            "start solo with a route to the first lookout without teleporting");
        key(SDLK_e, true);
        for (int n = 0; n < 600 && !pilot.arrived; ++n) app.advance(.1);
        key(SDLK_e, false);
        auto saved = Evercoil::load(dir);
        check(pilot.arrived && rangeDistance(pilot.p, lookoutAt(0)) < 3 && g.wonders == 1
                && saved && saved->wonders == 1,
            "guidance reaches the lookout and discovery autosaves");

        auto at = pilot.p;
        float elapsed = g.elapsed;
        int dust = g.dust;
        tap(SDLK_o);
        tap(SDLK_RIGHT);
        tap(SDLK_SPACE);
        check(!photos(), "the first discovery does not unlock neighbouring postcards");
        tap(SDLK_LEFT);
        studio(Page::RangeWonders);
        tap(SDLK_h);
        studio(Page::RangePhoto);
        tap(SDLK_ESCAPE);
        tap(SDLK_o);
        show(Page::RangeWonders, "inspect wonders from pause");
        app.advance(.5);
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePause, "return to pause from the album");
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePlay && g.elapsed == elapsed && pilot.p == at && g.dust == dust
                && g.wonders == 1 && rangeDistance(pilot.target.p, lookoutAt(0)) == 0,
            "composing, exporting and browsing preserve the journey");
    }

    void wonderTogether()
    {
        tap(SDLK_2);
        const auto& g = app.range();
        const auto& one = g.snakes[0];
        const auto& two = g.snakes[1];
        auto original = one.target;
        auto start = two.p;
        tap(SDLK_g);
        tap(SDLK_2);
        tap(SDLK_RIGHT);
        tap(SDLK_o);
        show(Page::RangeWonders, "open player two's selected map region");
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangeMap, "return to the map without dropping a pin");
        tap(SDLK_o);
        tap(SDLK_RETURN);
        check(app.page() == Page::RangePlay && g.players == 2 && two.p == start
                && two.target.kind == RangeGoal::Pin && rangeDistance(two.target.p, lookoutAt(7)) == 0
                && one.target.kind == original.kind && one.target.p == original.p,
            "tracking Wickwater from the map changes only player two's route");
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

    void dragonwake()
    {
        const auto& g = app.range();
        const auto& pilot = g.snakes[0];
        const auto& f = app.flight();
        auto start = pilot.p;
        tap(SDLK_k);
        show(Page::RangeDragons, "open Dragonwake from the title");
        auto first = sample(470);
        tap(SDLK_RIGHT);
        show(Page::RangeDragons, "preview a different dragon");
        check(sample(470) != first, "switching dragons changes the preview");
        tap(SDLK_LEFT);
        tap(SDLK_2);
        tap(SDLK_RETURN);
        show(Page::RangeDragons, "launch the two-pilot rescue");
        check(f.kind == 0 && f.players == 2 && !f.assist && !f.done(), "launch Cindra without assistance");
        tap(SDLK_a);
        tap(SDLK_RIGHT);
        check(f.pilots[0].lane == 0 && f.pilots[1].lane == 4, "both pilots steer independently");
        tap(SDLK_d);
        tap(SDLK_LEFT);
        app.advance(.1);
        float before = f.time;
        tap(SDLK_ESCAPE);
        app.advance(.4);
        show(Page::RangeDragons, "pause the rescue");
        check(before > 0 && f.time == before, "pause freezes the encounter clock");
        tap(SDLK_ESCAPE);
        app.advance(.1);
        check(f.time > before, "resume the encounter");
        before = f.time;
        SDL_Event focus { };
        focus.type = SDL_WINDOWEVENT;
        focus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        app.event(focus);
        app.advance(.4);
        check(f.time == before, "focus loss pauses Dragonwake");
        tap(SDLK_ESCAPE);

        // Follow the live stars using keyboard events only. Each pilot takes
        // one star in the incoming wave, then fires as soon as a seal can break.
        for (int n = 0; n < 4200 && !f.done(); ++n) {
            for (int i = 0; i < 2; ++i) {
                const auto& p = f.pilots[i];
                int skip = i;
                for (const auto& item : f.drops) {
                    if (item.type != SkyObject::Star || skip-- > 0) continue;
                    if (item.lane < p.lane) tap(i ? SDLK_LEFT : SDLK_a);
                    if (item.lane > p.lane) tap(i ? SDLK_RIGHT : SDLK_d);
                    break;
                }
                if (p.charge && !p.reload) tap(i ? SDLK_COMMA : SDLK_x);
            }
            app.advance(1. / 60);
        }
        show(Page::RangeDragons, "show the result of the rescue");
        check(f.won() && f.pilots[0].strikes && f.pilots[1].strikes && f.medals() == 3,
            "both pilots break seals in a perfect rescue");
        auto record = Evercoil::load(dir);
        check(record && record->dragonStars[0] == 3 && record->dust == 45 && g.dust == 45,
            "the first three-medal rescue saves its shared reward");
        check(!g.started && !g.elapsed && pilot.p == start, "the world stays still during Dragonwake");
        tap(SDLK_e);
        auto equipped = Evercoil::load(dir);
        check(g.dragonForm[0] == 0 && equipped && equipped->dragonForm[0] == 0,
            "equip the rescued dragon and save the form");
        tap(SDLK_ESCAPE);
        show(Page::RangeDragons, "return to the gallery");
        tap(SDLK_ESCAPE);
        show(Page::RangeTitle, "return to the title");

        tap(SDLK_1);
        key(SDLK_SPACE, true);
        app.advance(.2);
        show(Page::RangePlay, "fly in dragon form");
        check(g.players == 1 && pilot.lift > 0 && g.dragonForm[0] == 0, "wear the dragon in solo play");
        auto at = pilot.p;
        float elapsed = g.elapsed, lift = pilot.lift;
        tap(SDLK_k);
        key(SDLK_SPACE, false);
        show(Page::RangeDragons, "open Dragonwake mid-flight");
        app.advance(.4);
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePlay && g.elapsed == elapsed && pilot.p == at,
            "closing the gallery resumes the same flight");
        app.advance(.05);
        check(pilot.lift < lift, "the gallery does not leave the flight key held");

        tap(SDLK_k);
        tap(SDLK_1);
        tap(SDLK_h);
        tap(SDLK_RETURN);
        check(f.players == 1 && f.assist && !f.done(), "start a fresh assisted solo rescue");
        show(Page::RangeDragons, "mouse flight ready");
        click(612, 345);
        check(f.pilots[0].lane == 0, "perspective click at the distant left lane");
        click(1145, 668);
        check(f.pilots[0].lane == 4, "perspective click at the nearest right ring");
        click(720, 390, SDL_BUTTON_RIGHT);
        check(f.pilots[0].shield > 0, "right click activates the shield");
        click(1300, 60);
        click(620, 530);
        tap(SDLK_RIGHT);
        click(1150, 605);
        check(app.page() == Page::RangePlay && pilot.target.kind == RangeGoal::Town
                && pilot.target.region == Dragons[1].region,
            "plot a course to Nival's home");
        key(SDLK_e, true);
        for (int n = 0; n < 6000 && !g.atRoost(1); ++n)
            app.advance(1. / 30);
        key(SDLK_e, false);
        check(g.atRoost(1), "reach the dragon's home under guided flight");
        tap(SDLK_k);
        tap(SDLK_RETURN);
        check(f.kind == 1 && f.pilots[0].charge == 1, "local flight starts with a free star");
    }

    void skyTrails()
    {
        const auto& g = app.range();
        const auto& snake = g.snakes[0];
        auto start = snake.p;
        show(Page::RangeTitle, "new profile starts on title");
        tap(SDLK_j);
        show(Page::RangeSongs, "J opens the sky trails");
        auto briar = sample(295);
        tap(SDLK_RIGHT);
        show(Page::RangeSongs, "browse from Briar to Saffron");
        check(briar != sample(295), "different guardians have different portraits");
        tap(SDLK_b);
        check(snake.spirit == -1 && g.songs() == 0, "locked guardian cannot be equipped");
        click(131, 710);
        show(Page::RangeSongs, "choose Briar by clicking the first trail");
        tap(SDLK_RETURN);
        show(Page::RangePlay, "fly Blossom Run solo");
        check(g.players == 1 && snake.target.kind == RangeGoal::Song && snake.target.p == songGate(0, 0)
                && snake.p == start,
            "track the first gate without teleporting the player");

        key(SDLK_e, true);
        key(SDLK_w, true);
        for (int n = 0; n < 160 && snake.target.index == 0; ++n) app.advance(.05);
        check(snake.target.index == 1 && snake.lift > 10, "first gate starts the timer in flight");
        app.advance(.1);
        tap(SDLK_F5);
        auto mid = Evercoil::load(dir);
        check(mid && mid->snakes[0].target.p == songGate(0, 1) && mid->snakes[0].race == snake.race
                && snake.race > 0,
            "save the current gate and time");
        auto time = snake.race;
        tap(SDLK_h);
        show(Page::RangePhoto, "view the current gate in photo mode");
        app.advance(.5);
        tap(SDLK_ESCAPE);
        check(app.page() == Page::RangePlay && snake.race == time, "photo mode freezes the gate timer");

        key(SDLK_e, true);
        key(SDLK_w, true);
        int gate = 1;
        for (int n = 0; n < 900 && snake.target.kind == RangeGoal::Song; ++n) {
            app.advance(.05);
            if (snake.target.kind == RangeGoal::Song && gate != snake.target.index) {
                ++gate;
                check(snake.target.index == gate && snake.target.p == songGate(0, gate),
                    "visit each gate in sequence");
            }
        }
        key(SDLK_w, false);
        key(SDLK_e, false);
        check(gate == GateCount - 1 && snake.target.kind == RangeGoal::Nest && g.songs() == 1
                && snake.spirit == 0 && g.best[0] > 0 && g.dust >= 18,
            "finishing Briar's trail awards a bond and resumes rescues");
        auto finish = Evercoil::load(dir);
        check(finish && finish->snakes[0].spirit == 0 && finish->best[0] == g.best[0],
            "finish autosaves the guardian and record");
        tap(SDLK_j);
        show(Page::RangeSongs, "return to the completed trail");
        tap(SDLK_b);
        auto rested = Evercoil::load(dir);
        check(rested && rested->snakes[0].spirit == -1 && snake.spirit == -1, "B rests and saves the bond");
        tap(SDLK_b);
        tap(SDLK_n);
        show(Page::RangeConcert, "visit the lantern concert with a bonded guardian");
        int balance = g.dust;
        auto play = [&](bool correct) {
            tap(SDLK_RETURN);
            for (int n = 0; n < 4; ++n)
                app.advance(.2);
            tap(SDLK_SPACE);
            for (int n = 0; n < 6; ++n)
                app.advance(.2);
            tap(SDLK_SPACE);
            for (int n = 0; n < 3; ++n)
                app.advance(.2);
            for (int n = 0; n < 4; ++n)
                app.advance(.225);
            for (auto note : std::string("1234321213234211")) {
                tap(SDLK_1 + (note - '1' + !correct) % 4);
                for (int n = 0; n < 3; ++n)
                    app.advance(.575 / 3);
            }
            app.advance(.1);
            show(Page::RangeConcert, "concert results");
        };
        play(false);
        check(!g.chorus && g.dust == balance, "wrong notes cannot unlock a song");
        play(true);
        auto encore = Evercoil::load(dir);
        check(g.chorus == 1 && encore && encore->chorus == 1 && g.dust == balance + 25,
            "earn and save golden wings");
        play(true);
        check(g.dust == balance + 25, "replaying a song cannot duplicate its reward");
        tap(SDLK_ESCAPE);
        show(Page::RangeSongs, "concert returns to guardian gallery");
        tap(SDLK_ESCAPE);
        auto equipped = Evercoil::load(dir);
        check(
            app.page() == Page::RangePlay && snake.spirit == 0 && equipped && equipped->snakes[0].spirit == 0,
            "equip the guardian and save the bond before returning to the world");
    }

    void haven()
    {
        const auto& g = app.range();
        const auto& snake = g.snakes[0];
        tap(SDLK_c);
        show(Page::RangeHaven, "open Haven from title");
        tap(SDLK_RETURN);
        check(g.buildings == 0 && g.dust == 0, "locked lodge cannot spend stardust");
        tap(SDLK_ESCAPE);
        show(Page::RangeTitle, "leave Haven for title");
        tap(SDLK_RETURN);
        key(SDLK_w, true);
        for (int n = 0; n < 30 && !g.cubs(); ++n) app.advance(.1);
        key(SDLK_w, false);
        check(g.cubs() == 1 && g.dust >= Projects[0].price, "Pip's rescue funds the hearth lodge");
        auto balance = g.dust - Projects[0].price;
        tap(SDLK_ESCAPE);
        tap(SDLK_c);
        show(Page::RangeHaven, "open Haven from pause");
        tap(SDLK_RETURN);
        show(Page::RangeHaven, "display newly built lodge");
        tap(SDLK_RETURN);
        auto saved = Evercoil::load(dir);
        check(saved && saved->built(0) && saved->dust == balance && g.built(0) && g.dust == balance,
            "build and autosave the lodge without charging twice");
        tap(SDLK_ESCAPE);
        show(Page::RangePause, "return to pause after building");
        tap(SDLK_ESCAPE);
        auto before = snake.p;
        tap(SDLK_c);
        tap(SDLK_t);
        check(app.page() == Page::RangePlay && snake.target.kind == RangeGoal::Pin
                && rangeDistance(snake.target.p, Haven) < .01f && snake.p == before,
            "T marks Haven without moving the player");
        key(SDLK_e, true);
        key(SDLK_w, true);
        for (int n = 0; n < 300 && !snake.arrived; ++n) app.advance(.1);
        key(SDLK_w, false);
        key(SDLK_e, false);
        check(snake.arrived && rangeDistance(snake.p, Haven) < 4 && snake.energy == 100,
            "fly home and recharge at the lodge");
        show(Page::RangePlay, "render the lodge in the open world");
    }

    void raceTogether()
    {
        const auto& g = app.range();
        const auto& one = g.snakes[0];
        const auto& two = g.snakes[1];
        tap(SDLK_j);
        show(Page::RangeSongs, "open trails for two players");
        tap(SDLK_DOWN);
        tap(SDLK_RETURN);
        show(Page::RangePlay, "race together from title");
        check(g.players == 2 && one.target.kind == RangeGoal::Song && two.target.kind == RangeGoal::Song
                && one.target.p == songGate(0, 0) && one.target.p == two.target.p,
            "race together targets one starting gate");
        tap(SDLK_j);
        tap(SDLK_2);
        tap(SDLK_RIGHT);
        show(Page::RangeSongs, "select Saffron for player two");
        tap(SDLK_RETURN);
        check(app.page() == Page::RangePlay && one.target.p == songGate(0, 0)
                && two.target.p == songGate(1, 0),
            "second pilot can switch trails independently");
        tap(SDLK_g);
        tap(SDLK_2);
        tap(SDLK_j);
        tap(SDLK_1);
        tap(SDLK_RIGHT);
        show(Page::RangeSongs, "select Runa from player two's map selection for player one");
        tap(SDLK_RETURN);
        check(app.page() == Page::RangePlay && one.target.p == songGate(2, 0)
                && two.target.p == songGate(1, 0),
            "map preserves course selection while switching pilots");
        tap(SDLK_RSHIFT);
        app.advance(.1);
        check(two.dash > 0 && !one.dash && !one.recharge, "right shift only dashes the second pilot");
        tap(SDLK_LSHIFT);
        app.advance(.1);
        check(one.dash > 0 && two.dash > 0 && one.recharge > two.recharge, "dash cooldowns are independent");
        show(Page::RangePlay, "render independent trail markers and dash effects");
        tap(SDLK_c);
        tap(SDLK_2);
        tap(SDLK_t);
        auto saved = Evercoil::load(dir, 2);
        check(saved && saved->snakes[0].target.p == songGate(2, 0)
                && rangeDistance(saved->snakes[1].target.p, Haven) < .01f,
            "sending player two home preserves player one's trail");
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
        auto fresh = [&](const char* name) {
            auto dir = session.dir / name;
            check(fs::create_directory(dir), "create independent Wildsong profile");
            return dir;
        };
        {
            auto dir = fresh("wonders");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.wonders();
        }
        {
            auto dir = fresh("wonder-duo");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.wonderTogether();
        }
        {
            auto dir = fresh("dragonwake");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.dragonwake();
        }
        {
            auto dir = fresh("trails");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.skyTrails();
        }
        {
            auto dir = fresh("haven");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.haven();
        }
        {
            auto dir = fresh("race");
            Expedition app(window.get(), canvas, dir, 1770);
            Journey { app, renderer.get(), dir }.raceTogether();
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
