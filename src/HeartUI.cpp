#include "Expedition.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
using std::to_string;
constexpr const char* WeatherNames[] { "Clear", "Rain", "Heat", "Frost", "Storm" };
std::string two(int n)
{
    return (n < 10 ? "0" : "") + to_string(n);
}
std::string metres(float d)
{
    if (d < 1000) return to_string(int(d)) + " m";
    return to_string(int(d) / 1000) + "." + to_string(int(d) / 100 % 10) + " km";
}
}
void Expedition::heartTitle()
{
    float t = motion_ ? time_ : 0;
    island_.heartCover(t, wearing_);
    backdrop();
    int cx = 309, y = 40 + int(3 * std::sin(t * 1.4f));
    c_.glow(cx, 152, 324, 0x29e2a3, 63);
    c_.logo(cx - 214, y, 11, true, true);
    crest(cx, y - 5, Gold);
    for (int sign : { -1, 1 }) {
        c_.line(cx + sign * 138, y + 272, cx + sign * 218, y + 272, Lime);
        c_.sparkle(cx + sign * 148, y + 272, 8, Gold);
        c_.sparkle(cx + sign * 216, y + 272, 4, Lime);
    }
    c_.text("W I L D H E A R T", cx, y + 271, 45, Gold, Center, 263, 3);
    button(Action::HeartSolo, { 63, 366, 492, 75 }, heartSaved_ ? "Continue survival" : "Survival",
        Sprite::Head, "Solo");
    button(Action::HeartDuo, { 63, 453, 492, 63 }, "Survive together", Sprite::Shield, "Split screen");
    button(Action::HeartJourney, { 63, 530, 492, 57 }, "Evercoil adventures", Sprite::Star, "E");
    button(Action::Wardrobe, { 63, 601, 240, 52 }, "Wardrobe", Sprite::Wood);
    button(Action::Options, { 315, 601, 240, 52 }, "Settings", Sprite::Gear);
    button(Action::RangeLegacy, { 63, 667, 492, 54 }, "Earlier adventures", Sprite::Scroll, "L");
    c_.text("Arrows    Browse       Enter    Select       Q    Quit", cx, 761, 25, Ivory, Center, 480, 2);
    glass({ 714, 674, 670, 96 }, 221);
    auto& g = heart_;
    icons_.icon(heartSaved_ ? Sprite::Trophy : Sprite::Apple, 769, 722, 56);
    std::string h = heartSaved_
        ? "Day " + to_string(g.day()) + "    /    " + FrontierNames[frontierBiome(g.snakes[0].p)]
        : "The first night";
    std::string label = heartSaved_ ? to_string(g.dens.size()) + " camps     " + to_string(g.explored.count())
            + " districts     " + to_string(std::popcount(g.sigils)) + " of 4 guardians"
                                    : "Find food, build a fire and hunt the four guardians.";
    c_.text(heartCorrupt_ ? "Survival save unreadable" : h, 820, 705, 34, heartCorrupt_ ? Coral : Gold, Left,
        533);
    c_.text(heartCorrupt_ ? "Progress will stay in memory." : label, 820, 741, 27, Ivory, Left, 535);
}
void Expedition::heartStart(int count)
{
    heart_.setParty(count);
    heartPilot_ = 0;
    heartCover_ = true;
    showRangeHud_ = true;
    menu(Page::HeartPlay);
    sound_->play(Cue::Start);
}
void Expedition::heartHome()
{
    heartSave();
    heartCover_ = true;
    menu(Page::RangeTitle);
}
void Expedition::heartSave(bool manual)
{
    if (!heartCorrupt_) {
        heartError_ = !heart_.save(data_);
        if (!heartError_) heartSaved_ = true;
    }
    heartSaveClock_ = 0;
    if (manual && !heartCorrupt_ && !heartError_) {
        notify("Survival saved");
        sound_->play(Cue::Save);
    }
}
void Expedition::heartEvents()
{
    bool save = false, won = false;
    for (auto& e : heart_.events) {
        if (!e.text.empty()) notify((heart_.players == 2 ? e.pilot ? "P2    " : "P1    " : "") + e.text);
        switch (e.cue) {
        case HeartCue::Gather: sound_->play(Cue::Coins); break;
        case HeartCue::Strike: sound_->play(Cue::Bite); break;
        case HeartCue::Coil: sound_->play(Cue::Shield); break;
        case HeartCue::Venom: sound_->play(Cue::Firebolt); break;
        case HeartCue::Attack: sound_->play(Cue::Danger); break;
        case HeartCue::Kill:
            sound_->play(Cue::Gold);
            save = true;
            break;
        case HeartCue::Hurt: sound_->play(Cue::Hurt); break;
        case HeartCue::Build:
            sound_->play(Cue::Build);
            save = true;
            break;
        case HeartCue::Camp: sound_->play(Cue::Bite); break;
        case HeartCue::Buy:
            sound_->play(Cue::Town);
            save = true;
            break;
        case HeartCue::Evolve:
            sound_->play(Cue::Evolve);
            save = true;
            break;
        case HeartCue::Rank:
            sound_->play(Cue::Unlock);
            save = true;
            break;
        case HeartCue::Down:
            sound_->play(Cue::Over);
            save = true;
            break;
        case HeartCue::Rescue:
            sound_->play(Cue::Rescue);
            save = true;
            break;
        case HeartCue::Boss: sound_->play(Cue::Roar); break;
        case HeartCue::Victory:
            sound_->play(Cue::Victory);
            won = save = true;
            break;
        case HeartCue::NewDay:
            sound_->play(Cue::Quest);
            save = true;
            break;
        case HeartCue::Error: sound_->play(Cue::Error); break;
        }
    }
    heart_.events.clear();
    if (save || heartSaveClock_ > 18) heartSave();
    if (won) menu(Page::HeartCrown);
}
void Expedition::heartStep(float dt)
{
    if (page_ != Page::HeartPlay) return;
    auto& g = heart_;
    if (motion_) heartTime_ += dt;
    if (g.started) heartSaveClock_ += dt;
    auto keys = heartKeys_;
    keys[0].bite |= mouseBite_;
    keys[0].spit |= mouseVenom_ || mouseRight_;
    keys[0].coil |= mouseCoil_;
    g.step(dt, keys);
    for (auto& k : heartKeys_) {
        k.bite = k.holdBite;
        k.spit = k.holdSpit;
    }
    heartEvents();
    float danger = .12f + g.night() * .19f;
    for (auto& b : g.animals)
        if (b.hunter() && b.hp > 0) {
            for (int j = 0; j < g.players; ++j)
                if (frontierDistance(g.snakes[j].p, b.p) < (b.boss() ? 60 : 26))
                    danger = std::max(danger, b.boss() ? 1.f : .65f);
        }
    sound_->setNight(g.night());
    sound_->setWildheart(frontierBiome(g.snakes[0].p), danger);
}
void Expedition::heartInput(SDL_Keycode k, bool down)
{
    auto& g = heart_;
    bool enter = k == SDLK_RETURN || k == SDLK_KP_ENTER;
    if (down && k == SDLK_F5) return heartSave(true);
    if (page_ == Page::HeartPause || page_ == Page::HeartCrown) {
        if (!down) return;
        if (k == SDLK_ESCAPE || enter || k == SDLK_p)
            menu(Page::HeartPlay);
        else if (k == SDLK_l)
            heartHome();
        return;
    }
    if (page_ == Page::HeartBook || page_ == Page::HeartMap) {
        if (!down) return;
        bool book = page_ == Page::HeartBook;
        if (k == SDLK_ESCAPE || k == (book ? SDLK_b : SDLK_g)) return menu(Page::HeartPlay);
        if ((k == SDLK_1 || k == SDLK_2) && g.players == 2) {
            heartPilot_ = int(k == SDLK_2);
            if (book && bookTab_ == 4) brood_ = frontierBiome(g.snakes[heartPilot_].p);
            mapDistrict_ = districtAt(g.snakes[heartPilot_].p);
            return;
        }
        int dx = int(k == SDLK_RIGHT || k == SDLK_d) - int(k == SDLK_LEFT || k == SDLK_a);
        int dy = int(k == SDLK_DOWN || k == SDLK_s) - int(k == SDLK_UP || k == SDLK_w);
        if (book && bookTab_ == 4) {
            if (k == SDLK_n) return menu(Page::HeartPlay);
            brood_ = (brood_ + 12 + dx + dy * 4) % 12;
            if (enter) heartCraft();
            return;
        }
        if (book) {
            if (dx || k == SDLK_TAB) {
                bookTab_ = (bookTab_ + (dx ? dx : 1) + 4) % 4;
                bookRow_ = 0;
            }
            if (bookTab_ != 3) {
                int n = bookTab_ == 0 ? 7 : bookTab_ == 1 ? 6 : 2;
                bookRow_ = (bookRow_ + dy + n) % n;
                if (enter) heartCraft();
            }
        } else {
            int i = heartPilot_;
            mapDistrict_ = districtId(mapDistrict_ % WildCols + dx, mapDistrict_ / WildCols + dy);
            if (k == SDLK_SPACE) mapDistrict_ = districtAt(g.snakes[i].p);
            if (k == SDLK_t) mapDistrict_ = g.closestSite(i, -1);
            if (k == SDLK_j) {
                int shrine = g.closestSite(i, g.nextBoss());
                if (shrine >= 0)
                    mapDistrict_ = shrine;
                else
                    notify("All crown shrines cleared");
            }
            if (k == SDLK_v) {
                if (g.warp(i, mapDistrict_)) {
                    menu(Page::HeartPlay);
                    heartEvents();
                    heartSave();
                } else
                    notify("Travel between two visited trading posts");
            } else if (enter) {
                g.mark(i, districtCenter(mapDistrict_));
                menu(Page::HeartPlay);
                notify(i ? "Hold Enter to follow the waypoint" : "Hold E to follow the waypoint");
            }
        }
        return;
    }
    auto& a = heartKeys_[0];
    auto& b = heartKeys_[1];
    switch (k) {
    case SDLK_w: a.go = down; break;
    case SDLK_s: a.brake = down; break;
    case SDLK_a: a.left = down; break;
    case SDLK_d: a.right = down; break;
    case SDLK_e: a.guide = down; break;
    case SDLK_LSHIFT: a.fast = down; break;
    case SDLK_SPACE: a.coil = down; break;
    case SDLK_x:
        a.holdBite = down;
        if (down) a.bite = true;
        break;
    case SDLK_c:
        a.holdSpit = down;
        if (down) a.spit = true;
        break;
    case SDLK_UP: b.go = down; break;
    case SDLK_DOWN: b.brake = down; break;
    case SDLK_LEFT: b.left = down; break;
    case SDLK_RIGHT: b.right = down; break;
    case SDLK_RETURN: b.guide = down; break;
    case SDLK_RSHIFT: b.fast = down; break;
    case SDLK_SLASH: b.coil = down; break;
    case SDLK_COMMA:
        b.holdBite = down;
        if (down) b.bite = true;
        break;
    case SDLK_PERIOD:
        b.holdSpit = down;
        if (down) b.spit = true;
        break;
    default: break;
    }
    if (!down) return;
    if (k == SDLK_ESCAPE || k == SDLK_p) {
        heartSave();
        return menu(Page::HeartPause);
    }
    if (k == SDLK_n) {
        bookTab_ = 4;
        heartPilot_ = 0;
        brood_ = frontierBiome(districtCenter(districtAt(g.snakes[0].p)));
        return menu(Page::HeartBook);
    }
    if (k == SDLK_b || k == SDLK_i || k == SDLK_g) {
        heartPilot_ = 0;
        bookRow_ = 0;
        bookTab_ = k == SDLK_i ? 3 : g.marketNear(0) >= 0 ? 2 : 0;
        mapDistrict_ = districtAt(g.snakes[0].p);
        return menu(k == SDLK_g ? Page::HeartMap : Page::HeartBook);
    }
    if (k == SDLK_v) zoom_ = (zoom_ + 1) % 3;
    if (k == SDLK_u) showRangeHud_ = !showRangeHud_;
    int i = (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET || k == SDLK_BACKSLASH) ? 1 : 0;
    if (i >= g.players) return;
    auto& s = g.snakes[i];
    if (k == SDLK_TAB || k == SDLK_BACKSLASH) {
        s.trail = Trail((int(s.trail) + 1) % int(Trail::Marker));
        sound_->play(Cue::Select);
        notify(std::string("Track    ") + TrailNames[int(s.trail)]);
    }
    if (k == SDLK_r || k == SDLK_LEFTBRACKET) g.consume(i, 0);
    if (k == SDLK_t || k == SDLK_RIGHTBRACKET) g.consume(i, 1);
    if (k == SDLK_h) g.craft(0, WildRecipe::Remedy);
    heartEvents();
}
void Expedition::heartCraft()
{
    if (bookTab_ == 4) {
        int i = heartPilot_;
        auto& g = heart_;
        auto& s = g.snakes[i];
        if (s.down) {
            notify("Recover first");
            return;
        }
        auto nest = clutchAt(g.clutchSite(i, brood_));
        if (!(g.hatched & (1u << brood_)) && frontierDistance(s.p, nest) > 6) {
            g.mark(i, nest);
            menu(Page::HeartPlay);
            notify(i ? "Hold Enter to follow the nest trail" : "Hold E to follow the nest trail");
            return;
        }
        if (!g.hatch(i, brood_)) {
            sound_->play(Cue::Error);
            notify(g.dens.empty() ? "Build a campfire first" : std::string("Bring ") + OfferingText[brood_]);
            return;
        }
        menu(Page::HeartPlay);
        heartEvents();
        return;
    }
    if (bookTab_ == 3) return;
    int n = (bookTab_ == 0 ? 0 : bookTab_ == 1 ? 7 : 13) + bookRow_;
    heart_.craft(heartPilot_, WildRecipe(n));
    heartEvents();
}
bool Expedition::heartPointer(const SDL_Event& e)
{
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST
        && page_ == Page::HeartPlay) {
        heartInput(SDLK_ESCAPE, true);
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_RIGHT) {
        mouseRight_ = false;
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
        mouseBite_ = mouseVenom_ = mouseCoil_ = false;
        return true;
    }
    if (e.type != SDL_MOUSEBUTTONDOWN) return false;
    int x = e.button.x, y = e.button.y;
    if (page_ == Page::HeartPlay) {
        if (e.button.button == SDL_BUTTON_RIGHT)
            mouseRight_ = heartKeys_[0].spit = true;
        else if (e.button.button == SDL_BUTTON_LEFT) {
            if (showRangeHud_ && heart_.players == 1 && x >= 1223 && y >= 220 && y <= 258)
                heartInput(x < 1320 ? SDLK_g : SDLK_n, true);
            else if (heart_.players == 1 && showRangeHud_ && y > 735 && x >= 140 && x < 1300) {
                constexpr SDL_Keycode actions[] { SDLK_r, SDLK_t, SDLK_x, SDLK_SPACE, SDLK_c, SDLK_b, SDLK_g,
                    SDLK_i };
                int n = (x - 140) / 145;
                if (n == 2)
                    mouseBite_ = heartKeys_[0].bite = true;
                else if (n == 3)
                    mouseCoil_ = true;
                else if (n == 4)
                    mouseVenom_ = heartKeys_[0].spit = true;
                else
                    heartInput(actions[n], true);
            } else
                mouseBite_ = heartKeys_[0].bite = true;
        }
    } else if (page_ == Page::HeartPause || page_ == Page::HeartCrown) {
        if (x >= 486 && x < 954 && y >= 475 && y < 610) heartInput(y < 545 ? SDLK_ESCAPE : SDLK_l, true);
    } else {
        if (y < 120 && x > 1150) return heartInput(SDLK_ESCAPE, true), true;
        if (page_ == Page::HeartBook) {
            if (bookTab_ == 4) {
                if (x >= 115 && x < 1323 && y >= 160 && y < 535)
                    brood_ = (y - 160) / 125 * 4 + (x - 115) / 302;
                if (x >= 788 && x < 1317 && y >= 574 && y < 652) heartCraft();
                return true;
            }
            if (y >= 137 && y < 193 && x >= 105 && x < 1335) {
                bookTab_ = (x - 105) * 4 / 1230;
                bookRow_ = 0;
            } else if (x >= 102 && x < 652 && y >= 213 && bookTab_ != 3) {
                int j = (y - 213) / 58;
                if (j < (bookTab_ == 0 ? 7 : bookTab_ == 1 ? 6 : 2)) bookRow_ = j;
            } else if (y >= 569 && y <= 629 && x >= 723 && x < 1300)
                heartCraft();
        } else {
            if (x >= 145 && x < 865 && y >= 150 && y < 710) {
                mapDistrict_ = districtId(mapDistrict_ % WildCols + (x - 145) / 80 - 4,
                    mapDistrict_ / WildCols + (y - 150) / 80 - 3);
            } else if (x > 915 && x < 1300 && y >= 576 && y < 696)
                heartInput(y < 637 ? SDLK_RETURN : SDLK_v, true);
        }
    }
    return true;
}

void Expedition::heartHud(int i)
{
    auto& g = heart_;
    auto& s = g.snakes[i];
    bool split = g.players == 2;
    int x = i * 720, w = split ? 720 : 1440, mid = x + w / 2;
    auto zone = frontierBiome(s.p);
    auto way = g.destination(i);
    auto team = i ? 0xff96c4 : Aqua;
    int panel = split ? 258 : 307;
    glass({ x + 19, 18, panel, 132 }, 223);
    icons_.icon(Sprite::Head, x + 47, 46, 34);
    c_.text((split ? (i ? "P2   " : "P1   ") : std::string("")) + std::string(BreedNames[s.form]), x + 72, 43,
        29, team, Left, panel - 139);
    c_.text("LV " + to_string(s.level()), x + panel + 1, 43, 25, Gold, Right);
    auto bar = [&](int u, int y, int width, float v, Color color) {
        c_.facet({ u, y, width, 9 }, 0x041323, 0x0c3040, 3);
        int use = int(clamp01(v) * width);
        if (use >= 5) c_.facet({ u, y, use, 9 }, mix(color, Ivory, .32f), color, 2);
    };
    int health = int(std::ceil(s.health));
    bar(x + 41, 68, panel - 102, s.health / g.maxHP(i), 0xff6061);
    c_.text(to_string(health), x + panel, 71, 25, Ivory, Right);
    for (int k = 0; k < 3; ++k) {
        int width = (panel - 46) / 3;
        int u = x + 40 + width * k;
        float level = (k == 0 ? s.hunger : k == 1 ? s.thirst : s.warmth);
        auto color = level < 23 ? Coral : k == 0 ? Gold : k == 1 ? Aqua : 0xff9462;
        c_.text(k == 0   ? "Food"
                : k == 1 ? "Water"
                         : "Heat",
            u + width / 2 - 3, 100, 23, color, Center, width - 4);
        bar(u, 119, width - 7, level * .01f, color);
    }
    int cw = split ? 411 : 500, tx = split ? x + 289 : mid - cw / 2;
    glass({ tx, 18, cw, 89 }, 224);
    int dx = tx + 45;
    float a = std::atan2(frontierDelta(s.p, way.p).x, -frontierDelta(s.p, way.p).z) - s.yaw;
    c_.circle(dx, 62, 26, Ink);
    float dist = frontierDistance(s.p, way.p);
    if (dist < 3)
        c_.sparkle(dx, 62, 16, Lime);
    else {
        auto line = [&](int l, int h, int r, int v) {
            for (int j = -1; j <= 1; ++j)
                for (int k = -1; k <= 1; ++k)
                    c_.line(dx + j + int(l * std::cos(a) - h * std::sin(a)),
                        62 + k + int(l * std::sin(a) + h * std::cos(a)),
                        dx + j + int(r * std::cos(a) - v * std::sin(a)),
                        62 + k + int(r * std::sin(a) + v * std::cos(a)), Gold);
        };
        line(0, -14, 0, 14);
        line(0, -14, -11, -2);
        line(0, -14, 11, -2);
    }
    c_.text(way.label, tx + 84, 44, 32, Gold, Left, cw - 195);
    c_.text(dist < 3 ? "Here" : metres(dist), tx + cw - 22, 44, 28, Ivory, Right, 89);
    auto time = two(int(g.hour())) + ":" + two(int(g.hour() * 60) % 60);
    c_.text("Day " + to_string(g.day()) + "    " + time + "    /    " + FrontierNames[zone] + "    /    "
            + WeatherNames[int(g.weather(i))],
        tx + 84, 79, 24, Ivory, Left, cw - 101);
    if (!split) {
        int cx = 1324, cy = 118;
        c_.circle(cx, cy, 96, Ink, 213);
        c_.circle(cx, cy, 89, 0x527478);
        c_.circle(cx, cy, 87, 0x102b2d);
        for (int j = 0; j < 48; ++j)
            c_.circle(
                cx + int(52 * std::cos(Pi * j / 24)), cy + int(52 * std::sin(Pi * j / 24)), 1, Mist, 116);
        auto dot = [&](Vec3 q, Color col, int size, bool edge = false) {
            auto v = frontierDelta(s.p, q);
            float r = length(v);
            if (r > 105 && !edge) return;
            auto scale = r > 105 ? 79.f / r : .75f;
            int u = cx + int(v.x * scale), y = cy + int(v.z * scale);
            c_.circle(u, y, size + 2, Ink);
            c_.circle(u, y, size, col);
        };
        for (auto& d : g.dens)
            dot(d.p, Gold, 5);
        for (auto& b : g.animals)
            if (b.hp > 0) dot(b.p, b.hunter() ? Coral : Lime, b.boss() ? 6 : 3);
        dot(way.p, Gold, 6, true);
        auto dir = forward(s.yaw);
        for (int k = 0; k < 13; ++k)
            c_.circle(cx + int(k * dir.x), cy + int(k * dir.z), 5 - k / 3, Aqua);
        c_.text("N", cx, cy - 77, 22, Ivory, Center);
        glass({ 1223, 220, 202, 38 });
        c_.text("G  Atlas    N  Nests", cx, 238, 23, Ivory, Center, 182);
    }
    int by = split ? 655 : 661;
    Color color = Gold;
    std::string hint;
    if (s.down) {
        hint = (split ? "Partner can revive you   " : "Returning to camp   ")
            + to_string(int(std::ceil(s.down))) + " s";
        color = Coral;
    } else if (s.thirst < 26) {
        hint = i ? "]   Drink dew" : "T   Drink dew or reach a stream";
        color = Aqua;
    } else if (s.hunger < 26) {
        hint = i ? "[   Eat" : "R   Eat from pack";
        color = Coral;
    } else if (s.warmth < 24) {
        hint = "Cold!    B   Light a fire";
        color = Coral;
    } else if (g.marketNear(i) >= 0)
        hint = "B    Trade     G    Travel";
    else if (g.dens.empty() && g.recipe(i, WildRecipe::Fire).ready())
        hint = "B    Craft a campfire";
    else if (!g.started)
        hint = i ? "Hold Enter to follow the trail" : "Hold E to follow the golden trail";
    else if (s.level() >= 2 && !s.form && g.bag[6])
        hint = "B    Evolve your snake";
    else if (!g.dens.empty() && g.denNear(i) >= 0)
        hint = "B    Cook and upgrade your den";
    else if (s.trail == Trail::Quest && g.dens.empty())
        hint = "Campfire     " + to_string(g.bag[2]) + "/4 wood    " + to_string(g.bag[3]) + "/2 stone";
    else
        hint = i ? "Enter   Follow     \\   Track" : "E    Follow        Tab    Change trail";
    int nest = districtAt(s.p);
    if (frontierDistance(s.p, clutchAt(nest)) <= 6 && !s.down && !g.dens.empty()
        && !(g.hatched & (1u << frontierBiome(districtCenter(nest)))))
        hint = i ? "N   then 2    Hatch a companion" : "N   Hatch a companion";
    for (auto& b : g.animals)
        if (b.hunter() && b.hp > 0 && frontierDistance(b.p, s.p) < 19 && !s.down) {
            hint = std::string(BeastNames[b.kind])
                + (b.warning > 0 ? (i ? "    Hold / to coil!" : "    Hold Space to coil!")
                                 : (i ? "    ,  Bite     .  Venom" : "    X  Bite     C  Venom"));
            color = b.warning > 0 ? Coral : Ivory;
            if (b.boss()) break;
        }
    int hw = split ? 374 : 506;
    glass({ mid - hw / 2, by, hw, 51 }, 224);
    c_.text(hint, mid, by + 24, 28, color, Center, hw - 22);
    for (int n = 0; n < 2; ++n) {
        int size = split ? 131 : 208;
        int at = n ? x + w - 22 - size : x + 22;
        glass({ at, by, size, 51 }, 220);
        c_.text(n ? "Venom" : "Stamina", at + size / 2, by + 15, 22, n ? Lime : Aqua, Center);
        bar(at + 14, by + 31, size - 28, (n ? s.venom : s.stamina) * .01f, n ? Lime : Aqua);
    }
    if (split) {
        glass({ x + 21, 724, 678, 60 }, 226);
        c_.text(i ? "Arrows   Move     ,   Bite     .   Venom     /   Coil     [ ]   Eat / Drink"
                  : "WASD   Move    X   Bite    C   Venom    Space   Coil    B   Craft    G   Map",
            mid, 753, 25, Ivory, Center, 651);
    } else {
        const char* keys[] { "R", "T", "X", "Space", "C", "B", "G", "I" };
        const char* labels[] { "Eat", "Drink", "Bite", "Coil", "Spit", "Craft", "Map", "Guide" };
        for (int j = 0; j < 8; ++j) {
            int u = 140 + 145 * j;
            bool on = (j == 2 && s.bite) || (j == 3 && s.coiled) || (j == 4 && s.spit);
            glass({ u, 731, 138, 58 }, 226);
            int size = j == 3 ? 63 : 38;
            c_.facet({ u + 9, 742, size, 36 }, on ? Gold : Slate, on ? Coral : Line, 6);
            c_.text(keys[j], u + 9 + size / 2, 758, 24, on ? Ink : Ivory, Center, size - 6);
            c_.text(labels[j], u + size + 18, 758, 27, j == 5 ? Gold : Ivory, Left, 110 - size);
        }
    }
}
void Expedition::heartRender()
{
    buttons_.clear();
    float zooms[] { .76f, 1, 1.52f };
    for (int i = 0; i < heart_.players; ++i) {
        island_.heartScene(heart_, i, motion_ ? heartTime_ : 0, zooms[zoom_], wearing_, motion_);
        if (page_ == Page::HeartPlay && showRangeHud_) heartHud(i);
    }
    if (heart_.players == 2) c_.fill({ 718, 0, 4, ScreenH }, Ink);
    if (page_ != Page::HeartPlay) c_.fill({ 0, 0, ScreenW, ScreenH }, Ink, 143);
    if (page_ == Page::HeartBook) {
        if (bookTab_ == 4)
            heartNest();
        else
            heartBook();
    }
    if (page_ == Page::HeartMap) heartMap();
    if (page_ == Page::HeartPause || page_ == Page::HeartCrown) heartOverlay();
    bool error = heartCorrupt_ || heartError_;
    if (error || (clock_ < until_ && !notice_.empty() && (showRangeHud_ || page_ != Page::HeartPlay))) {
        int y = page_ == Page::HeartPlay ? 160 : 749;
        glass({ 429, y - 21, 582, 43 }, 240);
        c_.text(heartCorrupt_ ? "Unreadable save. Progress stays in memory."
                : heartError_ ? "Saving failed"
                              : notice_,
            720, y - 1, 27, error ? Coral : Gold, Center, 551);
    }
}
} // namespace snakecraft::wild
