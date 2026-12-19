#include "Evolution.hpp"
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
    c_.facet({ a.x, a.y + 4, a.w, a.h }, Ink, Ink, 13, 96);
    c_.facet(a, 0x183153, 0x071328, 13, alpha);
    for (int sign : { -1, 1 }) {
        int x = sign == 1 ? a.x : a.x + a.w - 1;
        c_.line(x, a.y + 13, x + 13 * sign, a.y, 0xa2dfed, 165);
        c_.line(x, a.y + a.h - 14, x + 13 * sign, a.y + a.h - 1, 0x79afdd, 131);
    }
    c_.fill({ a.x + 13, a.y, a.w - 26, 1 }, 0xb6edff, 165);
    c_.fill({ a.x + 13, a.y + a.h - 1, a.w - 26, 1 }, 0x6188c5, 145);
}

void Expedition::button(
    Action action, SDL_Rect a, const std::string& label, Sprite icon, const std::string& value)
{
    bool active = focus_ == int(buttons_.size()), home = page_ == Page::Home;
    buttons_.push_back({ a, action });
    Color fg = active ? 0x271e30 : Ivory;
    if (active && home && a.w > 300) {
        a.x -= 9;
        a.w += 18;
    }
    c_.facet({ a.x - 2, a.y + 4, a.w + 4, a.h }, Ink, Ink, 13, 194);
    c_.facet(a, active ? 0xffffb1 : 0x769abb, active ? 0xc9692b : 0x274268, 13);
    c_.facet(inset(a, 2), active ? 0xff9e25 : 0x102039, active ? 0xffe172 : 0x102039, 12);
    c_.facet(inset(a, 4), active ? 0xfff298 : 0x223e5d, active ? 0xffb842 : 0x142641, 10);
    int y = a.y + a.h / 2, pad = icon == Sprite::Count ? 25 : 76;
    if (icon != Sprite::Count) {
        int x = a.x + 37;
        c_.circle(x, y, 20, active ? 0x832c21 : 0x516b8c);
        c_.circle(x, y, 18, active ? 0x693321 : 0x0d1c33);
        icons_.icon(icon, x, y, 28);
        c_.fill({ a.x + 63, a.y + 11, 1, a.h - 22 }, active ? 0x6a3823 : 0xb3cfea, 95);
    }
    bool small = home && a.w < 300;
    c_.text(label, a.x + pad, y - 2, small ? 29 : home ? 35 : 34, fg, Align::Left, a.w - pad - (small ? 13 : value.empty() ? 47 : 152),
        active ? 0 : 2);
    if (small) return;
    if (!value.empty())
        c_.text(value, a.x + a.w - 26, y - 1, 31, active ? Ink : Aqua, End, 140);
    else if (active) {
        int x = a.x + a.w - 34 + (motion_ ? int(4 * std::sin(time_ * 5)) : 0);
        for (int d = -3; d <= 3; ++d)
            c_.fill({ x - std::abs(d) * 3, y + 3 * d - 1, 7, 3 }, 0x6b3726);
    } else if (home) {
        c_.facet({ a.x + a.w - 40, y - 5, 11, 11 }, 0xa1d7d5, 0x346595, 5);
    }
}

void Expedition::crest(int x, int y, Color c)
{
    for (int sign : { -1, 1 }) {
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 42 - i * 8; ++j) {
                int h = std::max(1, (44 - i * 8 - j) / 5);
                int u = x + sign * (13 + j);
                int v = y - 12 + i * 10 - j / 4;
                c_.fill({ u, v, 1, h + 2 }, 0x87372a);
                c_.fill({ u, v, 1, h }, mix(Ivory, c, j / 42.f));
            }
        }
    }
    c_.glow(x, y, 62, c, 123);
    c_.facet({ x - 17, y - 19, 35, 40 }, Gold, 0xc46429, 17);
    c_.facet({ x - 13, y - 15, 27, 32 }, 0x173b53, 0x15203d, 13);
    c_.facet({ x - 9, y - 11, 19, 24 }, 0xdbffff, 0x00d6c0, 9);
    c_.sparkle(x - 3, y - 6, 6, Ivory);
}

void Expedition::home()
{
    backdrop();
    constexpr int mid = 309;
    int y = saved_ ? 19 : 32;
    int motion = motion_ ? int(3 * std::sin(1.8f * time_)) : 0;
    y += motion;
    c_.glow(mid, y + 113, 350, 0x387fbb, 96);
    c_.logo(mid - 214, y, 11, true, true);
    crest(mid, y - 9, Gold);
    for (int sign : { -1, 1 }) {
        int tx = mid + sign * 219, ty = y + (sign == 1 ? 180 : 42);
        c_.glow(tx, ty, 39, Gold, 153);
        c_.sparkle(tx, ty, 12 + motion, Ivory);
    }
    int sub = y + 278;
    c_.facet({ mid - 183, sub - 26, 366, 52 }, 0xba7439, Gold, 25);
    c_.facet({ mid - 180, sub - 24, 360, 48 }, 0x252046, 0x0a1330, 23);
    c_.text("S T A R C O I L", mid, sub - 1, 39, Gold, Mid, 258, 2);
    for (int s : { -1, 1 }) {
        int x = mid + s * 145;
        c_.sparkle(x, sub, 9, Gold);
        c_.line(x + 11 * s, sub, mid + 222 * s, sub, Gold);
        c_.facet({ mid + 222 * s - 4, sub - 4, 9, 9 }, Ivory, Gold, 4);
    }
    int top = saved_ ? 334 : 350;
    if (saved_) {
        button(Action::Load, { mid - 229, top, 458, 47 }, "Continue Survival", Sprite::Head);
        top += 57;
    }
    button(Action::StarHub, { mid - 229, top, 458, 59 }, "Starcoil", Sprite::Star, "1 - 2 players");
    top += 72;
    int n = 0;
    auto choice = [&](Action a, const char* name, Sprite icon) {
        button(a, { mid - 229 + (n % 2) * 236, top + (n / 2) * 58, 222, 49 }, name, icon);
        ++n;
    };
    choice(Action::Harbor, "Skyhold", Sprite::Head);
    choice(Action::Chart, "Tidebound", Sprite::Golden);
    choice(Action::Book, "Whalesong", Sprite::Scroll);
    choice(Action::New, "Survival", Sprite::Wood);
    choice(Action::Courses, "Sky Rush", Sprite::Trophy);
    choice(Action::Wardrobe, "Wardrobe", Sprite::Star);
    choice(Action::Help, "How to Play", Sprite::Scroll);
    choice(Action::Options, "Settings", Sprite::Gear);
    choice(Action::Classic, "Classic 2D", Sprite::Apple);
    choice(Action::StarDuo, "Co-op", Sprite::Shield);
    c_.text("W / S   Navigate      Enter   Select      Q   Quit", mid, 776, 24, Ivory, Mid, 438, 2);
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
    c_.circle(x, y, radius + 8, Ink, 215);
    c_.circle(x, y, radius + 4, 0xffd269, 225);
    c_.circle(x, y, radius + 2, 0x173d4a, 255);
    c_.circle(x, y, radius, 0x215d50, 244);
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
            c_.circle(a, b, 3, Ink, 150);
            c_.circle(a, b, 2, n.kind == Kind::Golden ? Gold : 0xff8274, 255);
            break;
        case Kind::Rock:
            break;
        }
    }
    for (const auto& camp : game_.fires) {
        auto [a, b] = coords(camp.pos);
        c_.circle(a, b, int(scale * FireRadius), Gold, 68);
        c_.sparkle(a, b, 6, Gold);
    }
    for (const auto& wolf : game_.wolves) {
        auto [a, b] = coords(wolf.pos);
        c_.circle(a, b, 5, Ink, 255);
        c_.circle(a, b, 4, 0xfd212a, 255);
    }
    for (auto segment : game_.body) {
        auto [a, b] = coords(segment);
        c_.fill({ a - 1, b - 1, 3, 3 }, Lime);
    }
    for (std::size_t i = 0; i < game_.stars.size(); ++i) {
        if (game_.starMask & (1u << i)) continue;
        auto [u, v] = coords(game_.stars[i]);
        c_.circle(u, v, 8, Ink, 208);
        icons_.icon(Sprite::Star, u, v, 16);
    }
    mapPins(x, y, scale, viewYaw(), false);
    auto [a, b] = coords(game_.head());
    c_.circle(a, b, 7, Ink, 234);
    auto f = forward(game_.yaw);
    int dx = int(8 * dot(f, side)), dy = -int(8 * dot(f, ahead));
    c_.circle(a, b, 4, Ivory, 255);
    c_.circle(a + dx, b + dy, 3, Lime, 255);
    c_.text("N", x - int(104 * side.z), y + int(104 * ahead.z), 23, Ivory, Mid, 28, 2);
}

void Expedition::hud()
{
    // One compact instrument cluster leaves the central lane clear.
    glass({ 24, 24, 282, 156 }, 219);
    auto meter = [&](int y, Sprite icon, float count, Color color) {
        icons_.icon(icon, 52, y, 25);
        int fill = std::clamp(int(count + .5f), 0, 100);
        c_.facet({ 74, y - 9, 164, 18 }, 0x061024, 0x050b1a, 5);
        if (fill) c_.facet({ 77, y - 6, 158 * fill / 100, 12 }, mix(color, Ivory, .46f), color, 4);
        for (int i = 1; i < 5; ++i)
            c_.fill({ 77 + i * 158 / 5, y - 6, 2, 12 }, Ink, 88);
        c_.text(num(fill), 287, y, 24, fill <= 20 ? Coral : Ivory, End);
    };
    meter(48, Sprite::Heart, game_.health, 0xf34961);
    meter(83, Sprite::Apple, game_.hunger, 0xffac3a);
    meter(118, Sprite::Star, game_.stamina, 0x19d9ca);
    c_.fill({ 44, 138, 240, 1 }, 0x8dc7e3, 88);
    icons_.icon(Sprite::Head, 51, 157, 23);
    c_.text(num(int(game_.body.size())), 70, 157, 25, Lime);
    icons_.icon(Sprite::Trophy, 125, 157, 23);
    c_.text(num(game_.score), 144, 157, 25, Gold, Align::Left, 63);
    coin(227, 157);
    c_.text(num(game_.realm.coins), 248, 157, 24, Gold, Align::Left, 44);
    if (game_.shield) {
        c_.circle(309, 46, 22, Ink, 224);
        icons_.icon(Sprite::Shield, 309, 46, 31);
    }
    const bool night = game_.night();
    const int countdown = int(std::ceil((night ? CycleSeconds : NightStart) - game_.phase()));
    glass({ 595, 24, 250, 73 });
    std::string stage =
        (night ? "NIGHT " : "DAY ") + num(game_.day()) + (game_.endless ? "  ENDLESS" : "   /   3");
    c_.text(stage, 720, 48, 30, night ? Aqua : Gold, Mid);
    c_.text((night ? "Dawn in " : "Nightfall in ") + clockText(countdown), 720, 76, 23, Ivory, Mid);
    if (float seconds = game_.fireProtectionSeconds(); seconds > 0) {
        glass({ 581, 110, 278, 40 });
        c_.text("Safe by the fire    " + num(int(std::ceil(seconds))) + "s", 720, 130, 26, Gold, Mid);
    }
    map();
    kingdomHud();
    if (game_.chain || game_.frenzy > 0) {
        bool bonus = game_.frenzy > 0;
        glass({ 24, 273, 282, 54 });
        for (int i = 0; i < 4; ++i) {
            int x = 50 + 29 * i;
            c_.circle(x, 297, 11, 0x456075);
            if (bonus || i < game_.chain) icons_.icon(bonus ? Sprite::Golden : Sprite::Apple, x, 297, 22);
        }
        c_.text(bonus ? "2x   Frenzy " + num(int(std::ceil(game_.frenzy))) + "s"
                      : "Fruit   " + num(game_.chain) + " / 4",
            287, 296, 25, bonus ? Gold : Ivory, End, 121);
        c_.fill({ 41, 316, int(244 * (bonus ? game_.frenzy / 8 : game_.chainTime / 6)), 3 },
            bonus ? Gold : Coral);
    }
    glass({ 24, 679, 269, 103 });
    auto recipe = [&](int y, Sprite s, int amount, int cost, Action a, const char* key, const char* name) {
        icons_.icon(s, 51, y, 29);
        c_.text(num(amount) + " / " + num(cost), 76, y, 24, amount >= cost ? Lime : Ivory, Align::Left, 53);
        hotkey(139, y, key, name);
        buttons_.push_back({ { 24, y - 23, 269, 46 }, a });
    };
    recipe(707, Sprite::Wood, game_.wood, FireCost, Action::Build, "B", "Campfire");
    recipe(752, Sprite::Ore, game_.ore, ShieldCost, Action::Craft, "C", "Shield");
    actions();
    glass({ 1121, 679, 294, 103 });
    hotkey(1142, 707, "H", "Photo");
    hotkey(1264, 707, "V", "Camera");
    hotkey(1142, 752, "Z", "Rear");
    hotkey(1264, 752, "Esc", "Pause");
    buttons_.push_back({ { 1121, 679, 132, 50 }, Action::Photo });
    buttons_.push_back({ { 1253, 679, 162, 50 }, Action::Zoom });
    buttons_.push_back({ { 1253, 729, 162, 53 }, Action::Pause });
    if (ready_) {
        SDL_Rect panel { 431, 545, 578, 146 };
        c_.panel(panel, Night, Gold);
        c_.text(game_.endless ? "Endless survival" : "Survive three nights", 720, 579, 36, Gold, Mid);
        c_.text(game_.elapsed == 0 ? "Hold E to gather wood on the way to town"
                                   : "Enter to move   /   Hold E to gather",
            720, 618, 27, Ivory, Mid, 500);
        c_.text("A / D   Steer       W   Sprint       S   Brake       Shift   Dash", 720, 657, 26, Aqua, Mid);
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
    if (guide_) return fieldGuide();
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
    line(2, Sprite::Apple, "Eat fruit", "Chain 4 fruit within 6s of each other for a frenzy.");
    line(3, Sprite::Stone, "Space", "Tap to jump. Hold to glide. Tempest flies longer.");
    line(4, Sprite::Wood, "Hold E", "Harvest nearby trees and blue crystals.");
    line(5, Sprite::Dirt, "B   Campfire", "Repel wolves with 2 wood. Hold X to rest at night.");
    line(6, Sprite::Shield, "C   Shield", "Spend 1 ore to absorb the next hit.");
    line(7, Sprite::Poison, "Shift   Dash", "Burst forward and dodge hits. Brake to cancel.");
    line(8, Sprite::Star, "Stars", "Find 3 to hatch Nova, who collects nearby fruit.");
    c_.text("Right-drag   Look around    Z   Look back    V   Camera    H   Photo    Esc   Pause", 720, 651,
        25, Mist, Mid);
    button(Action::Back, { 423, 681, 172, 55 }, "Back");
    button(Action::Help, { 619, 681, 408, 55 }, "Kingdoms guide    >");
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
    if (inStars())return starScene();
    if (inSky()) return skyScene();
    if (underwater()) return tideScene();
    if (page_ == Page::Chapters || page_ == Page::Story || page_ == Page::Intermission) return storyScene();
    if (page_ == Page::Courses && focus_ < 3 && rush_->course != focus_) coursePreview(focus_);
    bool preview = page_ == Page::Growth || page_ == Page::Home || page_ == Page::Wardrobe
        || ((page_ == Page::Options || page_ == Page::Help) && parent_ == Page::Home);
    constexpr float distances[] = { .78f, 1.f, 1.34f };
    Form shown = Form::Hatchling;
    if (page_ == Page::Growth) {
        shown = game_.realm.form;
        if (focus_ >= 3 && focus_ < 6) shown = Form(focus_ - 2);
    }
    if (page_ == Page::Home || starPhoto_)
        island_.starWorld(stars_, motion_ ? time_ : 0, wearing_,
            starPhoto_ ? StarView::Play : StarView::Cover, 0, starPhoto_ ? &lens_ : nullptr);
    else if (skyPhoto_)
        island_.skyWorld(
            skyhold(), motion_ ? time_ : 0, angle_, wearing_, SkyView::World, &lens_, -1, post());
    else if (divePhoto_)
        island_.ocean(dive_, motion_ ? time_ : 0, angle_, wearing_, divePhoto_ ? DiveView::Swim : DiveView::Title,
            divePhoto_ ? &lens_ : nullptr);
    else
        island_.draw(game_, motion_ ? time_ : 0, viewYaw(), distances[zoom_], preview,
        page_ == Page::Wardrobe ? browsing_ : wearing_, page_ == Page::Photo ? &lens_ : nullptr,
        page_ == Page::Market ? townAt(game_.head()) : -1, shown,
        page_ == Page::Growth && game_.realm.ascended && shown == game_.realm.form, race(), ghost(),
        withNori(), nullptr, withTavi());
    buttons_.clear();
    if (page_ == Page::Courses)
        courseMenu();
    else if (rush_ && (page_ == Page::Paused || page_ == Page::Finish))
        raceDialog();
    else if (page_ == Page::Play && rush_)
        raceHud();
    else if (page_ == Page::Play)
        hud();
    else if (page_ == Page::Growth)
        growth();
    else if (page_ == Page::Market)
        market();
    else if (page_ == Page::Atlas)
        atlas();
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
