#include "Evolution.hpp"
#include "Expedition.hpp"
#include "Progress.hpp"
#include <bit>

namespace snakecraft::wild {
namespace {
using enum Align;
using std::to_string;
constexpr Color Blue = 0x172e4a, Rim = 0x587597;
constexpr Color Markers[] = { 0x67ffbd, 0xff91b1, 0x7adfff, Gold, Coral };
constexpr const char* Stats[] = { "Scales", "Lungs", "Pulse" };
constexpr const char* Boons[] = { "Take 12% less damage", "Use 16% less stamina", "Add 1.2 m of reach" };
constexpr Sprite Badges[] = { Sprite::Shield, Sprite::Body, Sprite::Star };
const char* location(int i)
{
    if (i < 3) return Towns[i].name;
    return i == 3 ? "Fallen stars" : "King Cobra";
}
const Enemy* king(const Realm& realm)
{
    for (const auto& e : realm.enemies)
        if (e.kind == EnemyKind::King) return &e;
    return nullptr;
}
constexpr int AtlasX = 432, AtlasY = 389;
constexpr float AtlasScale = 7.48f;
SDL_Point atlasPoint(Vec3 p)
{
    return { AtlasX + int(AtlasScale * p.x), AtlasY + int(AtlasScale * p.z) };
}
float distanceXZ(Vec3 a, Vec3 b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}
}

void Expedition::kingdomAction(Action a)
{
    const auto& r = game_.realm;
    bool ok = false;
    if (a >= Action::Capital && a <= Action::King) {
        int index = int(a) - int(Action::Capital);
        if (index == 4 && !king(r)) {
            notify(r.kingDefeated ? "The crown is yours!" : "Visit all 3 settlements first");
        } else if (index == 3 && game_.hasCompanion())
            notify("Nova is already with you");
        else {
            target_ = index;
            menu(Page::Play);
            sound_->play(Cue::Select);
            return;
        }
    } else if (a >= Action::Scales && a <= Action::Range) {
        int i = int(a) - int(Action::Scales);
        auto stat = Upgrade(i);
        ok = game_.upgrade(stat);
        if (ok)
            notify(std::string(Stats[i]) + " upgraded to rank " + to_string(r.rank(stat)));
        else
            notify(r.rank(stat) >= MaxRank ? "Already at maximum rank"
                                           : "Earn more coins from fruit or enemies");
    } else if (a >= Action::Ember && a <= Action::Tempest) {
        auto form = Form(int(a) - int(Action::Ember) + 1);
        if (game_.evolve(form)) {
            notify(std::string(r.ascended ? "Ascended!   " : "Evolved!   ") + lineage(form).name);
            sound_->play(Cue::Evolve);
            if (motion_) island_.effect(Event::Star, { 1.5f, 2.8f, 11.6f }, time_);
            return;
        }
        if (r.form == Form::Hatchling)
            notify("Reach 60 XP to evolve");
        else if (r.form != form)
            notify("Choose a new form on your next run");
        else if (r.ascended)
            notify("Already ascended");
        else
            notify("Ascend with 175 XP and all 3 towns");
    } else {
        int i = int(a) - int(Action::Claim);
        int town = townAt(game_.head());
        if (town < 0) return;
        ok = game_.service(i);
        if (ok) {
            if (i == 0)
                notify("Quest complete!   +12 coins   +25 XP");
            else
                notify(i == 1 ? "Food restored" : i == 2 ? "Health restored" : "Trade complete");
        } else if (i == 0)
            notify(r.quests & (1u << town) ? "Quest already complete" : Jobs[town].request);
        else if (i == 1 && game_.hunger >= 100)
            notify("You're full");
        else if (i == 2 && game_.health >= 100)
            notify("Health is full");
        else
            notify(i == 3 && town == 0 ? "Bring 2 wood to sell" : "Not enough coins");
    }
    sound_->play(ok ? Cue::Coins : Cue::Error);
}

void Expedition::coin(int x, int y)
{
    c_.box({ x - 13, y - 13, 26, 26 }, 0x5c301c, 6);
    c_.box({ x - 11, y - 11, 22, 22 }, Gold, 5);
    c_.box({ x - 8, y - 8, 16, 16 }, 0xea9224, 4);
    c_.fill({ x - 2, y - 6, 4, 12 }, 0xffed86);
    c_.fill({ x - 6, y - 9, 9, 3 }, Ivory);
}

void Expedition::growth()
{
    auto& stats = game_.realm;
    backdrop();
    c_.panel({ 32, 36, 532, 701 }, 0x0b1b32, Rim);
    c_.text("Upgrades", 61, 89, 51, Gold);
    coin(351, 88);
    c_.text(to_string(stats.coins), 372, 88, 32, Gold, Left, 60);
    c_.text(to_string(stats.xp) + " XP", 534, 88, 27, Aqua, Right, 92);
    auto row = [&](int y, Action action, const char* title, Color color, const char* sub, std::string cost,
                   Sprite sprite) {
        bool on = int(buttons_.size()) == focus_;
        SDL_Rect area { 59, y, 478, 68 };
        c_.panel(area, on ? 0x254659 : Blue, on ? Gold : 0x2c4e6f);
        c_.box({ area.x + 7, y + 9, 5, 50 }, color, 2);
        icons_.icon(sprite, area.x + 41, y + 34, 32);
        c_.text(title, 127, y + 22, 31, color);
        c_.text(sub, 127, y + 48, 22, Ivory, Left, 385);
        c_.text(cost, 515, y + 23, 25, on ? Gold : Mist, Right, 181);
        buttons_.push_back({ area, action });
    };
    for (int i = 0; i < 3; ++i) {
        int rank = stats.ranks[i];
        row(130 + i * 78, Action(int(Action::Scales) + i), Stats[i], Aqua, Boons[i],
            rank == MaxRank ? "Max rank" : to_string(stats.price(Upgrade(i))) + " coins", Badges[i]);
        for (int n = 0; n < MaxRank; ++n)
            c_.box({ 234 + n * 19, 148 + i * 78, 14, 9 }, n < rank ? Lime : 0x476681, 2);
    }
    c_.text("Evolution", 61, 402, 41, Gold);
    bool first = stats.form == Form::Hatchling;
    c_.text(first            ? "Choose one at 60 XP"
            : stats.ascended ? "Ascended"
                             : "Ascend at 175 XP",
        531, 404, 25, Ivory, Right);
    for (int i = 1; i <= 3; ++i) {
        auto& family = Forms[i];
        bool chosen = stats.form == Form(i);
        auto status = first    ? (canEvolve(stats) ? "Evolve" : "Preview")
            : !chosen          ? "Other path"
            : canAscend(stats) ? "Ascend"
            : stats.ascended   ? "Ascended"
                               : "Your form";
        row(438 + (i - 1) * 78, Action(int(Action::Ember) + i - 1), family.name,
            i == 1       ? Coral
                : i == 2 ? Aqua
                         : 0xc7a3ff,
            family.benefit, status,
            i == 1       ? Sprite::Apple
                : i == 2 ? Sprite::Ore
                         : Sprite::Star);
    }
    bool on = focus_ == 6;
    c_.text("Back to island", 298, 702, 30, on ? Gold : Ivory, Center);
    buttons_.push_back({ { 66, 674, 461, 53 }, Action::Resume });
    glass({ 672, 642, 670, 90 });
    std::string line = first ? "Your evolution lasts for this run."
        : stats.ascended     ? "Ascended    +1 power   +1.4 m range"
                             : "Visit all 3 towns and reach 175 XP to ascend.";
    c_.text(line, 1007, 668, 29, Gold, Center);
    c_.text("Pulse power   " + to_string(stats.power()) + "     Towns   "
            + to_string(std::popcount(stats.visited)) + "/3     Foes beaten   " + to_string(stats.victories),
        1007, 704, 26, Ivory, Center);
}

void Expedition::market()
{
    int index = townAt(game_.head());
    if (index < 0) return;
    auto& town = Towns[index];
    auto& job = Jobs[index];
    const auto& r = game_.realm;
    bool done = (r.quests & (1u << index)) != 0;
    bool ready = supplies(game_, index) >= job.goal;
    auto tint = Markers[index];
    c_.panel({ 41, 39, 555, 686 }, 0x0d2039, tint);
    castle(100, 108, index, 4);
    c_.text(town.name, 146, 99, 54, tint);
    coin(460, 99);
    c_.text(to_string(r.coins), 482, 99, 34, Gold, Left, 84);
    c_.text("HP   " + to_string(int(game_.health)) + "     Food   " + to_string(int(game_.hunger))
            + "     Wood   " + to_string(game_.wood) + "     Ore   " + to_string(game_.ore),
        317, 164, 26, Ivory, Center, 490);
    c_.panel({ 67, 202, 503, 127 }, Blue, 0x405e7e);
    c_.text(job.title, 94, 237, 35, Gold);
    c_.text(
        done ? "Done" : to_string(std::min(supplies(game_, index), job.goal)) + " / " + to_string(job.goal),
        542, 237, 28, done || ready ? Lime : Ivory, Right);
    c_.text(done ? "You helped our town. Thank you!" : job.request, 94, 271, 25, Ivory);
    c_.text("Reward    12 coins  +  25 XP", 94, 300, 24, tint);
    auto item = [&](Action a, const char* name, Sprite icon, const std::string& price = "") {
        int i = int(buttons_.size());
        button(a, { 72, 354 + i * 70, 494, 56 }, name, icon, price);
    };
    item(Action::Claim,
        done        ? "Quest complete"
            : ready ? "Complete quest"
                    : "Quest in progress",
        Sprite::Scroll);
    item(Action::Meal, "Feast    +45 food", Sprite::Golden, "3 coins");
    item(Action::Heal, "Heal    +50 HP", Sprite::Heart, "5 coins");
    item(Action::Trade, job.trade, index == 2 ? Sprite::Ore : Sprite::Wood);
    item(Action::Resume, "Leave market", Sprite::Head);
    glass({ 743, 638, 538, 88 });
    c_.text(town.host, 1012, 663, 36, tint, Center);
    c_.text(canEvolve(r) ? "Press U to choose your evolution!"
                         : "U   Upgrades          Tab   Map          Esc   Leave",
        1012, 701, 25, Ivory, Center);
}

void Expedition::fieldGuide()
{
    c_.text("The Three Kingdoms", 720, 111, 53, Gold, Center);
    c_.text("Visit all three settlements to challenge the King Cobra.", 720, 164, 28, Ivory, Center);
    auto row = [&](int n, const char* key, const char* text, Color color = Gold) {
        c_.text(key, 344, 229 + n * 51, 29, color);
        c_.text(text, 552, 229 + n * 51, 28, Ivory, Left, 555);
    };
    row(0, "K   Pulse", "Hit nearby enemies when your pulse is ready.");
    row(1, "Dodge", "Jump when beetles charge. Keep vipers back.", Coral);
    row(2, "Tab   Map", "Select a town, the stars or the boss to track.");
    row(3, "T   Market", "Trade with a keeper in town. Enemies stay out.");
    row(4, "Earn coins", "Eat fruit, help towns and beat enemies.", Lime);
    row(5, "U   Upgrades", "Buy stronger scales, lungs and pulse range.");
    row(6, "60 XP", "Choose Ember, Glacier or Tempest for this run.", Aqua);
    row(7, "175 XP", "Visit all three towns to ascend. Press U.", Aqua);
    row(8, "Boss reward", "Win the Royal Cobra outfit for future runs.", 0xd2aeff);
    button(Action::Back, { 423, 681, 172, 55 }, "Back");
    button(Action::Help, { 619, 681, 408, 55 }, "Survival guide   >");
}

void Expedition::castle(int x, int y, int town, int u)
{
    auto block = [&](int dx, int dy, int w, int h, Color c) {
        c_.fill({ x + dx * u, y + dy * u, w * u, h * u }, c);
    };
    block(-8, -4, 16, 11, Ink);
    block(-4, -8, 8, 11, Ink);
    auto color = Markers[town];
    block(-7, -3, 14, 9, color);
    block(-3, -7, 6, 7, color);
    for (int sign : { -1, 1 }) {
        block(sign * 5 - 2, -5, 4, 3, color);
        block(sign * 5, -2, 1, 4, Ink);
    }
    block(-1, -5, 2, 3, Ink);
    block(-2, 2, 4, 5, Ink);
    block(-1, 1, 2, 1, Ink);
    block(-7, 5, 5, 1, 0xffe0a2);
    block(2, 5, 5, 1, 0xffe0a2);
}

void Expedition::mapPins(int x, int y, float scale, float yaw, bool large)
{
    auto coords = [&](Vec3 p) {
        return SDL_Point { x + int(dot(p, right(yaw)) * scale), y - int(dot(p, forward(yaw)) * scale) };
    };
    for (int i = 0; i < 3; ++i) {
        auto [a, b] = coords(Towns[i].at());
        castle(a, b, i, large ? 3 : 1);
        if (large) {
            auto head = atlasPoint(game_.head());
            bool below = std::abs(head.x - a) < 85 && head.y > b && head.y < b + 80;
            c_.text(Towns[i].name, a, b + (below ? -39 : 39), 27, Ivory, Center, 165, 3);
        }
    }
    for (const auto& e : game_.realm.enemies) {
        auto [a, b] = coords(e.pos);
        int s = (large ? 6 : 3) + (e.kind == EnemyKind::King ? 4 : 0);
        if (e.kind == EnemyKind::King) {
            c_.glow(a, b, large ? 40 : 17, 0xff180f, 183);
            icons_.icon(Sprite::Trophy, a, b - (large ? 14 : 8), large ? 24 : 15);
        }
        c_.circle(a, b, s + 2, Ink);
        c_.circle(a, b, s, e.kind == EnemyKind::Viper ? 0xff66c4 : 0xff452c);
    }
}

void Expedition::compass(int x, int y, Vec3 target, Color color)
{
    auto delta = target - game_.head();
    delta.y = 0;
    auto v = normalized(delta);
    float dx = dot(v, right(viewYaw())), dy = -dot(v, forward(viewYaw()));
    c_.box({ x - 24, y - 24, 49, 48 }, 0x24405a, 12);
    for (int k = -5; k <= 5; ++k)
        c_.fill({ x - 2 + int(dx * (14 - std::abs(k) * 2) + k * dy * 2),
                    y - 2 + int(dy * (14 - std::abs(k) * 2) - k * dx * 2), 4, 4 },
            color);
    for (int k = -10; k < 12; ++k)
        c_.fill({ x - 2 + int(dx * k), y - 2 + int(dy * k), 4, 4 }, color);
}

void Expedition::kingdomHud()
{
    const auto& r = game_.realm;
    const auto& form = lineage(r.form);
    int town = townAt(game_.head());
    int goal = r.form == Form::Hatchling ? EvolveXP : AscendXP;
    bool evolve = canEvolve(r) || canAscend(r);
    glass({ 26, 215, 288, 92 });
    coin(53, 241);
    c_.text(to_string(r.coins), 74, 241, 26, Gold, Left, 51);
    c_.text(r.ascended ? "Ascended" : to_string(r.xp) + " / " + to_string(goal) + " XP", 294, 241, 24, Aqua,
        Right, 158);
    c_.box({ 42, 258, 254, 5 }, Ink, 1);
    c_.fill({ 42, 258, int(clamp01(float(r.xp) / goal) * 254), 5 }, evolve ? Gold : form.light);
    hotkey(42, 283, "U", evolve ? (canEvolve(r) ? "Evolve!" : "Ascend!") : "Upgrades");
    c_.text(form.name, 294, 283, 23, form.light, Right, 100);
    buttons_.push_back({ { 26, 215, 288, 92 }, Action::Growth });

    // The route can be changed on the full map. The market prompt takes
    // priority while the snake is in town, without discarding a chosen pin.
    glass({ 1176, 232, 236, 104 });
    auto* boss = king(r);
    bool here = town >= 0;
    if (here) {
        castle(1206, 264, town, 1);
        c_.text(Towns[town].name, 1232, 252, 27, Markers[town]);
        c_.text("Safe in town", 1232, 277, 23, Ivory);
        hotkey(1191, 311, "T", "Market");
        buttons_.push_back({ { 1176, 232, 126, 104 }, Action::Market });
    } else {
        int index = target_;
        if (index == 4 && !boss) index = 3;
        Vec3 dest;
        bool nova = index == 3 && game_.hasCompanion();
        if (index < 3)
            dest = Towns[index].at();
        else if (index == 4)
            dest = boss->pos;
        else {
            float best = 100;
            for (int i = 0; i < 3; ++i) {
                float distance = distanceXZ(game_.head(), game_.stars[i]);
                if (!(game_.starMask & (1u << i)) && distance < best) {
                    best = distance;
                    dest = game_.stars[i];
                }
            }
        }
        c_.text(nova ? "Nova" : location(index), 1192, 254, 26, Markers[index], Left, 147);
        std::string detail =
            nova ? "Apple magnet" : to_string(int(std::ceil(distanceXZ(dest, game_.head())))) + " m";
        if (index == 3 && !nova) detail += "    " + to_string(game_.starCount()) + "/3";
        c_.text(detail, 1192, 279, 22, Ivory);
        if (nova)
            icons_.icon(Sprite::Star, 1373, 264, 34);
        else
            compass(1373, 264, dest, Markers[index]);
        c_.text(to_string(std::popcount(r.visited)) + "/3 towns", 1191, 312, 23, Mist);
    }
    hotkey(1303, 311, "TAB", "Map");
    buttons_.push_back({ { 1303, 293, 108, 43 }, Action::Atlas });
    if (boss && distanceXZ(boss->pos, game_.head()) < 18) {
        int y = game_.protectedByFire() ? 158 : 112;
        glass({ 530, y, 380, 56 });
        c_.text("King Cobra", 720, y + 18, 25, Gold, Center);
        c_.box({ 551, y + 36, 338, 10 }, Ink, 2);
        c_.box({ 553, y + 38, 334 * boss->hp / enemyHealth(EnemyKind::King), 6 }, Coral, 2);
    }
    for (auto& e : r.enemies) {
        if (e.kind == EnemyKind::King || distanceXZ(e.pos, game_.head()) > 11) continue;
        auto tag = island_.project(e.pos + Up * (e.kind == EnemyKind::Beetle ? 1.8f : 2.58f));
        if (tag.z <= 0 || tag.x < 36 || tag.x > 1404 || tag.y < 120 || tag.y > 720) continue;
        int x = int(tag.x) - 26, y = int(tag.y);
        c_.box({ x - 2, y - 2, 56, 10 }, Ink, 2);
        c_.fill({ x, y, 52 * e.hp / enemyHealth(e.kind), 6 }, e.stun > 0 ? Gold : Coral);
    }
}

// Map pins share focus and actions with their corresponding destination rows.
int Expedition::atlasHit(SDL_Point at) const
{
    auto near = [&](Vec3 p, int radius) {
        auto [x, y] = atlasPoint(p);
        return std::hypot(at.x - x, at.y - y) <= radius;
    };
    if (auto boss = king(game_.realm); boss && near(boss->pos, 22)) return 4;
    for (int i = 0; i < 3; ++i) {
        if (near(Towns[i].at(), int(TownRadius * AtlasScale))) return i;
        if (!(game_.starMask & (1u << i)) && near(game_.stars[i], 22)) return 3;
    }
    return -1;
}

void Expedition::atlas()
{
    const auto& r = game_.realm;
    c_.fill({ 0, 0, ScreenW, ScreenH }, Ink, 159);
    c_.panel({ 78, 43, 1284, 690 }, 0x0c1e34, 0x427593);
    constexpr int x = AtlasX, y = AtlasY;
    auto tile = [&](Vec3 p, Color color, int width) {
        auto [a, b] = atlasPoint(p);
        c_.circle(a, b, width, color);
    };
    // Draw a north-up chart directly from the simulation's world coordinates.
    for (int j = -300; j <= 300; ++j) {
        int w = int(std::sqrt(90000 - j * j));
        c_.fill({ x - w, y + j, 2 * w + 1, 1 }, 0x205275);
        if (std::abs(j) > 284) continue;
        int land = int(std::sqrt(284 * 284 - j * j));
        c_.fill({ x - land, y + j, 2 * land + 1, 1 }, 0xd5bc83);
        if (std::abs(j) > 271) continue;
        int grass = int(std::sqrt(271 * 271 - j * j));
        int left = std::clamp(int(-105 - 24 * std::cos(j * .026f)), -grass, grass);
        int right = std::clamp(int(115 - 22 * std::sin(j * .033f)), -grass, grass);
        c_.fill({ x - grass, y + j, grass + left, 1 }, 0x864965);
        c_.fill({ x + left, y + j, right - left, 1 }, 0x2e6954);
        c_.fill({ x + right, y + j, grass - right + 1, 1 }, 0x456c89);
    }
    c_.text("N", x, 72, 25, Ivory, Center);
    for (int i = 0; i < 3; ++i) {
        auto center = Towns[i].at();
        for (int j = 0; j < 50; ++j)
            tile(center * (j / 50.f), 0xc69972, 3);
    }
    for (int i = 0; i < 3; ++i) {
        auto center = Towns[i].at();
        int safeRadius = int(TownRadius * AtlasScale);
        tile(center, target_ == i ? Gold : Markers[i], safeRadius);
        tile(center, 0x132c45, safeRadius - (target_ == i ? 5 : 2));
    }
    for (auto& n : game_.nodes) {
        auto color = n.kind == Kind::Apple ? Coral
            : n.kind == Kind::Golden       ? Gold
            : n.kind == Kind::Ore          ? Aqua
            : n.kind == Kind::Tree         ? 0x174735
                                           : 0x475567;
        tile(n.pos, color, n.kind == Kind::Tree ? 6 : 4);
    }
    for (auto& f : game_.fires)
        tile(f.pos, Gold, 9);
    for (auto& w : game_.wolves) {
        tile(w.pos, Ink, 9);
        tile(w.pos, 0xff2b40, 7);
    }
    for (int i = 0; i < 3; ++i) {
        auto [a, b] = atlasPoint(game_.stars[i]);
        if (!(game_.starMask & (1u << i))) icons_.icon(Sprite::Star, a, b, 30);
    }
    mapPins(x, y, AtlasScale, 0, true);
    for (auto p : game_.body)
        tile(p, Lime, 4);
    tile(game_.head(), Ink, 15);
    tile(game_.head(), Ivory, 11);
    auto nose = game_.head() + forward(game_.yaw) * 2.2f;
    tile(nose, Ink, 8);
    tile(nose, Lime, 6);
    c_.text("Kingdom map", 802, 107, 56, Gold);
    const char* hint = r.kingDefeated ? "King Cobra defeated. Royal Cobra unlocked!"
        : king(r)                     ? "Track the King Cobra. Dodge and pulse with K."
                                      : "Visit all 3 towns to summon the King Cobra.";
    c_.text(hint, 805, 161, 25, Ivory, Left, 494);
    for (int i = 0; i < 5; ++i) {
        std::string detail;
        if (i < 3) {
            detail = r.quests & (1u << i) ? "Quest complete" : Jobs[i].title;
            if (!(r.visited & (1u << i))) detail = "Unvisited    /    " + detail;
        } else if (i == 3)
            detail = game_.hasCompanion() ? "Nova hatched" : to_string(game_.starCount()) + " of 3 found";
        else
            detail = r.kingDefeated ? "Defeated"
                : king(r)           ? "Hunting on the island"
                                    : to_string(std::popcount(r.visited)) + " / 3 towns visited";
        SDL_Rect area { 801, 197 + 80 * i, 497, 70 };
        bool on = focus_ == i;
        c_.panel(area, on ? 0x30475e : Blue, on ? Gold : 0x355068);
        int cy = area.y + 35;
        if (i < 3)
            castle(841, cy, i, 2);
        else
            icons_.icon(i == 3 ? Sprite::Star : Sprite::Trophy, 841, cy, 34);
        c_.text(location(i), 878, cy - 12, 30, Markers[i]);
        c_.text(detail, 878, cy + 14, 22, Ivory, Left, 395);
        if (i == target_) c_.text("Tracking", 1276, cy - 11, 22, Gold, Right);
        buttons_.push_back({ area, Action(int(Action::Capital) + i) });
    }
    c_.text("Enter   Track       Tab   Close       U   Upgrades", 1048, 640, 25, Mist, Center);
    auto legend = [&](int x, Color color, const char* label) {
        c_.circle(x, 684, 11, Ink);
        c_.circle(x, 684, 8, color);
        c_.text(label, x + 19, 684, 23, Ivory);
    };
    legend(849, Ivory, "You");
    legend(945, 0xff452c, "Beetles / Wolves");
    legend(1163, 0xff66c4, "Vipers");
}

} // namespace snakecraft::wild
