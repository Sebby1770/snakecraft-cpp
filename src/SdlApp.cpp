#include "Expedition.hpp"

#include <SDL_image.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>

namespace {

using namespace snakecraft;
namespace fs = std::filesystem;

struct Session {
    explicit Session(bool sound)
    {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) throw std::runtime_error(SDL_GetError());
        if (TTF_Init() != 0) throw std::runtime_error(TTF_GetError());
        if (!(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG)) throw std::runtime_error(IMG_GetError());
        if (sound) SDL_InitSubSystem(SDL_INIT_AUDIO);
    }
    ~Session()
    {
        IMG_Quit();
        TTF_Quit();
        SDL_Quit();
    }
};

fs::path assets()
{
    auto* raw = SDL_GetBasePath();
    fs::path dir = raw ? fs::path(raw) : fs::current_path();
    if (dir.filename().empty()) dir = dir.parent_path();
    SDL_free(raw);
    for (const auto& path : { dir, dir / "assets", dir.parent_path() / "Resources",
             dir.parent_path() / "assets", fs::current_path() / "assets" }) {
        if (fs::exists(path / "valley.png")) return path;
    }
    throw std::runtime_error("Cannot locate Snakecraft assets");
}

struct Options {
    fs::path screenshot;
    std::string scene = "title";
    std::optional<unsigned> seed;
};

Options options(int argc, char** argv)
{
    Options result;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (i + 1 < argc && arg == "--screenshot")
            result.screenshot = argv[++i];
        else if (i + 1 < argc && arg == "--scene")
            result.scene = argv[++i];
        else if (i + 1 < argc && arg == "--seed")
            result.seed = static_cast<unsigned>(std::stoul(argv[++i]));
    }
    return result;
}

void capture(SDL_Renderer* renderer, wild::Expedition& app, const Options& opts)
{
    // Drive the same menu controls and simulation as a player, without accessing local saves.
    auto key = [&](SDL_Keycode k, Uint32 type = SDL_KEYDOWN) {
        SDL_Event e { };
        e.type = type;
        e.key.keysym.sym = k;
        app.event(e);
    };
    auto select = [&](int index) {
        app.render();
        if (app.page() == wild::Page::Home) index += 2; // Starcoil and Skyhold precede the older modes.
        for (int i = 0; i < index; ++i)
            key(SDLK_DOWN);
        key(SDLK_RETURN);
    };
    auto run = [&](int ticks) {
        for (int i = 0; i < ticks; ++i)
            app.advance(1. / 30.);
    };
    app.advance(1.);
    bool evercoil = opts.scene == "dragonwake" || opts.scene.starts_with("wild") || opts.scene == "title"
        || opts.scene == "evercoil" || opts.scene.starts_with("world-");
    if (!evercoil) key(SDLK_l);
    if (evercoil) {
        app.render();
        if (opts.scene.starts_with("world-") || opts.scene == "evercoil") {
            key(SDLK_e);
            app.render();
        }
        if (opts.scene.starts_with("wild")) {
            bool duo = opts.scene == "wild-duo";
            key(duo ? SDLK_y : SDLK_z);
            if (opts.scene != "wild-start") {
                key(SDLK_e);
                if (duo) key(SDLK_RETURN);
                run(opts.scene == "wild-duo" ? 19 : 112);
                key(SDLK_e, SDL_KEYUP);
                if (duo) key(SDLK_RETURN, SDL_KEYUP);
                if (opts.scene == "wild-book")
                    key(SDLK_b);
                else if (opts.scene == "wild-map")
                    key(SDLK_g);
                else if (opts.scene == "wild-pause")
                    key(SDLK_ESCAPE);
                else if (!duo) {
                    key(SDLK_b);
                    key(SDLK_RETURN);
                    key(SDLK_ESCAPE);
                    if (opts.scene == "wild-camp")
                        run(22);
                    else if (opts.scene == "wild-night") {
                        run(6400);
                        key(SDLK_u);
                    } else if (opts.scene == "wild-nest" || opts.scene == "wild-ally") {
                        key(SDLK_n);
                        if (opts.scene == "wild-ally") {
                            key(SDLK_RETURN);
                            key(SDLK_e);
                            run(90);
                            key(SDLK_e, SDL_KEYUP);
                            key(SDLK_n);
                            key(SDLK_RETURN);
                            run(17);
                        }
                    } else {
                        key(SDLK_e);
                        key(SDLK_x);
                        key(SDLK_c);
                        for (int n = 0; n < 2600 && !app.heart().opened; ++n)
                            run(1);
                        key(SDLK_e, SDL_KEYUP);
                        run(30);
                    }
                }
            }
        } else if (opts.scene == "dragonwake") {
            key(SDLK_e);
        } else if (opts.scene.starts_with("world-dragon")) {
            key(SDLK_k);
            int kind = opts.scene == "world-dragon-ice" ? 1
                : opts.scene == "world-dragon-storm" || opts.scene == "world-dragon-pair" ? 2
                : opts.scene == "world-dragon-jade" ? 3 : 0;
            for (int i = 0; i < kind; ++i) key(SDLK_RIGHT);
            run(34);
            if (opts.scene == "world-dragon-battle" || opts.scene == "world-dragon-pair") {
                bool pair = opts.scene == "world-dragon-pair";
                if (pair) key(SDLK_2);
                key(SDLK_RETURN);
                run(pair ? 54 : 59);
            } else if (opts.scene == "world-dragon-win" || opts.scene == "world-dragon-form"
                || opts.scene == "world-dragon-finale" || opts.scene == "world-dragon-breath") {
                bool finale = opts.scene == "world-dragon-finale";
                for (int k = 0; k < (finale ? wild::DragonCount : 1); ++k) {
                    if (k) key(SDLK_RIGHT);
                    key(SDLK_RETURN);
                    const auto& f = app.flight();
                    for (int n = 0; n < 1900 && !f.done(); ++n) {
                        const auto& pilot = f.pilots[0];
                        for (const auto& drop : f.drops) {
                            if (drop.type != wild::SkyObject::Star) continue;
                            if (drop.lane < pilot.lane) key(SDLK_a);
                            if (drop.lane > pilot.lane) key(SDLK_d);
                            break;
                        }
                        if (pilot.charge && !pilot.reload) key(SDLK_x);
                        run(1);
                    }
                    if (!f.won()) throw std::runtime_error("Dragon rescue replay failed");
                }
                if (finale) {
                    key(SDLK_v);
                    run(38);
                } else if (opts.scene == "world-dragon-form" || opts.scene == "world-dragon-breath") {
                    key(SDLK_e);
                    key(SDLK_ESCAPE);
                    key(SDLK_ESCAPE);
                    key(SDLK_1);
                    key(SDLK_SPACE);
                    run(67);
                    if (opts.scene == "world-dragon-breath") {
                        key(SDLK_u);
                        key(SDLK_x);
                        run(9);
                    }
                } else run(15);
            }
        } else if (opts.scene == "world-album" || opts.scene.starts_with("world-wonder-")) {
            key(SDLK_o);
            if (opts.scene != "world-album") {
                for (int j = 1; j <= wild::RegionCount; ++j) {
                    if (opts.scene == "world-wonder-" + std::to_string(j)) break;
                    key(SDLK_RIGHT);
                }
                key(SDLK_TAB);
            }
            run(41);
        } else if (opts.scene == "world-updraft" || opts.scene == "world-lookout") {
            key(SDLK_o);
            key(SDLK_RETURN);
            key(SDLK_e);
            run(625);
            if (opts.scene == "world-updraft") {
                key(SDLK_e, SDL_KEYUP);
                key(SDLK_SPACE);
                run(42);
            }
        } else if (opts.scene == "world-portrait") {
            key(SDLK_1);
            key(SDLK_h);
            key(SDLK_v);
            key(SDLK_t);
            key(SDLK_t);
            key(SDLK_b);
        } else if (opts.scene == "world-songs")
            key(SDLK_j);
        else if (opts.scene == "world-spirit") {
            key(SDLK_j);
            key(SDLK_RIGHT);
            key(SDLK_RIGHT);
        } else if (opts.scene == "world-haven" || opts.scene == "world-village") {
            key(SDLK_1);
            key(SDLK_e);
            key(SDLK_w);
            run(opts.scene == "world-village" ? 6200 : 45);
            key(SDLK_c);
            for (int i = 0; i < (opts.scene == "world-village" ? 6 : 1); ++i) {
                app.render();
                key(SDLK_RETURN);
                key(SDLK_DOWN);
            }
            run(85);
        } else if (opts.scene == "world-race" || opts.scene == "world-pair" || opts.scene == "world-bond"
            || opts.scene == "world-concert") {
            key(SDLK_j);
            app.render();
            if (opts.scene == "world-pair") key(SDLK_DOWN);
            key(SDLK_RETURN);
            key(SDLK_e);
            key(SDLK_w);
            if (opts.scene == "world-pair") key(SDLK_PERIOD);
            run(opts.scene == "world-pair" || opts.scene == "world-race" ? 118 : 638);
            if (opts.scene == "world-concert") {
                key(SDLK_j);
                key(SDLK_n);
                key(SDLK_RETURN);
                run(69);
                key(SDLK_1);
                run(17);
                key(SDLK_2);
                run(17);
            }
        } else if (opts.scene == "world-guide")
            select(2);
        else if (opts.scene == "world-sunset") {
            for (int i = 0; i < 5; ++i) key(SDLK_RIGHTBRACKET);
        } else if (opts.scene != "title") {
            bool duo = opts.scene == "world-duo";
            select(duo ? 1 : 0);
            if (opts.scene == "world-map") key(SDLK_g);
            else if (opts.scene == "world-city" || opts.scene == "world-shop") {
                key(SDLK_t);
                key(SDLK_e);
                run(149);
                if (opts.scene == "world-shop") key(SDLK_t);
            } else if (opts.scene != "world-start") {
                key(SDLK_e);
                if (duo) {
                    key(SDLK_PERIOD);
                    key(SDLK_UP);
                }
                run(opts.scene == "world-flight" ? 194 : duo ? 62 : 31);
                if (opts.scene == "world-photo") key(SDLK_h);
            }
        }
    } else if (opts.scene == "farfield-cover") {
        app.render();
        key(SDLK_LEFTBRACKET);
    } else if (opts.scene == "farfield" || opts.scene == "farfield-duo" || opts.scene == "sunspoke"
        || opts.scene == "farfield-crew" || opts.scene == "farfield-atlas" || opts.scene == "farfield-maker") {
        app.render();
        key(SDLK_RETURN);
        if (opts.scene == "farfield-crew") {
            select(4);
            app.render();
            key(SDLK_DOWN);
        } else if (opts.scene == "farfield-maker") {
            select(5);
            key(SDLK_LEFTBRACKET);
        } else {
            bool duo = opts.scene == "farfield-duo";
            if (duo) key(SDLK_2);
            select(0);
            if (opts.scene == "farfield-atlas") {
                app.render();
                key(SDLK_DOWN);
                key(SDLK_DOWN);
            } else {
                select(0);
                if (opts.scene != "sunspoke") {
                    select(0);
                    key(SDLK_e);
                    key(SDLK_w);
                    key(SDLK_SPACE);
                    if (duo) {
                        key(SDLK_PERIOD);
                        key(SDLK_UP);
                        key(SDLK_SLASH);
                    }
                    run(40);
                }
            }
        }
    } else if (opts.scene == "maker") {
        app.render();
        key(SDLK_RETURN);
        select(5);
        key(SDLK_6);
        key(SDLK_DOWN);
        key(SDLK_RIGHT);
    } else if (opts.scene == "starcoil" || opts.scene == "planet" || opts.scene == "planets"
        || opts.scene == "duo" || opts.scene == "star-intro" || opts.scene == "restored"
        || opts.scene == "guardian" || opts.scene == "rally" || opts.scene == "crew"
        || opts.scene == "workshop") {
        app.render();
        key(SDLK_RETURN);
        if (opts.scene == "crew")
            select(4);
        else if (opts.scene == "workshop")
            select(3);
        else if (opts.scene == "rally") {
            key(SDLK_2);
            select(2);
            key(SDLK_e);
            key(SDLK_PERIOD);
            run(25);
        } else if (opts.scene != "starcoil") {
            if (opts.scene == "duo") key(SDLK_2);
            select(1);
            if (opts.scene == "planets") {
                app.render();
                key(SDLK_DOWN);
                key(SDLK_DOWN);
            } else if (opts.scene == "star-intro")
                select(0);
            else {
                select(0);
                select(0);
                key(SDLK_e);
                key(SDLK_w);
                key(SDLK_SPACE);
                if (opts.scene == "duo") {
                    key(SDLK_PERIOD);
                    key(SDLK_UP);
                    key(SDLK_SLASH);
                    run(38);
                } else if (opts.scene == "restored") {
                    for (int j = 0; j < 1500 && app.page() == wild::Page::StarPlay; ++j) {
                        auto& pilot = app.star().snakes[0];
                        if (app.star().boss() && pilot.progress > .5f && !pilot.tuned && !pilot.cooldown)
                            key(SDLK_x);
                        run(1);
                    }
                    if (app.star().state != wild::OrbitState::Cleared)
                        throw std::runtime_error("Could not restore Petalhome");
                } else if (opts.scene == "guardian") {
                    for (int i = 0; i < 800 && !app.star().boss(); ++i)
                        run(1);
                    if (!app.star().boss()) throw std::runtime_error("Guardian did not appear");
                    run(76);
                } else
                    run(52);
            }
        }
    } else if (opts.scene == "post" || opts.scene == "mail") {
        app.render();
        key(SDLK_DOWN);
        key(SDLK_RETURN);
        select(2);
        if(opts.scene=="mail") {
            select(2);
            key(SDLK_e);
            run(45);
        }
    } else if (opts.scene == "sky" || opts.scene == "flight" || opts.scene == "patrol" || opts.scene == "town"
        || opts.scene == "isles" || opts.scene == "sky-photo" || opts.scene == "dragon") {
        app.render();
        key(SDLK_DOWN);
        key(SDLK_RETURN);
        if (opts.scene != "sky") {
            select(opts.scene=="patrol" ? 1 : 0);
            if (opts.scene!="patrol") select(0);
            key(SDLK_e);
            if (opts.scene=="patrol") {
                run(26);
                key(SDLK_k);
                run(4);
            } else if (opts.scene=="town" || opts.scene=="dragon") {
                for (int rescue=0;rescue<8;++rescue) {
                    key(SDLK_e);
                    key(SDLK_w);
                    key(SDLK_k);
                    for(int j=0; j<900 && app.page()==wild::Page::Flight; ++j) {
                        if(j%155==0) key(SDLK_x);
                        run(1);
                    }
                    if(app.skyhold().state!=wild::SkyState::Saved)
                        throw std::runtime_error("Skyhold capture failed to rescue crew");
                    select(0);
                }
                if(opts.scene=="town"){
                    key(SDLK_b);
                    app.render();
                    for(int i=0;i<6;++i){
                        key(SDLK_RETURN);
                        key(SDLK_DOWN);
                    }
                    key(SDLK_r);
                    run(90);
                }else{
                    key(SDLK_e);
                    key(SDLK_w);
                    for(int j=0; j<500 && !app.skyhold().isBoss();++j)run(1);
                    if(!app.skyhold().isBoss()) throw std::runtime_error("Dragon not found");
                    key(SDLK_k);
                    run(90);
                }
            } else {
                run(62);
                if (opts.scene=="isles") key(SDLK_TAB);
                if (opts.scene=="sky-photo") {
                    key(SDLK_h);
                    for(int i=0;i<26;++i) key(SDLK_LEFT);
                    key(SDLK_TAB);
                }
            }
        }
    } else if (opts.scene == "shark") {
        select(0);
        key(SDLK_r);
        key(SDLK_DOWN);
        key(SDLK_DOWN);
        run(23);
    } else if (opts.scene == "riptide") {
        select(0);
        key(SDLK_r);
        select(0);
        key(SDLK_w);
        run(34);
    } else if (opts.scene == "chart" || opts.scene == "reef" || opts.scene == "wreck" || opts.scene == "city"
        || opts.scene == "tavi" || opts.scene == "dive") {
        select(0);
        if (opts.scene != "chart") {
            if (opts.scene == "wreck" || opts.scene == "city") key(SDLK_TAB);
            select(opts.scene == "city" ? 2 : opts.scene == "wreck" ? 1 : 0);
            if (opts.scene == "reef" || opts.scene == "dive") select(0);
            if (opts.scene != "tavi") {
                key(SDLK_w);
                run(opts.scene == "dive" ? 34 : 13);
            }
        }
    } else if (opts.scene == "story" || opts.scene == "book" || opts.scene == "journey") {
        select(1);
        if (opts.scene != "book") {
            select(0);
            if (opts.scene == "journey") {
                for (int i = 0; i < 5; ++i)
                    key(SDLK_RETURN);
                key(SDLK_w);
            }
            run(18);
        }
    } else if (opts.scene == "courses" || opts.scene == "rush" || opts.scene == "petal"
        || opts.scene == "aurora") {
        select(3);
        if (opts.scene != "courses") {
            select(opts.scene == "petal" ? 1 : opts.scene == "aurora" ? 2 : 0);
            key(SDLK_w);
            run(16);
            key(SDLK_LSHIFT);
            run(5);
        }
    } else if (opts.scene == "dash") {
        select(2);
        key(SDLK_e);
        run(51);
        key(SDLK_LSHIFT);
        run(5);
    } else if (opts.scene == "wardrobe" || opts.scene == "outfit") {
        select(4);
        if (opts.scene == "outfit") {
            for (int i=0;i<5;++i) key(SDLK_LEFT);
        } else key(SDLK_RIGHT);
    } else if (opts.scene == "guide" || opts.scene == "settings")
        select(opts.scene == "guide" ? 5 : 6);
    else if (opts.scene == "classic" || opts.scene == "scores") {
        select(7);
        if (opts.scene == "scores") select(2);
    } else if (opts.scene != "title") {
        select(2);
        if (opts.scene == "capital" || opts.scene == "market" || opts.scene == "evolution"
            || opts.scene == "atlas") {
            key(SDLK_e);
            run(opts.scene == "capital" ? 136 : 162);
            key(SDLK_e, SDL_KEYUP);
            if (opts.scene == "atlas") key(SDLK_TAB);
            if (opts.scene == "market" || opts.scene == "evolution") {
                key(SDLK_t);
                if (opts.scene == "evolution") {
                    app.render();
                    key(SDLK_RETURN);
                    key(SDLK_u);
                    app.render();
                    for (int i = 0; i < 3; ++i)
                        key(SDLK_DOWN);
                }
            }
        } else if (opts.scene == "rain") {
            key(SDLK_e);
            run(110);
            key(SDLK_e, SDL_KEYUP);
            key(SDLK_s);
            run(854);
        } else if (opts.scene == "night" || opts.scene == "dusk") {
            key(SDLK_e);
            run(110);
            key(SDLK_e, SDL_KEYUP);
            key(SDLK_s);
            run(1090);
            if (opts.scene == "night") {
                key(SDLK_b);
                key(SDLK_c);
                run(490);
            }
        } else if (opts.scene == "glide" || opts.scene == "photo") {
            key(SDLK_e);
            run(63);
            key(SDLK_SPACE);
            run(27);
            if (opts.scene == "photo") {
                key(SDLK_z);
                key(SDLK_h);
            }
        } else if (opts.scene != "ready") {
            key(SDLK_RETURN);
            run(13);
            if (opts.scene == "pause") key(SDLK_ESCAPE);
        }
    }
    app.render();
    int width, height;
    if (SDL_GetRendererOutputSize(renderer, &width, &height) != 0) throw std::runtime_error(SDL_GetError());
    auto surface = pixels(width, height);
    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch)
        != 0)
        throw std::runtime_error(SDL_GetError());
    auto path = opts.screenshot.string();
    int result = opts.screenshot.extension() == ".png" ? IMG_SavePNG(surface.get(), path.c_str())
                                                       : SDL_SaveBMP(surface.get(), path.c_str());
    if (result != 0) throw std::runtime_error(SDL_GetError());
}

} // namespace

int main(int argc, char** argv)
{
    try {
        auto opts = options(argc, argv);
        bool snapshot = !opts.screenshot.empty();
        Session session(!snapshot);
        int width = ScreenW;
        SDL_Rect bounds;
        if (!snapshot && SDL_GetDisplayUsableBounds(0, &bounds) == 0)
            width = std::min({ ScreenW, bounds.w - 60, (bounds.h - 86) * 16 / 9 });
        Uint32 flags = snapshot ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
        Owned<SDL_Window> window(SDL_CreateWindow(
            "Snakecraft", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, width * 9 / 16, flags));
        if (!window) throw std::runtime_error(SDL_GetError());
        SDL_SetWindowMinimumSize(window.get(), 800, 450);
        Owned<SDL_Renderer> renderer;
        if (!snapshot)
            renderer.reset(
                SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
        if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
        if (!renderer || SDL_RenderSetLogicalSize(renderer.get(), ScreenW, ScreenH) != 0)
            throw std::runtime_error(SDL_GetError());

        Canvas canvas(renderer.get(), assets());
        const char* home = std::getenv("HOME");
        auto data = fs::path(home ? home : ".") / ".snakecraft";
        if (snapshot) {
            if (!opts.seed) opts.seed = 1770;
            data = fs::temp_directory_path()
                / ("snakecraft-capture-" + std::to_string(std::random_device { }()));
        } else {
            std::error_code ec;
            fs::create_directories(data, ec);
            if (ec) std::cerr << "Cannot create save directory: " << ec.message() << '\n';
        }
        auto photos = !snapshot && home ? fs::path(home) / "Pictures" / "Snakecraft" : data / "photos";
        wild::Expedition app(window.get(), canvas, data, opts.seed, photos);
        if (snapshot) {
            if (!fs::create_directory(data)) throw std::runtime_error("Cannot create capture directory");
            struct Cleanup {
                fs::path path;
                ~Cleanup() {
                    std::error_code ec;
                    fs::remove_all(path, ec);
                }
            } cleanup { data };
            capture(renderer.get(), app, opts);
            return 0;
        }

        using Clock = std::chrono::steady_clock;
        auto lastFrame = Clock::now();
        while (app.running()) {
            auto frame = Clock::now();
            SDL_Event e { };
            while (SDL_PollEvent(&e))
                app.event(e);
            app.advance(std::min(.07, std::chrono::duration<double>(frame - lastFrame).count()));
            lastFrame = frame;
            SDL_SetRenderDrawColor(renderer.get(), 6, 13, 20, 255);
            SDL_RenderClear(renderer.get());
            app.render();
            SDL_RenderPresent(renderer.get());
            auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - frame).count();
            if (spent < 15) SDL_Delay(static_cast<Uint32>(15 - spent));
        }
    } catch (const std::exception& e) {
        std::cerr << "Snakecraft failed: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
