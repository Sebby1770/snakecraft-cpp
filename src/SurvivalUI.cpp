#include "Expedition.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {
constexpr auto Mid = Align::Center;
constexpr auto End = Align::Right;
std::string num(int n)
{
    return std::to_string(n);
}
std::string clockText(int time)
{
    return num(time / 60) + ":" + (time % 60 < 10 ? "0" : "") + num(time % 60);
}
}

void Expedition::glass(SDL_Rect a, int alpha)
{
    c_.fill({ a.x + 6, a.y, a.w - 12, a.h }, Ink, alpha);
    c_.fill({ a.x, a.y + 6, 6, a.h - 12 }, Ink, alpha);
    c_.fill({ a.x + a.w - 6, a.y + 6, 6, a.h - 12 }, Ink, alpha);
    c_.fill({ a.x + 9, a.y, a.w - 18, 2 }, 0xd5f8ff, 52);
}

void Expedition::button(
    Action action, SDL_Rect a, const std::string& label, Sprite icon, const std::string& value)
{
    bool active = focus_ == int(buttons_.size());
    buttons_.push_back({ a, action });
    Color fg = active ? Ink : Ivory;
    c_.panel(a, active ? Gold : 0x163549, active ? 0xde8028 : 0x547a8a);
    c_.fill({ a.x + 10, a.y + 6, a.w - 20, 3 }, active ? 0xfff7b5 : 0x345c6e);
    c_.fill({ a.x + 10, a.y + a.h - 10, a.w - 20, 4 }, active ? 0xf7af3e : Night);
    int y = a.y + a.h / 2, pad = icon == Sprite::Count ? 26 : 69;
    if (icon != Sprite::Count) icons_.icon(icon, a.x + 38, y, 34);
    c_.text(label, a.x + pad, y - 1, 36, fg, Align::Left, a.w - pad - (value.empty() ? 51 : 156));
    if (!value.empty())
        c_.text(value, a.x + a.w - 28, y - 1, 32, active ? Ink : Aqua, End, 142);
    else if (active) {
        for (int j = -2; j <= 2; ++j)
            c_.fill({ a.x + a.w - 41 + (2 - std::abs(j)) * 4, y - 2 + j * 4, 8, 4 }, fg);
    }
}

void Expedition::home()
{
    backdrop();
    int mid = 316;
    int top = saved_ ? 29 : 48;
    c_.logo(mid - 215, top, 11, true);
    c_.sparkle(mid - 219, top + 23, 11, Gold);
    c_.sparkle(mid + 210, top + 162, 12, Ivory);
    int y = top + 289;
    glass({ mid - 181, y - 24, 362, 48 });
    c_.text("S T A R F A L L", mid, y - 1, 37, Gold, Mid, 320, 2);
    icons_.icon(Sprite::Star, mid - 151, y, 22);
    icons_.icon(Sprite::Star, mid + 151, y, 22);
    y += 41;
    auto choice = [&](Action a, const std::string& label, Sprite s) {
        button(a, { mid - 184, y, 368, 55 }, label, s);
        y += 64;
    };
    if (saved_) choice(Action::Load, "Continue", Sprite::Head);
    choice(Action::New, "New Survival", Sprite::Wood);
    choice(Action::Wardrobe, "Wardrobe", Sprite::Star);
    choice(Action::Help, "How to Play", Sprite::Scroll);
    choice(Action::Options, "Settings", Sprite::Gear);
    choice(Action::Classic, "Classic 2D", Sprite::Apple);
    c_.text("W / S   Navigate       Enter   Select       Q   Quit", mid, y + 22, 25, Ivory, Mid, 440, 2);
}

void Expedition::hotkey(int x, int y, const std::string& key, const std::string& label)
{
    int w = std::max(31, 16 + int(key.size()) * 12);
    c_.box({ x, y - 15, w, 32 }, 0x446073, 4);
    c_.box({ x + 2, y - 13, w - 4, 26 }, 0x203d4f, 3);
    c_.text(key, x + w / 2, y - 1, 23, Gold, Mid, w - 6);
    c_.text(label, x + w + 9, y - 1, 24, Ivory);
}

void Expedition::map()
{
    constexpr int x = 1317, y = 121, radius = 87;
    auto circle = [&](int cx, int cy, int size, Color color, int alpha) {
        for (int j = -size; j <= size; ++j) {
            int d = int(std::sqrt(float(size * size - j * j)));
            c_.fill({ cx - d, cy + j, 2 * d + 1, 1 }, color, alpha);
        }
    };
    circle(x, y, radius + 8, Ink, 215);
    circle(x, y, radius + 4, 0xffd269, 225);
    circle(x, y, radius + 2, 0x173d4a, 255);
    circle(x, y, radius, 0x215d50, 244);
    constexpr float scale = radius / Radius;
    const auto side = right(viewYaw()), ahead = forward(viewYaw());
    auto coords = [&](Vec3 p) {
        return SDL_Point { x + int(dot(p, side) * scale), y - int(dot(p, ahead) * scale) };
    };
    for (const auto& n : game_.nodes) {
        auto [a, b] = coords(n.pos);
        switch (n.kind) {
        case Kind::Tree:
            c_.box({ a - 2, b - 2, 5, 5 }, 0x4d9e63, 1);
            break;
        case Kind::Ore:
            c_.box({ a - 2, b - 2, 5, 5 }, Aqua, 1);
            break;
        case Kind::Apple:
        case Kind::Golden:
            circle(a, b, 3, Ink, 150);
            circle(a, b, 2, n.kind == Kind::Golden ? Gold : 0xff8274, 255);
            break;
        case Kind::Rock:
            break;
        }
    }
    for (const auto& camp : game_.fires) {
        auto [a, b] = coords(camp.pos);
        circle(a, b, int(scale * FireRadius), Gold, 68);
        c_.sparkle(a, b, 6, Gold);
    }
    for (const auto& wolf : game_.wolves) {
        auto [a, b] = coords(wolf.pos);
        circle(a, b, 5, Ink, 255);
        circle(a, b, 4, 0xfd212a, 255);
    }
    for (auto segment : game_.body) {
        auto [a, b] = coords(segment);
        c_.fill({ a - 1, b - 1, 3, 3 }, Lime);
    }
    for (std::size_t i = 0; i < game_.stars.size(); ++i) {
        if (game_.starMask & (1u << i)) continue;
        auto [u, v] = coords(game_.stars[i]);
        circle(u, v, 8, Ink, 208);
        icons_.icon(Sprite::Star, u, v, 16);
    }
    auto [a, b] = coords(game_.head());
    circle(a, b, 7, Ink, 234);
    auto f = forward(game_.yaw);
    int dx = int(8 * dot(f, side)), dy = -int(8 * dot(f, ahead));
    circle(a, b, 4, Ivory, 255);
    circle(a + dx, b + dy, 3, Lime, 255);
    c_.text("N", x - int(104 * side.z), y + int(104 * ahead.z), 23, Ivory, Mid, 28, 2);
}

void Expedition::hud()
{
    glass({ 26, 26, 288, 124 });
    auto meter = [&](int y, Sprite icon, const char* name, float count, Color color) {
        icons_.icon(icon, 53, y, 26);
        c_.text(name, 75, y, 23, Ivory);
        c_.box({ 157, y - 7, 105, 14 }, 0x081221, 2);
        int fill = int(count + 0.5f);
        if (fill > 0) c_.box({ 159, y - 5, fill, 10 }, count < 21 ? Coral : color, 2);
        c_.text(num(fill), 298, y, 23, color, End);
    };
    meter(53, Sprite::Heart, "Health", game_.health, 0xff746d);
    meter(88, Sprite::Apple, "Food", game_.hunger, Gold);
    meter(123, Sprite::Star, "Stamina", game_.stamina, Aqua);
    glass({ 26, 160, 207, 46 });
    icons_.icon(Sprite::Head, 52, 183, 29);
    c_.text(num(int(game_.body.size())), 76, 183, 27, Lime);
    icons_.icon(Sprite::Trophy, 134, 183, 28);
    c_.text(num(game_.score), 159, 183, 27, Gold, Align::Left, 62);
    if (game_.shield) {
        glass({ 240, 160, 54, 46 });
        icons_.icon(Sprite::Shield, 267, 183, 34);
    }

    const bool night = game_.night();
    const int countdown = int(std::ceil((night ? CycleSeconds : NightStart) - game_.phase()));
    glass({ 560, 26, 320, 76 });
    std::string stage =
        (night ? "NIGHT " : "DAY ") + num(game_.day()) + (game_.endless ? "   ENDLESS" : "  /  3");
    c_.text(stage, 720, 50, 32, night ? Aqua : Gold, Mid);
    c_.text((night ? "Dawn in " : "Nightfall in ") + clockText(countdown), 720, 80, 25, Ivory, Mid);
    if (float seconds = game_.fireProtectionSeconds(); seconds > 0) {
        glass({ 581, 110, 278, 40 });
        c_.text("Safe by the fire    " + num(int(std::ceil(seconds))) + "s", 720, 130, 26, Gold, Mid);
    }

    map();
    glass({ 1191, 234, 222, 60 });
    if (game_.hasCompanion()) {
        icons_.icon(Sprite::Star, 1222, 264, 29);
        c_.text("Nova", 1246, 252, 26, Gold);
        c_.text("Apple magnet", 1246, 275, 23, Ivory);
    } else {
        c_.text("Hatch Nova", 1209, 252, 26, Gold);
        c_.text(num(game_.starCount()) + " / 3 stars", 1209, 275, 22, Ivory);
        // The gold compass needle leads to the closest unclaimed star.
        float nearest = 100;
        Vec3 target { };
        for (std::size_t i = 0; i < game_.stars.size(); ++i) {
            if (game_.starMask & (1u << i)) continue;
            auto v = game_.stars[i] - game_.head();
            v.y = 0;
            if (length(v) < nearest) {
                target = normalized(v);
                nearest = length(v);
            }
        }
        float x = dot(target, right(viewYaw())), y = -dot(target, forward(viewYaw()));
        c_.box({ 1347, 240, 49, 48 }, 0x24405a, 12);
        for (int k = -5; k <= 5; ++k) {
            c_.fill({ 1370 + int(x * (14 - std::abs(k) * 2) + k * y * 2),
                        262 + int(y * (14 - std::abs(k) * 2) - k * x * 2), 4, 4 },
                Gold);
        }
        for (int k = -10; k < 12; ++k)
            c_.fill({ 1370 + int(x * k), 262 + int(y * k), 4, 4 }, Gold);
    }
    glass({ 26, 633, 299, 98 });
    auto recipe = [&](int y, Sprite s, int amount, int cost, Action a, const char* key, const char* name) {
        icons_.icon(s, 56, y, 34);
        c_.text(num(amount) + " / " + num(cost), 82, y, 25, amount >= cost ? Lime : Ivory, Align::Left, 60);
        hotkey(155, y, key, name);
        buttons_.push_back({ { 26, y - 22, 299, 44 }, a });
    };
    recipe(660, Sprite::Wood, game_.wood, FireCost, Action::Build, "B", "Campfire");
    recipe(703, Sprite::Ore, game_.ore, ShieldCost, Action::Craft, "C", "Shield");
    glass({ 26, 744, 687, 48 });
    hotkey(41, 767, "A D", "Steer");
    hotkey(166, 767, "W", "Sprint");
    hotkey(284, 767, "S", "Brake");
    hotkey(399, 767, "SPACE", "Jump / Glide");
    hotkey(612, 767, "E", "Mine");
    glass({ 896, 744, 518, 48 });
    hotkey(912, 767, "H", "Photo");
    buttons_.push_back({ { 896, 744, 120, 48 }, Action::Photo });
    hotkey(1031, 767, "Z", "Look back");
    hotkey(1178, 767, "V", "View");
    hotkey(1281, 767, "ESC", "Pause");
    buttons_.push_back({ { 1160, 744, 111, 48 }, Action::Zoom });
    buttons_.push_back({ { 1271, 744, 143, 48 }, Action::Pause });
    if (ready_) {
        SDL_Rect panel { 467, 576, 506, 129 };
        c_.panel(panel, Night, Gold);
        c_.text(game_.endless ? "Endless survival" : "Survive three nights", 720, 608, 36, Gold, Mid);
        c_.text("Enter to move   /   Hold E to gather", 720, 645, 27, Ivory, Mid);
        c_.text("Tap Space to jump   /   Hold to glide", 720, 677, 25, Aqua, Mid);
        buttons_.push_back({ panel, Action::Start });
    } else if (game_.messageTime > 0) {
        glass({ 464, 626, 512, 48 });
        c_.text(game_.message, 720, 650, 28, Gold, Mid, 486);
    } else if (canRest()) {
        glass({ 520, 636, 400, 46 });
        c_.text(rest_ ? "Resting    /    Release X to wake" : "Hold X   Rest until dawn   (5x)", 720, 659, 27,
            Ivory, Mid);
    } else if (auto node = game_.miningTarget()) {
        glass({ 566, 636, 308, 46 });
        c_.text(node->kind == Kind::Ore ? "Hold E   Mine crystal" : "Hold E   Gather wood", 720, 658, 27,
            Ivory, Mid);
    } else if (game_.phase() > 37 && !night && game_.fires.empty()) {
        glass({ 503, 636, 434, 46 });
        c_.text(game_.wood >= FireCost ? "B   Light a fire to repel wolves" : "Gather wood before nightfall",
            720, 658, 27, Gold, Mid);
    }
    if (game_.hurt > 1.36f && motion_) {
        int a = int(138 * (game_.hurt - 1.36f));
        c_.fill({ 0, 0, ScreenW, ScreenH }, 0xff2920, a);
    }
}

void Expedition::help()
{
    c_.panel({ 288, 50, 864, 710 });
    c_.text("Survive Three Nights", 720, 105, 56, Gold, Mid);
    c_.text("Wolves come out at dusk. Make it to the fourth sunrise.", 720, 155, 30, Ivory, Mid);
    auto line = [&](int i, Sprite sprite, const char* key, const char* description) {
        int y = 207 + i * 50;
        icons_.icon(sprite, 342, y, 35);
        c_.text(key, 379, y, 28, Gold);
        c_.text(description, 553, y, 28, Ivory, Align::Left, 565);
    };
    line(0, Sprite::Head, "A / D", "Turn left or right. Your snake moves on its own.");
    line(1, Sprite::Star, "W / S", "Sprint or brake. Rest to recover stamina.");
    line(2, Sprite::Apple, "Eat fruit", "Restore food and health. Gold apples give more.");
    line(3, Sprite::Stone, "Space", "Tap to jump. Hold to glide for up to 3 seconds.");
    line(4, Sprite::Wood, "Hold E", "Harvest nearby trees and blue crystals.");
    line(5, Sprite::Dirt, "B   Campfire", "Repel wolves with 2 wood. Hold X to rest at night.");
    line(6, Sprite::Shield, "C   Shield", "Spend 1 ore to absorb the next hit.");
    line(7, Sprite::Poison, "Map", "Big red dots are wolves. Pink dots are apples.");
    line(8, Sprite::Star, "Stars", "Find 3 to hatch Nova, who collects nearby fruit.");
    c_.text("Right-drag   Look around    Z   Look back    V   Camera    H   Photo    Esc   Pause", 720, 651,
        25, Mist, Mid);
    button(Action::Back, { 620, 681, 200, 55 }, "Back");
}

void Expedition::dialog()
{
    if (page_ == Page::Help) return help();
    if (page_ == Page::Options) {
        c_.panel({ 418, 66, 604, 676 });
        c_.text("Settings", 720, 130, 58, Gold, Mid);
        auto option = [&](int i, Action a, const char* label, const char* value) {
            button(a, { 480, 190 + 76 * i, 480, 60 }, label, Sprite::Count, value);
        };
        option(0, Action::Music, "Music", !sound_->available() ? "No audio" : music_ ? "On" : "Off");
        option(1, Action::Sound, "Sound effects",
            !sound_->available() ? "No audio"
                : effects_       ? "On"
                                 : "Off");
        option(2, Action::Motion, "Motion", motion_ ? "Full" : "Reduced");
        option(3, Action::Zoom, "Camera", zoom_ == 1 ? "Follow" : zoom_ == 0 ? "Close" : "Wide");
        option(4, Action::Fullscreen, "Fullscreen",
            SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN ? "On" : "Off");
        c_.text("F   Fullscreen       Enter   Change       Esc   Back", 720, 609, 25, Mist, Mid);
        button(Action::Back, { 620, 650, 200, 57 }, "Back");
        return;
    }
    bool won = game_.status == Status::Won, pause = page_ == Page::Paused;
    c_.panel({ 405, 58, 630, 694 });
    c_.text(pause ? "Paused" : won ? "Sunrise!" : "Run Over", 720, 124, 67, Gold, Mid);
    c_.text("Score  " + num(game_.score) + "      Length  " + num(int(game_.body.size())) + "      Time  "
            + clockText(int(game_.elapsed)),
        720, 188, 31, Ivory, Mid);
    int y = 222;
    auto item = [&](Action a, const char* name, Sprite s) {
        button(a, { 535, y, 370, 53 }, name, s);
        y += 64;
    };
    if (pause) {
        item(Action::Resume, "Resume", Sprite::Head);
        item(Action::Save, "Save Survival", Sprite::Scroll);
        item(Action::Wardrobe, "Wardrobe", Sprite::Star);
        item(Action::Help, "How to Play", Sprite::Apple);
        item(Action::Options, "Settings", Sprite::Gear);
        item(Action::Retry, "Restart", Sprite::Wood);
    } else {
        c_.text(game_.message, 720, 245, 34, won ? Lime : Coral, Mid, 543);
        c_.text("Best score   " + num(best_), 720, 299, 29, Gold, Mid);
        y = 358;
        if (won) item(Action::Endless, "Keep Surviving", Sprite::Trophy);
        item(Action::Retry, "Try Again", Sprite::Head);
        item(Action::New, "New Island", Sprite::Wood);
    }
    item(Action::Home, "Main Menu", Sprite::Star);
    c_.text(pause ? "F5   Save      F9   Load      Q   Quit" : "R   Retry      F9   Load      Esc   Menu",
        720, 698, 26, Mist, Mid);
}

void Expedition::render()
{
    if (classic_) {
        classic_->render();
        if (classic_->screen() == Screen::Title) {
            glass({ 1119, 737, 294, 50 });
            c_.text("Esc   Return to Survival", 1266, 762, 27, Ivory, Mid);
        }
        return;
    }
    bool preview = page_ == Page::Home || page_ == Page::Wardrobe
        || ((page_ == Page::Options || page_ == Page::Help) && parent_ == Page::Home);
    constexpr float distances[] = { .78f, 1.f, 1.34f };
    island_.draw(game_, motion_ ? time_ : 0, viewYaw(), distances[zoom_], preview,
        page_ == Page::Wardrobe ? browsing_ : wearing_, page_ == Page::Photo ? &lens_ : nullptr);
    buttons_.clear();
    if (page_ == Page::Play)
        hud();
    else if (page_ == Page::Home)
        home();
    else if (page_ == Page::Wardrobe)
        wardrobe();
    else if (page_ == Page::Photo)
        photo();
    else {
        c_.fill({ 0, 0, ScreenW, ScreenH }, 0x041524, 171);
        dialog();
    }
    if (clock_ < until_ && !notice_.empty()) {
        int y = page_ == Page::Play ? 191 : page_ == Page::Photo ? 64 : page_ == Page::Wardrobe ? 219 : 776;
        glass({ 490, y - 23, 460, 46 }, 232);
        c_.text(notice_, 720, y, 27, Gold, Mid, 439);
    }
}
} // namespace snakecraft::wild
