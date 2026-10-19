#include "app/Scene.hpp"
#include "sim/Ledger.hpp"
#include "sim/Run.hpp"

#include "raylib.h"

#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

namespace {

std::string saveDir()
{
    const char* home = std::getenv("HOME");
    const std::string dir = (home != nullptr ? std::string(home) : std::string("/tmp")) + "/.snakecraft";
    std::filesystem::create_directories(dir);
    return dir;
}

} // namespace

int main()
{
    std::random_device device;
    snakecraft::Run run(device());
    const bool smoke = std::getenv("SNAKECRAFT_SMOKE") != nullptr;
    if (const char* tod = std::getenv("SNAKECRAFT_TOD")) {
        run.debugSetClock(static_cast<float>(std::atof(tod)) * snakecraft::Run::kDay);
    }
    if (const char* face = std::getenv("SNAKECRAFT_FACE")) {
        if (std::string(face) == "river") {
            run.debugSetPose(0.f, 12.f, 3.1415926f);
        }
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
    InitWindow(1280, 720, "Snakecraft");
    if (!smoke) {
        DisableCursor();
    }
    SetTargetFPS(60);
    SetTraceLogLevel(LOG_WARNING);

    const std::string saves = saveDir();
    snakecraft::Ledger ledger(saves + "/runs.sqlite");
    float drawTime = 0.f;
    float orbit = 0.f;
    bool paused = false;
    bool wheel = false;
    int frames = 0;

    {
        snakecraft::Scene scene;
        while (!WindowShouldClose()) {
            const float dt = GetFrameTime();
            drawTime += dt > 0.f ? dt : 1.f / 60.f;
            if (IsKeyPressed(KEY_P)) paused = !paused;
            if (IsKeyPressed(KEY_TAB)) wheel = !wheel;
            if (IsKeyPressed(KEY_R)) {
                run.resetRun();
                paused = false;
            }
            if (IsKeyPressed(KEY_F5)) run.saveTo(saves);
            if (IsKeyPressed(KEY_F9)) run.loadFrom(saves);
            if (paused) orbit += dt;

            if (wheel) {
                const int keys[12] = {
                    KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX,
                    KEY_SEVEN, KEY_EIGHT, KEY_NINE, KEY_ZERO, KEY_MINUS, KEY_EQUAL,
                };
                for (int i = 0; i < 12; ++i) {
                    if (IsKeyPressed(keys[i])) {
                        run.buy(static_cast<snakecraft::Upgrade>(i));
                    }
                }
            }

            if (!paused && !wheel && !run.dead()) {
                const int bankBefore = run.bank();
                snakecraft::Intent intent;
                if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) intent.throttle += 1.f;
                if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) intent.throttle -= 0.4f;
                if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) intent.steer -= 1.f;
                if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) intent.steer += 1.f;
                if (!smoke && IsCursorHidden()) {
                    intent.steer += GetMouseDelta().x * 0.012f;
                }
                if (intent.steer > 1.f) intent.steer = 1.f;
                if (intent.steer < -1.f) intent.steer = -1.f;
                intent.lunge = IsKeyPressed(KEY_SPACE);
                intent.interact = IsKeyPressed(KEY_E);
                intent.burrow = IsKeyPressed(KEY_Q);
                run.tick(dt > 0.f ? dt : 1.f / 60.f, intent);
                if (run.bank() > bankBefore) {
                    ledger.record(run.seed(), run.score(), run.tier(), run.ownedMask(), "extract");
                }
                if (run.dead()) {
                    ledger.record(run.seed(), run.score(), run.tier(), run.ownedMask(), "death");
                }
            }

            if (!smoke && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                if (IsCursorHidden()) EnableCursor();
                else DisableCursor();
            }

            scene.draw(run, drawTime, wheel, paused, orbit, ledger.bestScore());
            if (smoke && ++frames >= 90) {
                break;
            }
        }
    }

    CloseWindow();
    return 0;
}
