#include "Adventure.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace snakecraft {
namespace {

    constexpr auto center = Align::Center;
    constexpr auto right = Align::Right;

    std::string number(int n, size_t places = 1)
    {
        auto str = std::to_string(n);
        return std::string(places > str.size() ? places - str.size() : 0, '0') + str;
    }

} // namespace

void Adventure::button(
    Command cmd, const std::string& label, SDL_Rect rect, Sprite icon, const std::string& value)
{
    bool active = focus_ == int(buttons_.size());
    buttons_.push_back({ rect, cmd });
    const Color face = active ? Gold : 0x163549;
    c_.panel(rect, face, active ? 0xf09529 : 0x52758a);
    c_.fill({ rect.x + 10, rect.y + 6, rect.w - 20, 3 }, active ? 0xfff3af : 0x305569);
    c_.fill({ rect.x + 9, rect.y + rect.h - 10, rect.w - 18, 4 }, active ? 0xf7b43b : Night);
    int mid = rect.y + rect.h / 2;
    if (icon != Sprite::Count) world_.icon(icon, rect.x + 39, mid, 34);
    auto shade = active ? Ink : Ivory;
    int offset = icon == Sprite::Count ? 25 : 71;
    c_.text(label, rect.x + offset, mid - 1, 36, shade, Align::Left,
        rect.w - offset - (value.empty() ? 48 : 155));
    if (!value.empty()) {
        c_.text(value, rect.x + rect.w - 26, mid - 1, 32, active ? Ink : Aqua, right, 138);
    } else if (active) {
        for (int k = -2; k <= 2; ++k)
            c_.fill({ rect.x + rect.w - 36 + (2 - std::abs(k)) * 4, mid + k * 4 - 2, 8, 4 }, Ink);
    }
}

void Adventure::title()
{
    int top = saved_ ? 60 : 94;
    int mid = 324;
    c_.logo(mid - 234, top, 12, true);
    double t = settings_.motion ? elapsed_ : 0;
    c_.sparkle(84, top + 23, 12 + int(5 * std::cos(3 * t)), Ivory);
    c_.sparkle(556, top + 196, 11 + int(4 * std::cos(3 * t + 1.8)), Ivory);
    c_.sparkle(516, top - 3, 6, Gold);
    int y = top + 308;
    auto item = [&](Command cmd, const char* label, Sprite icon) {
        button(cmd, label, { mid - 186, y, 372, 62 }, icon);
        y += 73;
    };
    if (saved_) item(Command::Load, "Continue", Sprite::Head);
    item(Command::New, "New Adventure", Sprite::Apple);
    item(Command::Guide, "How to Play", Sprite::Scroll);
    item(Command::Scores, "High Scores", Sprite::Trophy);
    item(Command::Settings, "Settings", Sprite::Gear);
    c_.text("W / S   Navigate        Enter   Select        Q   Quit", mid, y + 29, 25, Ivory, center, 430, 2);
}

void Adventure::control(int x, const std::string& key, const std::string& label, Color color)
{
    int w = std::max(36, int(key.size()) * 14 + 18);
    c_.box({ x, 758, w, 36 }, Line);
    c_.box({ x + 2, 760, w - 4, 30 }, Slate);
    c_.text(key, x + w / 2, 774, 24, Gold, center, w - 7);
    c_.text(label, x + w + 11, 774, 27, color);
}

void Adventure::hud()
{
    c_.fill({ 0, 0, ScreenW, ScreenH }, 0x0a1c2a);
    c_.fill({ 0, 0, ScreenW, 68 }, Night);
    c_.fill({ 0, 66, ScreenW, 2 }, Slate);
    c_.logo(26, 17, 3, false);
    for (int i = 0; i < 3; ++i) {
        world_.icon(Sprite::Heart, 322 + 40 * i, 35, 36);
        if (game_.lives() <= i) c_.fill({ 304 + 40 * i, 17, 36, 36 }, Night, 191);
    }
    if (game_.hasShield()) world_.icon(Sprite::Shield, 447, 34, 36);
    auto stat = [&](int x, Sprite icon, const char* label, const std::string& n, Color color) {
        world_.icon(icon, x, 34, 36);
        c_.text(label, x + 28, 20, 22, Mist);
        c_.text(n, x + 28, 44, 34, color, Align::Left, 120);
    };
    stat(501, Sprite::Star, "SCORE", number(game_.score(), 5), Ivory);
    stat(696, Sprite::Trophy, "BEST", number(std::max(game_.score(), scores_.bestScore()), 5), Gold);
    stat(890, Sprite::Head, "LENGTH", number(int(game_.snakeLength())), Lime);
    stat(1060, Sprite::Apple, "COMBO", "x" + number(game_.combo()), Coral);

    auto action = [&](Command cmd, SDL_Rect rect) {
        bool over = hover_ == static_cast<int>(buttons_.size());
        buttons_.push_back({ rect, cmd });
        return over;
    };
    for (int k = 0; k < 2; ++k) {
        int x = 1319 + 64 * k;
        SDL_Rect r { x - 24, 10, 48, 48 };
        bool bright = action(k == 0 ? Command::Music : Command::Pause, r);
        c_.box(r, bright ? Line : Slate, 5);
        world_.icon(k == 0 ? Sprite::Note : Sprite::Pause, x, 34, 28);
        if (!k && (!settings_.music || !audio_.available())) {
            for (int j = -12; j <= 12; j += 3)
                c_.fill({ x + j - 2, 34 - j - 2, 4, 4 }, Coral);
        }
    }

    double fraction = settings_.motion && !ready_ ? std::min(1., beat_ / interval() * 1.3) : 1.;
    world_.draw(game_, clock_, fraction);

    // Current objective and reward
    constexpr int left = 1200, mid = 1311;
    c_.panel({ left, 74, 222, 174 });
    world_.icon(Sprite::Scroll, left + 35, 104, 30);
    c_.text("VALLEY " + number(game_.valley()), left + 59, 104, 27, Gold, Align::Left, 94);
    for (int k = 0; k < 3; ++k) {
        int x = left + 161 + 16 * k;
        c_.box({ x - 5, 99, 11, 11 }, k < game_.questsCompleted() % 3 ? Gold : Line, 2);
        if (k == game_.questsCompleted() % 3) c_.fill({ x - 2, 102, 5, 5 }, Ivory);
    }
    c_.text(game_.questTitle(), mid, 142, 34, Ivory, center, 192);
    c_.box({ left + 19, 168, 125, 16 }, Ink, 3);
    int progress = game_.questProgress() * 119 / game_.questTarget();
    if (progress > 0) c_.box({ left + 22, 171, progress, 10 }, Lime, 2);
    c_.text(number(game_.questProgress()) + " / " + number(game_.questTarget()), left + 202, 175, 25, Lime,
        right, 55);
    c_.text("+50 pts", mid - 39, 214, 26, Gold, center);
    c_.text("+1", mid + 32, 214, 26, Ivory, center);
    world_.icon(Sprite::Heart, mid + 59, 215, 24);

    c_.panel({ left, 260, 222, 346 });
    c_.text("INVENTORY", mid, 291, 29, Mist, center);
    constexpr std::array names { "Dirt", "Stone", "Wood", "Sand", "Ore" };
    constexpr std::array tiles { Tile::Dirt, Tile::Stone, Tile::Wood, Tile::Sand, Tile::Ore };
    constexpr std::array commands { Command::Dirt, Command::Stone, Command::Wood, Command::Sand };
    for (unsigned i = 0; i < tiles.size(); ++i) {
        int y = 340 + 55 * i;
        Tile tile = tiles[i];
        bool selected = tile == game_.selectedBlock();
        SDL_Rect r { left + 14, y - 25, 194, 50 };
        bool over = i < commands.size() && action(commands[i], r);
        if (selected) {
            c_.box(r, Gold);
            c_.box(inset(r, 3), 0x3e3b32);
        } else if (over)
            c_.box(r, Slate);
        world_.icon(blockIcon(tile), left + 42, y, 36);
        c_.text(names[i], left + 71, y, 29, selected ? Gold : Ivory);
        c_.text(number(game_.inventory().count(tile)), left + 190, y, 29, tile == Tile::Ore ? Aqua : Mist,
            right, 54);
    }
    bool shield = game_.hasShield();
    bool canCraft = !shield && game_.inventory().ore > 0;
    SDL_Rect craft { left, 618, 222, 124 };
    bool over = action(Command::Craft, craft);
    c_.panel(craft, over ? Slate : Night, canCraft || shield ? Aqua : Line);
    world_.icon(Sprite::Shield, mid, 652, 42);
    c_.text(shield ? "Shield active" : "C   Craft shield", mid, 693, 28, shield || canCraft ? Aqua : Ivory,
        center);
    c_.text(shield ? "One hit protected" : "Costs 1 ore", mid, 719, 23, Mist, center);

    control(27, "WASD", "Move");
    control(221, "SPACE", mining_ ? "Mining" : "Mine", mining_ ? Lime : Ivory);
    control(424, "E", "Build");
    control(571, "TAB", "Block");
    control(753, "U", "Undo");
    control(900, "T", game_.wrapWorld() ? "Wrap on" : "Wrap off", game_.wrapWorld() ? Aqua : Ivory);
    control(1082, "F5", "Save");
    control(1245, "ESC", "Pause");

    if (ready_ && screen_ == Screen::Play) {
        int y = game_.snakeHead().y * 3 < game_.height() * 2 ? 542 : 205;
        int width = prompt_.size() > 35 ? 628 : 390;
        SDL_Rect panel { 604 - width / 2, y - 47, width, 94 };
        c_.panel(panel, Night, Gold);
        c_.text(prompt_, 604, y - 16, 33, Gold, center, width - 44);
        c_.text("Enter or a direction to start", 604, y + 16, 26, Ivory, center);
        buttons_.push_back({ panel, Command::Resume });
    }
}

void Adventure::guide()
{
    c_.panel({ 300, 50, 840, 704 });
    c_.text("How to Play", 720, 107, 62, Gold, center);
    c_.text("Finish three quests to enter a new valley with your loot.", 720, 157, 30, Ivory, center);
    auto line = [&](int i, Sprite icon, const char* key, const char* help) {
        int y = 222 + i * 62;
        world_.icon(icon, 355, y, 40);
        c_.text(key, 397, y, 28, Gold);
        c_.text(help, 590, y, 28, Ivory, Align::Left, 507);
    };
    line(0, Sprite::Head, "WASD / arrows", "Steer clear of your tail, terrain and the edges.");
    line(1, Sprite::Apple, "Eat apples", "Chain bites for a combo. Gold gives 25 points.");
    line(2, Sprite::Stone, "Hold Space", "Mine through blocks in your path.");
    line(3, Sprite::Poison, "Space", "Clear purple apples or lose length and combo.");
    line(4, Sprite::Shield, "C", "Spend one ore to survive a hit.");
    line(5, Sprite::Dirt, "Tab  /  E", "Select a block, then place it ahead. Turn away!");
    line(6, Sprite::Scroll, "Quest reward", "Earn 50 points and recover one missing heart.");
    c_.fill({ 350, 633, 740, 2 }, Line);
    c_.text("U   Undo      T   Wrap      F5   Save      F9   Load      R   Retry      Esc   Pause", 720, 658,
        25, Mist, center);
    button(Command::Back, "Back", { 625, 686, 190, 52 });
}

void Adventure::scoreboard()
{
    c_.panel({ 350, 75, 740, 650 });
    world_.icon(Sprite::Trophy, 720, 137, 65);
    c_.text("High Scores", 720, 208, 60, Gold, center);
    if (scores_.entries().empty()) {
        c_.text("Finish an adventure to record your first score.", 720, 426, 32, Ivory, center);
    } else {
        c_.text("RANK", 405, 282, 25, Mist);
        c_.text("SCORE", 530, 282, 25, Mist);
        c_.text("LENGTH", 710, 282, 25, Mist);
        c_.text("MINED", 865, 282, 25, Mist);
        c_.text("BUILT", 984, 282, 25, Mist);
        int i = 0;
        for (const auto& s : scores_.entries()) {
            int y = 337 + 59 * i;
            c_.fill({ 402, y - 30, 635, 2 }, Line);
            c_.text("#" + number(i + 1), 410, y, 34, Gold);
            c_.text(number(s.score), 530, y, 34, i == 0 ? Gold : Ivory);
            c_.text(number(s.length), 710, y, 34, Lime);
            c_.text(number(s.mined), 865, y, 34, Ivory);
            c_.text(number(s.built), 984, y, 34, Ivory);
            if (++i >= 5) break;
        }
    }
    button(Command::Back, "Back", { 625, 632, 190, 60 });
}

void Adventure::options()
{
    c_.panel({ 414, 72, 612, 663 });
    c_.text("Settings", 720, 134, 62, Gold, center);
    constexpr std::array speeds { "Relaxed", "Classic", "Turbo" };
    auto option = [&](Command cmd, int i, const char* name, const char* value) {
        button(cmd, name, { 484, 194 + 80 * i, 472, 62 }, Sprite::Count, value);
    };
    option(Command::Speed, 0, "Game speed", speeds[settings_.speed]);
    option(Command::Music, 1, "Music", !audio_.available() ? "No audio" : settings_.music ? "On" : "Off");
    option(Command::Effects, 2, "Sound effects",
        !audio_.available()     ? "No audio"
            : settings_.effects ? "On"
                                : "Off");
    option(Command::Motion, 3, "Motion", settings_.motion ? "Full" : "Reduced");
    option(Command::Fullscreen, 4, "Fullscreen", fullscreen() ? "On" : "Off");
    c_.text("M   Music         F   Fullscreen         Enter   Change", 720, 613, 25, Mist, center);
    button(Command::Back, "Back", { 625, 651, 190, 58 });
}

void Adventure::overlay()
{
    c_.fill({ 0, 0, ScreenW, ScreenH }, 0x030c19, 176);
    if (screen_ == Screen::Settings) return options();
    if (screen_ == Screen::Scores) return scoreboard();
    if (screen_ == Screen::Guide) return guide();
    bool over = screen_ == Screen::Over;
    c_.panel({ 421, 67, 598, 674 });
    c_.text(
        over ? (game_.lives() > 0 ? "World Cleared!" : "Run Over") : "Paused", 720, 133, 72, Gold, center);
    c_.text("Score  " + number(game_.score()) + "       Best combo  x" + number(game_.bestCombo())
            + "       Quests  " + number(game_.questsCompleted()),
        720, 200, 30, Ivory, center, 546);
    int y = 243;
    auto item = [&](Command cmd, const char* label, Sprite sprite) {
        button(cmd, label, { 528, y, 384, 60 }, sprite);
        y += 72;
    };
    if (over) {
        c_.text(game_.message(), 720, 260, 28, Coral, center, 530);
        if (game_.score() > scores_.bestScore()) c_.text("New high score!", 720, 309, 36, Lime, center);
        y = 363;
        item(Command::Restart, "Try Again", Sprite::Apple);
        item(Command::Undo, "Undo Last Move", Sprite::Head);
        item(Command::New, "New World", Sprite::Wood);
    } else {
        item(Command::Resume, "Resume", Sprite::Head);
        item(Command::Save, "Save Adventure", Sprite::Scroll);
        item(Command::Guide, "How to Play", Sprite::Apple);
        item(Command::Settings, "Settings", Sprite::Gear);
        item(Command::Restart, "Restart", Sprite::Star);
    }
    item(Command::Title, "Main Menu", Sprite::Wood);
    if (!over) c_.text("F9   Load save         Q   Quit", 720, 697, 26, Mist, center);
}

void Adventure::render()
{
    buttons_.clear();
    if (screen_ == Screen::Title || screen_ == Screen::Scores
        || ((screen_ == Screen::Settings || screen_ == Screen::Guide) && parent_ == Screen::Title)) {
        c_.backdrop(settings_.motion ? elapsed_ : 0);
        if (screen_ == Screen::Title) title();
    } else
        hud();
    if (screen_ != Screen::Play && screen_ != Screen::Title) {
        buttons_.clear();
        overlay();
    }
    if (!notice_.empty() && noticeUntil_ > elapsed_) {
        int y = screen_ == Screen::Play ? (game_.snakeHead().y <= 3 ? 680 : 135) : 774;
        int w = std::clamp(int(notice_.size()) * 13 + 62, 260, 700);
        int x = screen_ == Screen::Play ? 604 : 720;
        c_.panel({ x - w / 2, y - 26, w, 52 }, Night, Gold);
        c_.text(notice_, x, y, 28, Gold, center, w - 34);
    }
}

} // namespace snakecraft
