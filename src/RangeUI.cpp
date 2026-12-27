#include "Expedition.hpp"
#include "RangeGuide.hpp"
#include "RangeLand.hpp"
#include <bit>

namespace snakecraft::wild {
namespace {
using enum Align;
constexpr Color Rose = 0xff92c6;
constexpr SDL_Rect Skyline { 1045, 32, 344, 54 };
std::string num(int i)
{
    return std::to_string(i);
}
constexpr const char* upgrades[] { "Heartwood", "Windrider", "Echo" };
constexpr const char* effects[] { "Grow two more hearts", "Fly and sprint faster with less energy",
    "Pulse farther and recharge faster" };
}

void Expedition::rangeSave(bool manual)
{
    if (!rangeCorrupt_) {
        rangeError_ = !range_.save(data_);
        if (!rangeError_) rangeSaved_ = true;
    }
    autosave_ = 0;
    if (manual && !rangeCorrupt_ && !rangeError_) {
        notify("World saved");
        sound_->play(Cue::Save);
    }
}

void Expedition::rangeAction(Action action)
{
    auto& g = range_;
    switch (action) {
    case Action::RangeDuo:
    case Action::RangeBegin:
        g.setPlayers(action == Action::RangeDuo ? 2 : 1);
        showRangeHud_ = true;
        for (int i = 0; i < g.players; ++i)
            rangeYaw_[i] = g.snakes[i].yaw;
        chartPlayer_ = 0;
        menu(Page::RangePlay);
        sound_->play(Cue::Launch);
        break;
    case Action::RangeHome:
        rangeSave();
        menu(Page::RangeTitle);
        break;
    case Action::RangeMap:
        chartPlayer_ = std::min(chartPlayer_, g.players - 1);
        chartRegion_ = g.snakes[chartPlayer_].target.region;
        menu(Page::RangeMap);
        break;
    case Action::RangeGuide:
        if (page_ == Page::RangePlay) rangeSave();
        guideFrom_ = page_;
        menu(Page::RangeGuide);
        break;
    case Action::RangeResume: menu(Page::RangePlay); break;
    case Action::RangeShop:
        if (g.town(shopPlayer_) < 0) {
            g.towardTown(shopPlayer_, g.region(shopPlayer_));
            notify("Follow the trail to " + destination(g.snakes[shopPlayer_].target));
            sound_->play(Cue::Select);
        } else {
            menu(Page::RangeShop);
            sound_->play(Cue::Town);
        }
        break;
    case Action::RangeBuy:
        if (g.upgrade(shopPlayer_, focus_)) {
            sound_->play(Cue::Build);
            rangeSave();
        } else {
            sound_->play(Cue::Error);
            notify(g.level[focus_] == 3 ? "Fully upgraded" : "Collect more stardust");
        }
        break;
    case Action::RangeBack: menu(page_ == Page::RangeGuide ? guideFrom_ : Page::RangePlay); break;
    case Action::RangePhoto:
        if (g.players != 1) {
            notify("Photo mode is available in solo play");
            break;
        }
        hour_ = film_ = 0;
        frameShot(0);
        guides_ = true;
        menu(Page::RangePhoto);
        break;
    case Action::RangeLegacy: menu(Page::Home); break;
    default: break;
    }
}

bool Expedition::rangePointer(const SDL_Event& e)
{
    if (page_ == Page::RangeDragons) {
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST
            && dragonStage_ == DragonStage::Battle)
            dragonKey(SDLK_ESCAPE);
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            if (e.button.button == SDL_BUTTON_LEFT) dragonClick({ e.button.x, e.button.y });
            if (e.button.button == SDL_BUTTON_RIGHT && dragonStage_ == DragonStage::Battle) dragonKey(SDLK_x);
            return true;
        }
    }
    if (page_ == Page::RangeConcert) {
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && show_.live)
            show_.paused = true;
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            int x = e.button.x, y = e.button.y;
            if (x < 220 && y < 110)
                concertKey(SDLK_ESCAPE);
            else if (!show_.live || show_.paused)
                concertKey(SDLK_RETURN);
            else if (x >= 394 && x < 1046 && y >= 440)
                concertKey(SDLK_1 + (x - 394) / 163);
            return true;
        }
    }
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST
        && page_ == Page::RangePlay) {
        rangeSave();
        menu(Page::RangePause);
        return true;
    }
    if (page_ == Page::RangePlay) {
        if (range_.players == 1 && e.type == SDL_MOUSEMOTION && (e.motion.state & SDL_BUTTON_RMASK))
            rangeLook_ = std::remainder(rangeLook_ - .008f * e.motion.xrel, 2 * Pi);
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_RIGHT) rangeLook_ = 0;
        if (e.type == SDL_MOUSEWHEEL && e.wheel.y) {
            zoom_ = std::clamp(zoom_ + (e.wheel.y > 0 ? -1 : 1), 0, 2);
            storePreferences();
        }
    }
    if (page_ == Page::RangePhoto) {
        if (e.type == SDL_MOUSEMOTION && (e.motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK)))
            lens_.adjust(-.007f * e.motion.xrel, .006f * e.motion.yrel, 0);
        if (e.type == SDL_MOUSEWHEEL) lens_.adjust(0, 0, -.6f * e.wheel.y);
        if (e.type == SDL_KEYDOWN && e.key.repeat) adjustLens(e.key.keysym.sym);
    }
    if (e.type != SDL_MOUSEBUTTONDOWN) return false;
    SDL_Point p { e.button.x, e.button.y };
    if (page_ == Page::RangePhoto || page_ == Page::RangeWonders) {
        if (guides_ && e.button.button == SDL_BUTTON_LEFT) studioClick(p);
        return true;
    }
    if (page_ == Page::RangeMap) {
        chartPick(p, e.button.button == SDL_BUTTON_RIGHT);
        return true;
    }
    if (page_ == Page::RangeHaven && p.x >= 522 && p.x < 824 && p.y >= 51 && p.y <= 119 && range_.songs()) {
        wildAction(Action::Concert);
        return true;
    }
    if (page_ == Page::RangeSongs && p.x >= 46 && p.x <= 810 && p.y >= 681 && p.y <= 741) {
        if (p.x < 104 || p.x >= 752)
            browseSongs(p.x < 104 ? -1 : 1);
        else
            browseSongs((p.x - 104) / 54 - songRegion_);
        return true;
    }
    if ((page_ == Page::RangeSongs || page_ == Page::RangeHaven) && p.x > 1185 && p.y > 60 && p.y < 165) {
        wildParty(1 - songPlayer_);
        return true;
    }
    if (!heartCover_ && page_ == Page::RangeTitle && SDL_PointInRect(&p, &Skyline)) {
        browsePanorama(p.x < Skyline.x + 65 ? -1 : 1);
        return true;
    }
    return false;
}

void Expedition::rangeInput(SDL_Keycode k, bool down)
{
    if (page_ == Page::RangeTitle && down
        && (k == SDLK_c || k == SDLK_k || k == SDLK_j || k == SDLK_o || k == SDLK_1 || k == SDLK_2))
        heartCover_ = false;
    if (page_ == Page::RangeDragons) {
        if (down) dragonKey(k);
        return;
    }
    if (down && k == SDLK_k
        && (page_ == Page::RangeTitle || page_ == Page::RangePlay || page_ == Page::RangePause
            || page_ == Page::RangeMap))
        return openDragons();
    auto& g = range_;
    if (page_ == Page::RangePhoto || page_ == Page::RangeWonders) {
        if (down) studioKey(k);
        return;
    }
    if (down && k == SDLK_o
        && (page_ == Page::RangePlay || page_ == Page::RangeTitle || page_ == Page::RangeMap
            || page_ == Page::RangePause))
        return openWonders();
    if (page_ == Page::RangePlay && down && k == SDLK_u) {
        showRangeHud_ = !showRangeHud_;
        return;
    }
    if (page_ == Page::RangeConcert) {
        if (down) concertKey(k);
        return;
    }
    if (down
        && (page_ == Page::RangePlay || page_ == Page::RangeTitle || page_ == Page::RangePause
            || page_ == Page::RangeMap)) {
        if (k == SDLK_j) return wildAction(Action::Songs);
        if (k == SDLK_c) return wildAction(Action::HavenMenu);
    }
    if (down && (page_ == Page::RangeSongs || page_ == Page::RangeHaven)) {
        if (k == SDLK_ESCAPE || (page_ == Page::RangeSongs ? k == SDLK_j : k == SDLK_c))
            return wildAction(Action::CloseJournal);
        if (k == SDLK_n) return wildAction(Action::Concert);
        if (k == SDLK_1 || k == SDLK_2) return wildParty(k == SDLK_2);
        if (page_ == Page::RangeSongs) {
            if (k == SDLK_LEFT || k == SDLK_a) return browseSongs(-1);
            if (k == SDLK_RIGHT || k == SDLK_d) return browseSongs(1);
            if (k == SDLK_b) return wildAction(Action::Bond);
        } else if (k == SDLK_t)
            return wildAction(Action::TrackHaven);
    }
    if (page_ == Page::RangePlay) {
        auto& one = rangeKeys_[0];
        auto& two = rangeKeys_[1];
        switch (k) {
        case SDLK_a: one.left = down; break;
        case SDLK_d: one.right = down; break;
        case SDLK_w: one.fast = down; break;
        case SDLK_s: one.brake = down; break;
        case SDLK_e: one.guide = down; break;
        case SDLK_SPACE: one.soar = down; break;
        case SDLK_LSHIFT:
            if (down) one.dash = true;
            break;
        case SDLK_x:
            if (down) one.pulse = true;
            break;
        case SDLK_TAB:
            if (down) g.cycle(0);
            break;
        case SDLK_LEFT: (g.players == 2 ? two : one).left = down; break;
        case SDLK_RIGHT: (g.players == 2 ? two : one).right = down; break;
        case SDLK_UP: (g.players == 2 ? two : one).fast = down; break;
        case SDLK_DOWN: (g.players == 2 ? two : one).brake = down; break;
        case SDLK_PERIOD: two.guide = down; break;
        case SDLK_SLASH: two.soar = down; break;
        case SDLK_RSHIFT:
            if (down) (g.players == 1 ? one : two).dash = true;
            break;
        case SDLK_COMMA:
            if (down) two.pulse = true;
            break;
        case SDLK_RETURN:
            if (down && g.players == 2) g.cycle(1);
            break;
        default:
            if (!down) return;
            if (k == SDLK_ESCAPE || k == SDLK_p) {
                rangeSave();
                return menu(Page::RangePause);
            }
            if (k == SDLK_F5) return rangeSave(true);
            if (k == SDLK_g) return rangeAction(Action::RangeMap);
            if (k == SDLK_v) return activate(Action::Zoom);
            if (k == SDLK_h) return rangeAction(Action::RangePhoto);
            if (k == SDLK_i) return rangeAction(Action::RangeGuide);
            if (k == SDLK_t || (k == SDLK_r && g.players == 2)) {
                shopPlayer_ = k == SDLK_r ? 1 : 0;
                return rangeAction(Action::RangeShop);
            }
            break;
        }
        return;
    }
    if (!down) return;
    if (page_ == Page::RangePause && k == SDLK_g) return rangeAction(Action::RangeMap);
    if (page_ == Page::RangeMap) {
        if (k == SDLK_g || k == SDLK_ESCAPE) return menu(Page::RangePlay);
        if (k == SDLK_1 || (k == SDLK_2 && g.players == 2)) {
            chartPlayer_ = k == SDLK_1 ? 0 : 1;
            chartRegion_ = g.snakes[chartPlayer_].target.region;
        } else if (k == SDLK_t)
            return rangeTravel(chartRegion_, RangeGoal::Town);
        else if (k == SDLK_r)
            return rangeTravel(chartRegion_, RangeGoal::Pin);
        else if (k == SDLK_b && g.bossActive())
            return rangeTravel(regionAt(HeartTree), RangeGoal::Boss);
        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
            return rangeTravel(chartRegion_,
                g.bossActive() && chartRegion_ == regionAt(HeartTree) ? RangeGoal::Boss : RangeGoal::Nest);
        else {
            int slot
                = int(std::find(RegionGrid.begin(), RegionGrid.end(), chartRegion_) - RegionGrid.begin());
            int dx = int(k == SDLK_RIGHT || k == SDLK_d) - int(k == SDLK_LEFT || k == SDLK_a);
            int dz = int(k == SDLK_DOWN || k == SDLK_s) - int(k == SDLK_UP || k == SDLK_w);
            if (!dx && !dz) return;
            chartRegion_ = RegionGrid[((slot / 4 + 3 + dz) % 3) * 4 + (slot + dx + 4) % 4];
        }
        notice_.clear();
        sound_->play(Cue::Select);
        return;
    }
    if (page_ == Page::RangeTitle) {
        if (k == SDLK_z) return heartStart(1);
        if (k == SDLK_y) return heartStart(2);
        if (k == SDLK_e || (!heartCover_ && k == SDLK_ESCAPE)) return activate(Action::HeartJourney);
        if (k == SDLK_l) return rangeAction(Action::RangeLegacy);
        if (k == SDLK_2) return rangeAction(Action::RangeDuo);
        if (k == SDLK_1) return rangeAction(Action::RangeBegin);
        if (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET) {
            if (heartCover_) {
                activate(Action::HeartJourney);
                if (k == SDLK_LEFTBRACKET) browsePanorama(-1);
                return;
            }
            browsePanorama(k == SDLK_RIGHTBRACKET ? 1 : -1);
            return;
        }
    } else if (k == SDLK_ESCAPE || (k == SDLK_p && page_ != Page::RangeSongs && page_ != Page::RangeHaven)
        || (page_ == Page::RangeShop && (k == SDLK_t || k == SDLK_r))
        || (page_ == Page::RangeGuide && k == SDLK_i))
        return rangeAction(Action::RangeBack);
    if (buttons_.empty()) return;
    int n = int(buttons_.size());
    if (k == SDLK_RETURN || k == SDLK_SPACE || k == SDLK_KP_ENTER) return activate(buttons_[focus_].action);
    bool prev = k == SDLK_UP || k == SDLK_LEFT || k == SDLK_w || k == SDLK_a;
    if (prev || k == SDLK_DOWN || k == SDLK_RIGHT || k == SDLK_s || k == SDLK_d || k == SDLK_TAB) {
        focus_ = (focus_ + n + (prev ? -1 : 1)) % n;
        sound_->play(Cue::Select);
    }
}

void Expedition::rangeAdvance(float dt)
{
    if (page_ == Page::RangeDragons) return dragonAdvance(dt);
    if (page_ == Page::RangeConcert) return concertStep(dt);
    if (page_ == Page::RangeTitle || page_ == Page::RangeSongs || page_ == Page::RangeHaven
        || page_ == Page::RangeWonders)
        time_ += dt;
    if (page_ != Page::RangePlay) return;
    time_ += dt;
    auto& g = range_;
    g.step(dt, rangeKeys_);
    for (int i = 0; i < g.players; ++i) {
        rangeKeys_[i].dash = rangeKeys_[i].pulse = false;
        auto angle = std::remainder(g.snakes[i].yaw - rangeYaw_[i], 2 * Pi);
        rangeYaw_[i] = std::remainder(rangeYaw_[i] + angle * (motion_ ? 1 - std::exp(-dt * 9) : 1), 2 * Pi);
    }
    if (!g.started) return;
    autosave_ += dt;
    bool save = autosave_ >= 20;
    bool nearBoss = g.bossActive() && rangeDistance(g.snakes[0].p, g.boss) < 130;
    bool racing = g.snakes[0].target.kind == RangeGoal::Song
        || (g.players == 2 && g.snakes[1].target.kind == RangeGoal::Song);
    sound_->setSky(nearBoss ? 2 : racing ? 1 : g.snakes[0].lift > 4 ? 0 : -1);
    int zone = g.region(0);
    sound_->setCosmos(
        !nearBoss && !racing && g.snakes[0].lift < 4 && (zone == 5 || zone == 7 || zone == 10) ? 0 : -1);
    sound_->setOcean(landWater(g.snakes[0].p.x, g.snakes[0].p.z) ? 0 : -1);
    sound_->setNight(clamp01(-std::cos(g.elapsed * 2 * Pi / 360)));
    for (auto notice : g.events) {
        auto [type, player, region, nest] = notice;
        std::string who = g.players == 1 ? "" : player ? "P2   " : "P1   ";
        switch (type) {
        case RangeEvent::Updraft: sound_->play(Cue::Launch); break;
        case RangeEvent::Wonder:
            notify(std::popcount(g.wonders) == RegionCount
                    ? "All 12 wonders!    Rainbow trails unlocked"
                    : who + WonderNames[region] + "    +12 dust     O   Open album");
            sound_->play(Cue::Perfect);
            save = true;
            break;
        case RangeEvent::Dash: sound_->play(Cue::Dash); break;
        case RangeEvent::Gate:
            sound_->play(nest % 4 == 1 ? Cue::LowBell
                    : nest % 4 == 2    ? Cue::MidBell
                    : nest % 4 == 3    ? Cue::HighBell
                                       : Cue::SkyBell);
            break;
        case RangeEvent::Befriend:
        case RangeEvent::FinishSong:
            save = true;
            sound_->play(nest <= goldTime(region) ? Cue::Victory : Cue::Unlock);
            notify(who + Spirits[region].name + (type == RangeEvent::Befriend ? " joined you!    " : "    ")
                + songTime(nest) + (nest <= goldTime(region) ? "    GOLD" : ""));
            break;
        case RangeEvent::Collect: sound_->play(Cue::Star); break;
        case RangeEvent::Rescue:
            sound_->play(Cue::Rescue);
            save = true;
            notify(who + cubName(region, nest) + " is safe!   " + num(g.cubs()) + " / 36 cubs");
            break;
        case RangeEvent::Visit:
            sound_->play(Cue::Town);
            notify(who + "Discovered " + Planets[region].name);
            save = true;
            break;
        case RangeEvent::Beacon:
            sound_->play(Cue::Victory);
            save = true;
            notify(g.bossActive() ? "The Heart Tree is calling!   Follow the trail"
                                  : std::string("Beacon lit!   ") + RangeGifts[region]);
            break;
        case RangeEvent::Relic:
            sound_->play(Cue::Unlock);
            save = true;
            notify("Sky relic recovered!    " + num(std::popcount(g.relics)) + " / 12");
            break;
        case RangeEvent::Arrive: notify(who + "Destination reached"); break;
        case RangeEvent::Pulse: sound_->play(g.dragonFlying(player) ? Cue::DragonCall : Cue::Pulse); break;
        case RangeEvent::Hit: sound_->play(Cue::Hurt); break;
        case RangeEvent::Defeat: sound_->play(Cue::Perfect); break;
        case RangeEvent::Warning: sound_->play(Cue::Danger); break;
        case RangeEvent::Strike: sound_->play(Cue::Firebolt); break;
        case RangeEvent::Down: sound_->play(Cue::LowBell); break;
        case RangeEvent::Revive: sound_->play(Cue::Hatch); break;
        case RangeEvent::Victory:
            sound_->play(Cue::Victory);
            save = true;
            menu(Page::RangeWin);
            break;
        }
    }
    if (save) rangeSave();
}

void Expedition::browsePanorama(int direction)
{
    constexpr int count = DragonCount + RegionCount;
    int scene = titleDragon_ >= 0 ? titleDragon_ : panorama_ + DragonCount;
    scene = (scene + count + direction) % count;
    titleDragon_ = scene < DragonCount ? scene : -1;
    panorama_ = titleDragon_ < 0 ? scene - DragonCount : 0;
    sound_->setDragon(titleDragon_, .05f);
    sound_->play(Cue::Select);
}

void Expedition::rangeTitle()
{
    if (heartCover_) return heartTitle();
    float t = motion_ ? time_ : 0;
    if (titleDragon_ >= 0)
        island_.dragonGallery(range_, t, titleDragon_, false, true, wearing_);
    else
        island_.rangeCover(range_, t, wearing_, panorama_);
    backdrop();
    int cx = 309, y = 44 + int(3 * std::sin(1.7f * t));
    c_.glow(cx, 154, 330, 0x299fcb, 72);
    c_.logo(cx - 214, y, 11, true, true);
    crest(cx, y - 9, Gold);
    for (int sign : { -1, 1 }) {
        int x = cx + 218 * sign, v = y + (sign < 0 ? 42 : 177);
        c_.glow(x, v, 46, Gold, 162);
        c_.sparkle(x, v, 11 + int(4 * std::sin(2 * t + sign)), Ivory);
        c_.line(cx + sign * 151, y + 274, cx + sign * 217, y + 274, Gold);
        c_.sparkle(cx + sign * 149, y + 274, 8, Ivory);
        c_.sparkle(cx + sign * 219, y + 274, 4, Gold);
    }
    c_.text("D R A G O N W A K E", cx, y + 273, 41, Gold, Center, 279, 3);
    auto label = range_.won ? "Explore the restored world" : rangeSaved_ ? "Continue journey" : "Enter world";
    button(Action::RangeBegin, { 77, 375, 464, 72 }, label, Sprite::Head, "Solo");
    button(Action::RangeDuo, { 77, 461, 464, 63 }, "Play together", Sprite::Shield, "Split screen");
    button(Action::RangeGuide, { 77, 538, 464, 57 }, "Field guide", Sprite::Scroll);
    auto small = [&](Action a, int x, Sprite icon, const char* name) {
        auto active = focus_ == int(buttons_.size());
        SDL_Rect area { x, 609, 224, 53 };
        buttons_.push_back({ area, a });
        c_.facet(area, active ? Ivory : 0x486680, active ? 0xff9631 : 0x0e2340, 10);
        c_.facet(inset(area, 2), active ? 0xffef93 : 0x25445d, active ? 0xffb330 : 0x0e1e38, 9);
        icons_.icon(icon, x + 31, 636, 28);
        c_.text(name, x + 58, 634, 31, active ? Ink : Ivory);
    };
    small(Action::Wardrobe, 77, Sprite::Star, "Wardrobe");
    small(Action::Options, 317, Sprite::Gear, "Settings");
    button(Action::RangeLegacy, { 77, 677, 464, 50 }, "Earlier adventures", Sprite::Trophy, "L");
    c_.text("Arrows    Browse       Enter    Select       Q    Quit", cx, 766, 24, Ivory, Center, 461, 2);

    glass(Skyline, 218);
    c_.text(titleDragon_ >= 0 ? Dragons[titleDragon_].name : WonderNames[panorama_],
        Skyline.x + Skyline.w / 2, Skyline.y + 25, 30, Ivory, Center, 225);
    for (int side : { -1, 1 }) {
        int x = Skyline.x + Skyline.w / 2 + side * 141;
        for (int v = -8; v <= 8; ++v)
            c_.fill({ x + side * (4 - std::abs(v)), Skyline.y + 27 + v, 5, 1 }, Gold);
    }
    button(Action::HeartJourney, { 1051, 100, 329, 51 }, "Survival", Sprite::Head, "E");
    auto shortcut = [&](int x, int w, Sprite icon, Action a, const char* name, const char* key) {
        SDL_Rect box { x, 682, w, 65 };
        bool active = focus_ == int(buttons_.size());
        buttons_.push_back({ box, a });
        bool dragon = a == Action::Dragons;
        c_.facet({ x, 687, w, 65 }, Ink, Ink, 13, 138);
        c_.facet(box,
            active       ? Ivory
                : dragon ? Gold
                         : 0x97c6e4,
            active       ? 0xd37a39
                : dragon ? 0xe25731
                         : 0x346193,
            13);
        c_.facet(inset(box, 2),
            active       ? 0xfff398
                : dragon ? 0xac3845
                         : 0x1c4065,
            active       ? 0xffb335
                : dragon ? 0x541c3d
                         : 0x081831,
            11);
        icons_.icon(icon, x + 27, 715, 29);
        c_.text(name, x + 48, 713, 30, active ? Ink : Ivory, Left, w - 103);
        c_.facet({ x + w - 44, 697, 31, 35 },
            active       ? 0xffc456
                : dragon ? 0xcc6251
                         : 0x345880,
            active       ? 0xff9c26
                : dragon ? 0x742041
                         : 0x153452,
            7);
        c_.text(key, x + w - 29, 714, 26, active ? Ink : dragon ? Gold : Aqua, Center);
    };
    shortcut(569, 212, Sprite::Trophy, Action::Dragons, "Dragons", "K");
    shortcut(793, 203, Sprite::Star, Action::Wonders, "Wonders", "O");
    shortcut(1008, 209, Sprite::Note, Action::Songs, "Sky trails", "J");
    shortcut(1229, 174, Sprite::Wood, Action::HavenMenu, "Haven", "C");
    std::string progress = rangeSaved_ ? num(range_.cubs()) + " cubs       " + num(range_.songs())
            + " bonds       " + num(range_.freedDragons()) + " dragons"
                                       : "Four dragons are bound to the storm. Break their seals.";
    glass({ 690, 756, 584, 39 }, 191);
    c_.text(progress, 982, 774, 26, Ivory, Center, 552, 1);
}

void Expedition::rangeHud(int i)
{
    auto& g = range_;
    auto& s = g.snakes[i];
    bool split = g.players == 2;
    int w = ScreenW / g.players, left = i * w, mid = left + w / 2;
    SDL_Rect clip { left, 0, w, ScreenH };
    c_.clip(&clip);
    auto tint = i ? Rose : Aqua;
    auto region = g.region(i);
    int town = g.town(i);
    bool boss = g.bossActive() && rangeDistance(s.p, g.boss) <= 80;
    std::string area = town >= 0 ? CityNames[town] : Planets[region].name;
    if (split) area = (i ? "P2   " : "P1   ") + area;
    int hpW = split ? 293 : 322;
    glass({ left + 18, 19, hpW, 103 }, 218);
    c_.text(area, left + 36, 45, 30, tint, Left, hpW - 120);
    icons_.icon(Sprite::Star, left + hpW - 72, 44, 23);
    c_.text(num(g.dust), left + hpW - 3, 44, 28, Gold, Right, 52);
    for (int k = 0; k < g.maxHp(); ++k) {
        int x = left + 44 + k * (split ? 21 : 23);
        c_.circle(x, 78, 10, Ink);
        if (k < s.hp) icons_.icon(Sprite::Heart, x, 78, 21);
    }
    c_.fill({ left + 36, 100, hpW - 36, 7 }, Ink);
    c_.fill({ left + 36, 100, int((hpW - 36) * s.energy / 100), 7 }, s.tired ? Coral : tint);

    auto aim = boss ? g.boss : s.target.p;
    auto delta = rangeDelta(s.p, aim);
    float gap = rangeDistance(s.p, aim);
    float bearing = std::atan2(delta.x, -delta.z) - rangeYaw_[i] - rangeLook_;
    int bx = split ? left + 325 : mid - 212, bw = split ? 375 : 424;
    glass({ bx, 19, bw, 79 }, 217);
    auto arrow = [&](int x, int y, float a, Color color) {
        auto line = [&](float u, float v, float w, float h) {
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy)
                    c_.line(x + dx + int(u * std::cos(a) - v * std::sin(a)),
                        y + dy + int(u * std::sin(a) + v * std::cos(a)),
                        x + dx + int(w * std::cos(a) - h * std::sin(a)),
                        y + dy + int(w * std::sin(a) + h * std::cos(a)), color);
        };
        line(0, -12, 0, 11);
        line(0, -12, -10, 1);
        line(0, -12, 10, 1);
    };
    bool wonder
        = s.target.kind == RangeGoal::Pin && rangeDistance(s.target.p, lookoutAt(s.target.region)) < 10;
    c_.circle(bx + 38, 57, 23, Ink);
    if (wonder && s.arrived && !boss)
        c_.sparkle(bx + 38, 57, 16, Aqua);
    else
        arrow(bx + 38, 57, bearing, Gold);
    c_.text(wonder && s.arrived && !boss ? "Here" : metres(gap), bx + bw - 20, 42, 27, Ivory, Right, 85);
    if (boss) {
        c_.text("Thornwing    " + num(g.bossHp) + " / 6", bx + 75, 42, 30, Coral, Left, bw - 173);
        auto tip = g.bossTimer < 1.1f ? "Shockwave!    Fly or pulse"
            : g.inPulse(i, g.boss)    ? "Pulse now to break a chain"
                                      : "Close in on Thornwing";
        c_.text(tip, bx + 75, 73, 25, Ivory, Left, bw - 92);
    } else if (s.target.kind == RangeGoal::Song) {
        auto time = s.target.index ? songTime(int(s.race * 100)) : "Start";
        c_.text(destination(s.target), bx + 75, 42, 30, Aqua, Left, bw - 173);
        c_.text(time + "     Gold   " + songTime(goldTime(s.target.region)), bx + 75, 73, 24, Gold, Left,
            bw - 89);
    } else {
        c_.text(destination(s.target), bx + 75, 42, 31, Gold, Left, bw - 173);
        std::string progress = wonder
            ? num(std::popcount(g.wonders)) + "/12 wonders     O   Album"
            : num(g.cubs()) + "/36 cubs     " + num(std::popcount(g.beacons)) + "/12 beacons";
        c_.text(progress, bx + 75, 73, 24, Ivory, Left, bw - 92);
    }
    if (!split) {
        int x = ScreenW - 126, y = 122;
        c_.circle(x, y, 96, Ink, 208);
        c_.circle(x, y, 91, Line);
        c_.circle(x, y, 89, 0x0d2336);
        for (int j = 1; j < 4; ++j)
            for (int b = 0; b < 48; ++b) {
                float a = Pi * b / 24;
                c_.circle(x + int(24 * j * std::cos(a)), y + int(24 * j * std::sin(a)), 1, 0x6695a4, 132);
            }
        auto dotOnMap = [&](Vec3 p, Color tone, int size, bool clamp = false) {
            auto d = rangeDelta(s.p, p);
            float scale = .16f, radius = rangeDistance(s.p, p) * scale;
            if (radius > 81 && !clamp) return;
            if (radius > 81) scale *= 81 / radius;
            int u = x + int(d.x * scale), v = y + int(d.z * scale);
            c_.circle(u, v, size + 2, Ink);
            c_.circle(u, v, size, tone);
        };
        for (int j = 0; j < RegionCount; ++j) {
            dotOnMap(cityAt(j), Lime, 5);
            dotOnMap(lookoutAt(j), g.wonders & (1u << j) ? Aqua : Gold, 4);
            dotOnMap(beaconAt(j), g.beacons & (1u << j) ? Lime : 0xca8fff, 4);
            for (int k = 0; k < 3; ++k)
                if (!(g.rescued[j] & (1u << k))) dotOnMap(nestAt(j, k), Ivory, 4);
        }
        for (auto& h : g.hunters)
            if (!h.respawn) dotOnMap(h.p, Coral, 3);
        dotOnMap(Haven, Rose, 6);
        if (s.target.kind == RangeGoal::Song)
            for (int j = s.target.index + 1; j < GateCount; ++j)
                dotOnMap(songGate(s.target.region, j), Aqua, 4);
        dotOnMap(s.target.p, Gold, 6, true);
        arrow(x, y, s.yaw, Aqua);
        c_.text("N", x, y - 81, 20, Ivory, Center, 30, 1);
        glass({ x - 90, y + 98, 180, 36 }, 202);
        c_.text("G    World map", x, y + 115, 24, Ivory, Center, 150);
    }
    // Collapse the control reference once the journey starts. Keep the
    // middle of the image clear for the snake, landmarks and low flight.
    int bottom = g.started ? 757 : 686;
    int card = split ? 157 : 208;
    glass({ left + 18, bottom - 34, card, 68 }, 218);
    auto speed = s.lift > CruiseHeight ? "Altitude   " + num(int(s.lift)) + " m"
        : g.dragonFlying(i)            ? Dragons[g.dragonForm[i]].name
        : s.lift > 1                   ? "Flying"
        : landWater(s.p.x, s.p.z)      ? "Swimming"
                                       : "Ground";
    c_.text(speed, left + 18 + card / 2, bottom - 14, 24, tint, Center, card - 20);
    c_.text(num(int(std::round(s.speed))) + " m/s", left + 18 + card / 2, bottom + 11, 27, Ivory, Center);
    int powers = split ? 208 : 276;
    int edge = left + w - 18 - powers;
    glass({ edge, bottom - 34, powers, 68 }, 218);
    for (int slot = 0; slot < 2; ++slot) {
        int center = edge + (2 * slot + 1) * powers / 4;
        float cooldown = slot ? s.cooldown : s.recharge;
        float total = slot ? g.pulseDelay(i) : g.dashDelay(i);
        const char* label = slot ? (i ? ",   Pulse" : "X   Pulse") : "Shift   Dash";
        if (slot && g.dragonFlying(i)) label = i ? ",   Breath" : "X   Breath";
        c_.text(label, center, bottom - 15, 24, tint, Center, powers / 2 - 14);
        auto state = !slot && s.dash ? "Dashing" : cooldown ? num(int(std::ceil(cooldown))) + " s" : "Ready";
        c_.text(state, center, bottom + 8, 23, cooldown ? Mist : Gold, Center);
        int width = powers / 2 - 30;
        c_.fill({ center - width / 2, bottom + 24, width, 3 }, Ink);
        c_.fill({ center - width / 2, bottom + 24, int(width * (1 - clamp01(cooldown / total))), 3 },
            cooldown ? tint : Gold);
    }
    std::string hint;
    if (s.down)
        hint = "Recovering    " + num(int(std::ceil(s.down))) + " s";
    else if (s.tired)
        hint = "Rest to recover energy";
    else if (s.target.kind == RangeGoal::Song)
        hint = rangeKeys_[i].guide ? (s.target.index ? "Chase the gold time!" : "Flying to the first gate")
                                   : (i ? "Hold . for flight assist" : "Hold E for flight assist");
    else if (rangeDistance(s.p, lookoutAt(g.region(i))) <= 17)
        hint = i ? "Hold /   Ride the updraft" : "Hold Space   Ride the updraft";
    else if (s.lift > CruiseHeight)
        hint = i ? "Release / to descend" : "Release Space to descend";
    else if (rangeDistance(s.p, Haven) < 70)
        hint = "C    Build Haven";
    else if (town >= 0) {
        hint = i ? "R    Visit workshop" : "T    Visit workshop";
        for (const auto& dragon : Dragons)
            if (town == dragon.region)
                hint = std::string(i ? "R    Shop    K    " : "T    Shop    K    ") + dragon.name;
    } else if (!g.started || (!rangeKeys_[i].guide && g.cubs() < 2))
        hint = i ? "Hold . to follow the trail" : "Hold E to follow the trail";
    else if (rangeKeys_[i].guide)
        hint = "Following    " + destination(s.target);
    else if (s.target.kind == RangeGoal::Pin && rangeDistance(s.target.p, relicAt(s.target.region)) < 10)
        hint = "Fly through the ring";
    if (!hint.empty()) {
        int half = split ? 130 : 224;
        int center = split ? mid - 25 : mid;
        glass({ center - half, bottom - 25, 2 * half, 50 }, 213);
        c_.text(hint, center, bottom - 1, 27, Gold, Center, 2 * half - 21);
    }
    if (g.started) {
        if (!split && hint.empty()) {
            glass({ 494, 733, 452, 49 }, 187);
            hotkey(515, 756, "O", "Wonders");
            hotkey(672, 756, "K", "Dragons");
            hotkey(805, 756, "I", "Help");
        }
        c_.clip(nullptr);
        return;
    }
    glass({ left + 18, 742, w - 36, 51 }, 205);
    if (split) {
        hotkey(left + 35, 766, i ? "Arrows" : "WASD", "Move");
        hotkey(left + 225, 766, i ? "." : "E", "Guide");
        hotkey(left + 367, 766, i ? "/" : "Space", "Fly");
        hotkey(left + 539, 766, "G", "Map");
    } else {
        hotkey(44, 766, "WASD", "Move");
        hotkey(231, 766, "E", "Guide");
        hotkey(366, 766, "Space", "Fly");
        hotkey(537, 766, "Tab", "Target");
        hotkey(702, 766, "T", "City");
        hotkey(838, 766, "O", "Wonders");
        hotkey(1031, 766, "H", "Photo");
        hotkey(1182, 766, "I", "Help");
        hotkey(1290, 766, "Esc", "Pause");
    }
    c_.clip(nullptr);
}

void Expedition::rangeDialog()
{
    auto& g = range_;
    c_.fill({ 0, 0, ScreenW, ScreenH }, 0x031328, 129);
    if (page_ == Page::RangeGuide) {
        glass({ 142, 54, 1156, 703 }, 247);
        c_.text("The Heart Tree", 720, 113, 63, Gold, Center);
        c_.text("Thornwing is trapped in the roots. The cubs know a song that can free him.", 720, 175, 32,
            Ivory, Center);
        c_.text("Rescue three cubs in each region, then visit its beacon. Each song adds a gift.", 720, 214,
            30, Ivory, Center);
        constexpr const char* controls[][3] { { "Steer, sprint and brake", "A D   /   W S", "Arrow keys" },
            { "Follow the trail", "Hold E", "Hold period" },
            { "Fly over hills and water", "Hold Space", "Hold slash" },
            { "Pulse against hunters", "X", "Comma" }, { "Change destination", "Tab", "Enter" },
            { "Find a city or upgrade", "T", "R" } };
        c_.text("PLAYER 1", 818, 278, 26, Aqua, Center);
        c_.text("PLAYER 2", 1106, 278, 26, Rose, Center);
        for (int j = 0; j < 6; ++j) {
            int y = 326 + 46 * j;
            c_.fill({ 230, y - 23, 980, 1 }, Line, 180);
            c_.text(controls[j][0], 235, y, 30, Ivory);
            c_.text(controls[j][1], 818, y, 30, Aqua, Center);
            c_.text(controls[j][2], 1106, y, 30, Rose, Center);
        }
        c_.text("G   Map     J   Sky trails     C   Haven     Shift   Dash     F5   Save     H   Photo", 720,
            600, 27, Gold, Center);
        c_.text("K   Dragons     O   Wonders     U   Hide display     [  ]   Title scene", 720, 635, 27, Aqua,
            Center);
        button(Action::RangeBack, { 544, 663, 352, 59 }, "Back", Sprite::Head, "Esc");
    } else if (page_ == Page::RangePause) {
        glass({ 446, 107, 548, 596 }, 244);
        c_.text("Journey paused", 720, 165, 53, Gold, Center);
        c_.text(std::string(Planets[g.region(0)].name) + "     /     " + num(g.cubs()) + " cubs rescued", 720,
            215, 29, Ivory, Center);
        button(Action::RangeResume, { 490, 260, 460, 62 }, "Resume", Sprite::Head, "Esc");
        button(Action::RangeMap, { 490, 336, 460, 62 }, "World map", Sprite::Star, "G");
        button(Action::RangeGuide, { 490, 412, 460, 62 }, "Field guide", Sprite::Scroll);
        button(Action::Options, { 490, 488, 460, 62 }, "Settings", Sprite::Gear);
        button(Action::RangeHome, { 490, 564, 460, 62 }, "Save and leave", Sprite::Shield);
        c_.text(rangeError_ || rangeCorrupt_ ? "Progress is in memory only" : "Progress saved", 720, 663, 26,
            Mist, Center);
    } else if (page_ == Page::RangeShop) {
        glass({ 412, 86, 616, 636 }, 244);
        c_.text(CityNames[g.town(shopPlayer_)], 720, 151, 55, Gold, Center);
        c_.text("Shared upgrades     /     " + num(g.dust) + " stardust", 720, 206, 31, Aqua, Center);
        for (int j = 0; j < 3; ++j) {
            auto price = g.level[j] == 3 ? "Maximum" : num(g.price(j)) + " dust";
            button(Action::RangeBuy, { 456, 246 + 113 * j, 528, 62 }, upgrades[j], Sprite::Star, price);
            for (int k = 0; k < 3; ++k)
                c_.fill({ 478 + 39 * k, 328 + 113 * j, 32, 6 }, k < g.level[j] ? Gold : Line);
            c_.text(effects[j], 604, 330 + 113 * j, 24, Ivory, Left, 363);
        }
        button(Action::RangeBack, { 456, 608, 528, 60 }, "Back to the world", Sprite::Head, "Esc");
    } else {
        glass({ 221, 207, 998, 390 }, 242);
        c_.text("The thirteenth voice", 720, 275, 68, Gold, Center);
        c_.text(
            "The last chain snaps. Twelve songs ring out across the valley.", 720, 352, 34, Ivory, Center);
        c_.text("Thornwing adds a note of his own. For the first time, the tree blooms.", 720, 398, 31, Ivory,
            Center);
        c_.text("All twelve beacons are lit. The world stays open.", 720, 455, 28, Aqua, Center);
        button(Action::RangeResume, { 498, 499, 444, 63 }, "Keep exploring", Sprite::Star);
    }
}

void Expedition::rangeRender()
{
    buttons_.clear();
    auto t = motion_ ? time_ : 0;
    constexpr float zooms[] = { .77f, 1.f, 1.41f };
    if (page_ == Page::RangeDragons)
        dragonRender();
    else if (page_ == Page::RangeConcert)
        concertMenu();
    else if (page_ == Page::RangeSongs)
        songMenu();
    else if (page_ == Page::RangeHaven)
        havenMenu();
    else if (page_ == Page::RangeMap)
        rangeChart();
    else if (page_ == Page::RangeTitle)
        rangeTitle();
    else if (page_ == Page::RangePhoto || page_ == Page::RangeWonders)
        studioRender();
    else {
        if (page_ == Page::RangeGuide && guideFrom_ == Page::RangeTitle)
            island_.rangeCover(range_, t, wearing_, panorama_);
        else {
            for (int i = 0; i < range_.players; ++i) {
                island_.rangeScene(range_, t, wearing_, i, rangeYaw_[i] + rangeLook_, zooms[zoom_]);
                if (page_ == Page::RangePlay && showRangeHud_) rangeHud(i);
            }
            if (range_.players == 2) c_.fill({ 718, 0, 4, ScreenH }, Ink);
        }
        if (page_ != Page::RangePlay) rangeDialog();
    }
    if (page_ == Page::RangeTitle && heartCover_) return;
    if (page_ == Page::RangePlay && !showRangeHud_ && !rangeCorrupt_ && !rangeError_) return;
    std::string banner = rangeCorrupt_ ? "Unreadable world save. Progress will stay in memory."
        : rangeError_                  ? "Could not save this journey."
        : clock_ < until_ && page_ != Page::RangeDragons ? notice_
                                                         : "";
    if (!banner.empty()) {
        int y = page_ == Page::RangeDragons                              ? 137
            : page_ == Page::RangePlay                                   ? 141
            : page_ == Page::RangeTitle                                  ? 579
            : (page_ == Page::RangeWonders || page_ == Page::RangePhoto) ? 131
            : (page_ == Page::RangeHaven || page_ == Page::RangeSongs)   ? 539
                                                                         : 57;
        glass({ 410, y - 24, 620, 48 }, 237);
        c_.text(banner, 720, y, 28, rangeError_ || rangeCorrupt_ ? Coral : Gold, Center, 598);
    }
}
} // namespace snakecraft::wild
