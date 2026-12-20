#include "Expedition.hpp"

namespace snakecraft::wild {
using enum Align;
void Expedition::saveCourse()
{
    if (!makerCorrupt_) makerError_ = !course_.save(data_);
}
void Expedition::makerInput(SDL_Keycode k)
{
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) return starAction(Action::RaceCourse);
    if (k == SDLK_TAB) {
        nest_ = (nest_ + 1) % 3;
        cursor_ = course_.cells[nest_];
        sound_->play(Cue::Select);
    } else if (k == SDLK_SPACE) {
        if (!course_.place(nest_, cursor_)) {
            notify("Move away from the start or the other nests");
            sound_->play(Cue::Error);
            return;
        }
        saveCourse();
        sound_->play(Cue::Build);
        notify("Nest placed");
    } else if ((k >= SDLK_1 && k <= SDLK_6) || k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET) {
        int world = k == SDLK_LEFTBRACKET ? (course_.world + PlanetCount - 1) % PlanetCount
            : k == SDLK_RIGHTBRACKET      ? (course_.world + 1) % PlanetCount
                                           : int(k - SDLK_1);
        if (course_.world != world) {
            course_.world = world;
            course_.best[0] = course_.best[1] = 0;
            saveCourse();
            sound_->play(Cue::Select);
        }
    } else if (k == SDLK_c) {
        notify(SDL_SetClipboardText(course_.encode().c_str()) == 0 ? "Course code copied"
                                                                   : "Unable to copy code");
    } else if (k == SDLK_v) {
        char* text = SDL_GetClipboardText();
        auto data = PlanetCode::parse(text ? text : "");
        SDL_free(text);
        if (!data) {
            notify("That course code is invalid");
            return;
        }
        if (data->encode() != course_.encode()) course_ = *data;
        cursor_ = course_.cells[nest_];
        saveCourse();
        sound_->play(Cue::Unlock);
        notify("Course loaded");
    } else {
        int x = int(k == SDLK_LEFT || k == SDLK_a) - int(k == SDLK_RIGHT || k == SDLK_d);
        int y = int(k == SDLK_DOWN || k == SDLK_s) - int(k == SDLK_UP || k == SDLK_w);
        cursor_ = PlanetCode::move(cursor_, x, y);
    }
}

void Expedition::makerScene(float t)
{
    island_.previewCourse(course_, cursor_, nest_, t);
    auto p = island_.project({ 0, 0, 12.5f });
    int x = int(p.x), y = int(p.y);
    auto trial = course_;
    bool allowed = trial.place(nest_, cursor_);
    for (int sign : { -1, 1 })
        for (int a : { -1, 1 }) {
            for (int j = 0; j < 3; ++j) {
                Color color = allowed ? Ivory : Coral;
                c_.line(x + sign * 36, y + a * (36 - j), x + sign * 16, y + a * (36 - j), color);
                c_.line(x + sign * (36 - j), y + a * 36, x + sign * (36 - j), y + a * 16, color);
            }
        }
    backdrop();
    glass({ 46, 36, 518, 741 }, 221);
    c_.text("Planet Maker", 305, 90, 53, Gold, Center);
    c_.text(Planets[course_.world].name, 305, 155, 39, Ivory, Center);
    c_.text("Place three nests on your globe.", 305, 205, 30, Mist, Center);
    hotkey(88, 265, "[  ]", "Planet   " + std::to_string(course_.world + 1) + " / 12");
    hotkey(88, 317, "Arrows", "Rotate");
    hotkey(88, 369, "Tab", "Choose nest   " + std::to_string(nest_ + 1) + " / 3");
    hotkey(88, 421, "Space", "Place at crosshair");
    glass({ 79, 469, 452, 120 });
    c_.text(course_.encode(), 305, 504, 39, Aqua, Center);
    hotkey(104, 553, "C", "Copy code");
    hotkey(309, 553, "V", "Load code");
    button(Action::RaceCourse, { 79, 613, 452, 66 }, "Race course", Sprite::Trophy, "Enter");
    c_.text("Esc   Back to Starcoil", 305, 725, 27, Mist, Center);
    glass({ 698, 663, 617, 94 });
    auto best = course_.best[party_ - 1];
    std::string record = best ? std::to_string(int(best * 100) / 100) + "."
            + std::to_string(100 + int(best * 100) % 100).substr(1) + " s"
                              : "Unplayed";
    c_.text(std::string(party_ == 1 ? "Solo" : "Co-op") + "    /    Best   " + record, 1006, 692, 31, Gold,
        Center);
    c_.text("Coil all three nests. Pulse for a burst of speed.", 1006, 730, 25, Ivory, Center);
}
} // namespace snakecraft::wild
