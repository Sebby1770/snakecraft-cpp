#include "Archive.hpp"
#include "Expedition.hpp"

#include <SDL_image.h>

#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>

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
        fs::temp_directory_path() / ("snakecraft-realm-ui-" + std::to_string(std::random_device { }()));

    Session()
    {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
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

void play(Expedition& app)
{
    auto key = [&](SDL_Keycode code, Uint32 type) {
        SDL_Event event { };
        event.type = type;
        event.key.keysym.sym = code;
        app.event(event);
    };
    auto press = [&](SDL_Keycode code) {
        key(code, SDL_KEYDOWN);
        key(code, SDL_KEYUP);
    };
    auto page = [&](Page expected, const char* message) {
        require(app.page() == expected, message);
        app.render(); // Build the next menu's buttons before navigating.
    };

    page(Page::Home, "Expected Survival home screen");
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_RETURN);
    page(Page::Play, "Enter should start a run");
    key(SDLK_e, SDL_KEYDOWN);
    for (int i = 0; i < 180; ++i)
        app.advance(.03);
    key(SDLK_e, SDL_KEYUP);
    const auto& game = app.game();
    const auto& realm = game.realm;
    require(townAt(game.head()) == 0 && game.wood >= 2, "Harvest wood on the way to Crownspire");

    const auto arrival = game.elapsed;
    const int wood = game.wood, coins = realm.coins, xp = realm.xp;
    press(SDLK_t);
    page(Page::Market, "T should open the town market");
    app.advance(.25);
    require(game.elapsed == arrival, "Shopping should pause the simulation");
    press(SDLK_RETURN);
    page(Page::Market, "Handing in the quest should keep the market open");
    require(realm.quests == 1 && game.wood == wood - 2 && realm.coins == coins + 12 && realm.xp == xp + 25,
        "The first quest should exchange two wood for coins and XP");
    const int balance = realm.coins;
    press(SDLK_RETURN);
    require(game.wood == wood - 2 && realm.coins == balance && realm.xp == xp + 25,
        "A completed quest should neither spend wood nor grant more rewards");
    press(SDLK_ESCAPE);
    page(Page::Play, "Escape should leave the market");

    press(SDLK_u);
    page(Page::Growth, "U should open upgrades and evolution");
    press(SDLK_DOWN);
    press(SDLK_DOWN);
    press(SDLK_RETURN);
    page(Page::Growth, "Buying an upgrade should keep Growth open");
    require(realm.rank(Upgrade::Pulse) == 1 && realm.coins == balance - 6, "Buy Pulse for six coins");
    press(SDLK_DOWN);
    press(SDLK_RETURN);
    page(Page::Growth, "Evolution should keep Growth open");
    require(realm.form == Form::Ember, "Select Ember after upgrading Pulse");
    press(SDLK_ESCAPE);
    page(Page::Play, "Escape should leave Growth");

    press(SDLK_TAB);
    page(Page::Atlas, "Tab should open the atlas");
    press(SDLK_DOWN);
    press(SDLK_RETURN);
    page(Page::Play, "Choosing a destination should return to play");
    press(SDLK_TAB);
    page(Page::Atlas, "Reopen the map for pointer navigation");
    SDL_Event click { };
    click.type = SDL_MOUSEBUTTONDOWN;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = 260;
    click.button.y = 344;
    app.event(click);
    page(Page::Play, "Clicking Petalwick should track the village");
    press(SDLK_k);
    app.advance(.03);
    require(game.elapsed > arrival && realm.wave > 0 && realm.cooldown > 0, "K should fire a pulse");
    const float cooldown = realm.cooldown;
    press(SDLK_k);
    app.advance(.03);
    require(realm.cooldown > 0 && realm.cooldown < cooldown, "A second K should not reset the cooldown");

    // Clear the run before loading so a failed save cannot pass by retaining the current state.
    press(SDLK_F5);
    press(SDLK_ESCAPE);
    page(Page::Paused, "Escape should pause");
    press(SDLK_r);
    page(Page::Play, "R should restart the run");
    require(realm.form == Form::Hatchling && realm.rank(Upgrade::Pulse) == 0, "Retry should clear growth");
    press(SDLK_F9);
    page(Page::Play, "F9 should load the saved run");
    require(realm.form == Form::Ember && realm.rank(Upgrade::Pulse) == 1 && realm.quests == 1,
        "The saved evolution, upgrade and completed quest should return");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Expected path to desktop assets");
        Session session;
        Owned<SDL_Window> window(
            SDL_CreateWindow("Realm UI tests", 0, 0, ScreenW, ScreenH, SDL_WINDOW_HIDDEN));
        if (!window) throw std::runtime_error(SDL_GetError());
        Owned<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) throw std::runtime_error(SDL_GetError());
        Canvas canvas(renderer.get(), argv[1]);
        Expedition app(window.get(), canvas, session.data, 1770);
        openArchive(app);
        play(app);
    } catch (const std::exception& e) {
        std::cerr << "Realm UI test failed: " << e.what() << '\n';
        return 1;
    }
}
