#include "Expedition.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
constexpr SDL_Rect Back { 38, 32, 175, 54 }, Finale { 1100, 32, 302, 54 };
constexpr SDL_Rect TrackHome { 945, 575, 440, 90 };
constexpr SDL_Rect Solo { 66, 435, 136, 53 }, Duo { 212, 435, 136, 53 }, Gentle { 358, 435, 249, 53 };
constexpr SDL_Rect Launch { 66, 506, 541, 68 }, Wear { 66, 592, 374, 54 }, PilotChoice { 451, 592, 156, 54 };
constexpr SDL_Rect Resume { 521, 344, 398, 68 }, Retry { 521, 427, 398, 60 },
    BookButton { 521, 502, 398, 60 };
constexpr SDL_Rect PauseFlight { 1220, 33, 186, 58 };
constexpr SDL_Rect chapter(int k)
{
    return { 38 + k * 344, 697, 332, 79 };
}
constexpr SDL_Rect pilotPanel(int i)
{
    return { i ? 1020 : 26, 709, 394, 82 };
}
std::string figure(int i)
{
    return std::to_string(i);
}
}
void Expedition::openDragons()
{
    dragonFrom_ = page_;
    dragonStage_ = DragonStage::Gallery;
    dragonPilot_ = page_ == Page::RangeMap ? std::min(chartPlayer_, range_.players - 1) : 0;
    dragonKind_ = std::max(0, titleDragon_);
    dragonParty_ = range_.players;
    if (page_ != Page::RangeTitle) {
        if (range_.dragonForm[dragonPilot_] >= 0) dragonKind_ = range_.dragonForm[dragonPilot_];
        int region = page_ == Page::RangeMap ? chartRegion_ : range_.region(dragonPilot_);
        for (int k = 0; k < DragonCount; ++k) {
            if (region == Dragons[k].region) dragonKind_ = k;
        }
        if (page_ != Page::RangeMap)
            for (int k = 0; k < DragonCount; ++k)
                if (range_.atRoost(k)) {
                    dragonKind_ = k;
                    if (range_.town(dragonPilot_) == Dragons[k].region) break;
                }
    }
    dragonClock_ = 0;
    until_ = 0;
    menu(Page::RangeDragons);
    sound_->setPaused(false);
    sound_->setDragon(dragonKind_, .05f);
    sound_->play(Cue::DragonCall);
}
void Expedition::dragonSound()
{
    std::array<bool, static_cast<int>(ClashCue::Loss) + 1> played { };
    for (auto& fx : flight_.effects) {
        if (fx.sounded) continue;
        fx.sounded = true;
        auto index = static_cast<int>(fx.cue);
        if (played[index]) continue;
        played[index] = true;
        switch (fx.cue) {
        case ClashCue::Shield: sound_->play(Cue::Shield); break;
        case ClashCue::Bolt: sound_->play(Cue::DragonHit); break;
        case ClashCue::Counter: sound_->play(Cue::DragonDodge); break;
        case ClashCue::Win: sound_->play(Cue::DragonFree); break;
        case ClashCue::Loss: sound_->play(Cue::Over); break;
        case ClashCue::Star: sound_->play(Cue::Star); break;
        case ClashCue::Heart: sound_->play(Cue::Gold); break;
        case ClashCue::Impact: sound_->play(Cue::Hurt); break;
        }
    }
}
void Expedition::dragonAdvance(float seconds)
{
    if (dragonStage_ == DragonStage::Pause) return;
    if (motion_) dragonClock_ += seconds;
    if (dragonStage_ != DragonStage::Battle) return;
    flight_.step(seconds);
    dragonSound();
    sound_->setDragon(dragonKind_, .33f + .67f * flight_.progress());
    if (!flight_.done()) return;
    dragonStage_ = DragonStage::Result;
    sound_->setDragon(dragonKind_, .12f);
    if (flight_.won()) {
        dragonRescuedAt_ = dragonClock_;
        dragonAward_ = range_.completeFlight(flight_);
        rangeSave();
    }
}
void Expedition::dragonKey(SDL_Keycode k)
{
    using enum DragonStage;
    bool enter = k == SDLK_RETURN || k == SDLK_KP_ENTER;
    auto begin = [&] {
        dragonStage_ = Battle;
        dragonAward_ = 0;
        flight_.begin(dragonKind_, dragonParty_, dragonAssist_);
        if (range_.atRoost(dragonKind_))
            for (int i = 0; i < flight_.players; ++i)
                flight_.pilots[i].charge = 1;
        sound_->setPaused(false);
        sound_->setDragon(dragonKind_, .33f);
        sound_->play(Cue::DragonCall);
    };
    if (dragonStage_ == Battle) {
        if (k == SDLK_ESCAPE || k == SDLK_p) {
            dragonStage_ = Pause;
            sound_->setPaused(true);
        } else if (k == SDLK_a || k == SDLK_d)
            flight_.steer(0, k == SDLK_a ? -1 : 1);
        else if (k == SDLK_LEFT || k == SDLK_RIGHT)
            flight_.steer(flight_.players - 1, k == SDLK_LEFT ? -1 : 1);
        else if (k == SDLK_x || k == SDLK_COMMA || k == SDLK_SPACE) {
            if (flight_.pulse(k == SDLK_COMMA ? flight_.players - 1 : 0)) dragonAdvance(0);
        }
        return;
    }
    if (dragonStage_ == Pause && (enter || k == SDLK_ESCAPE || k == SDLK_p)) {
        dragonStage_ = Battle;
        sound_->setPaused(false);
        return;
    }
    if (k == SDLK_ESCAPE || k == SDLK_k) {
        if (dragonStage_ == Gallery) return menu(dragonFrom_);
        dragonStage_ = Gallery;
        sound_->setPaused(false);
        sound_->setDragon(dragonKind_, .05f);
        return;
    }
    if (dragonStage_ == Reunion) return;
    if (k == SDLK_r && (dragonStage_ == Pause || dragonStage_ == Result)) return begin();
    if (dragonStage_ == Pause) return;
    if (k == SDLK_v && range_.freedDragons() == DragonCount) {
        dragonStage_ = Reunion;
        dragonClock_ = 0;
        sound_->setDragon(dragonKind_, .67f);
        sound_->play(Cue::DragonFree);
        return;
    }
    if (k == SDLK_t) {
        if (dragonFrom_ == Page::RangeTitle)
            rangeAction(dragonParty_ == 2 ? Action::RangeDuo : Action::RangeBegin);
        else
            menu(Page::RangePlay);
        auto player = std::min(dragonPilot_, range_.players - 1);
        auto zone = Dragons[dragonKind_].region;
        range_.towardTown(player, zone);
        showRangeHud_ = true;
        notify(std::string(player ? "Hold . for " : "Hold E for ") + CityNames[zone]);
        sound_->play(Cue::Select);
        return;
    }
    if (enter && (dragonStage_ == Gallery || !flight_.won())) return begin();
    if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_n || enter) {
        dragonKind_ = (dragonKind_ + (k == SDLK_LEFT ? DragonCount - 1 : 1)) % DragonCount;
        dragonStage_ = Gallery;
        sound_->setDragon(dragonKind_, .05f);
    } else if (k == SDLK_TAB)
        dragonPilot_ = 1 - dragonPilot_;
    else if (k == SDLK_e) {
        if (!range_.equipDragon(
                dragonPilot_, range_.dragonForm[dragonPilot_] == dragonKind_ ? -1 : dragonKind_))
            return sound_->play(Cue::Error);
        sound_->play(Cue::Evolve);
        return rangeSave();
    } else if (dragonStage_ == Gallery && (k == SDLK_1 || k == SDLK_2))
        dragonParty_ = k == SDLK_1 ? 1 : 2;
    else if (dragonStage_ == Gallery && k == SDLK_h)
        dragonAssist_ = !dragonAssist_;
    else
        return;
    sound_->play(Cue::Select);
}
void Expedition::dragonClick(SDL_Point point)
{
    using enum DragonStage;
    auto inside = [&](SDL_Rect r) { return SDL_PointInRect(&point, &r); };
    if (dragonStage_ == Battle) {
        if (inside(PauseFlight)) return dragonKey(SDLK_ESCAPE);
        for (int i = 0; i < flight_.players; ++i)
            if (inside(pilotPanel(i))) return dragonKey(i ? SDLK_COMMA : SDLK_x);
        int lane = island_.dragonLane(point);
        flight_.steer(0, lane - flight_.pilots[0].lane);
        return;
    }
    if (dragonStage_ == Pause) {
        if (inside(Resume))
            dragonKey(SDLK_RETURN);
        else if (inside(Retry))
            dragonKey(SDLK_r);
        else if (inside(BookButton))
            dragonKey(SDLK_k);
        return;
    }
    if (inside(Back)) return dragonKey(SDLK_ESCAPE);
    if (dragonStage_ == Reunion) return;
    if (inside(TrackHome)) return dragonKey(SDLK_t);
    if (inside(Finale) && range_.freedDragons() == DragonCount) return dragonKey(SDLK_v);
    if (inside(Launch)) return dragonKey(SDLK_RETURN);
    if (inside(PilotChoice)) return dragonKey(SDLK_TAB);
    if (inside(Wear)) return dragonKey(SDLK_e);
    for (int k = 0; k < DragonCount; ++k)
        if (inside(chapter(k))) {
            dragonKind_ = (k + DragonCount - 1) % DragonCount;
            return dragonKey(SDLK_RIGHT);
        }
    if (dragonStage_ == Result) {
        if (inside(Gentle)) dragonKey(SDLK_r);
    } else {
        if (inside(Solo)) dragonKey(SDLK_1);
        if (inside(Duo)) dragonKey(SDLK_2);
        if (inside(Gentle)) dragonKey(SDLK_h);
    }
}
void Expedition::dragonRender()
{
    using enum DragonStage;
    const auto& d = Dragons[dragonKind_];
    auto chip = [&](SDL_Rect r, const std::string& label, bool lit = false, Color color = Ivory) {
        if (lit) {
            c_.facet(r, 0xffea99, 0xffb134, 10);
            c_.fill({ r.x + 10, r.y + 2, r.w - 20, 2 }, Ivory);
        } else
            glass(r, 229);
        c_.text(label, r.x + r.w / 2, r.y + r.h / 2 - 1, lit ? 32 : 28, lit ? Ink : color, Center, r.w - 22);
    };
    float t = motion_ ? dragonClock_ : 0;
    if (dragonStage_ == Battle || dragonStage_ == Pause) {
        auto& f = flight_;
        island_.dragonBattle(range_, f, t, wearing_, motion_);
        glass({ 26, 25, 314, 78 }, 216);
        c_.text(f.players == 2 ? "Shared hearts" : "Hearts", 48, 45, 25, f.impact > 0 ? Coral : Ivory);
        int spacing = std::min(38, 272 / f.maxLife);
        for (int i = 0; i < f.maxLife; ++i) {
            int x = 58 + i * spacing;
            if (i < f.life)
                icons_.icon(Sprite::Heart, x, 78, spacing);
            else
                c_.circle(x, 78, 8, Line);
        }
        glass({ 461, 18, 518, 85 }, 227);
        c_.text(d.name, 492, 48, 39, d.color, Left, 264);
        c_.text(figure(f.seals) + (f.seals == 1 ? " seal" : " seals"), 951, 47, 29, Ivory, Right);
        int step = 460 / f.goal;
        for (int i = 0; i < f.goal; ++i) {
            auto col = i < f.seals ? d.color : Slate;
            c_.facet({ 720 - step * f.goal / 2 + i * step, 74, step - 3, 13 }, col, col, 3);
        }
        chip(PauseFlight, "Esc   Pause");
        glass({ 1045, 33, 165, 58 }, 223);
        c_.text(figure(int(std::ceil(DragonFlight::Limit - f.time))) + " s", 1127, 60, 37,
            f.time >= 50 ? Coral : Gold, Center);
        for (int i = 0; i < f.players; ++i) {
            const auto& p = f.pilots[i];
            auto panel = pilotPanel(i);
            glass(panel, 231);
            int x = panel.x;
            auto color = i ? 0xff89d5 : Aqua;
            c_.text(i ? "P2   Arrows" : "P1   A / D", x + 18, 735, 28, color);
            c_.text(i ? "Comma   Pulse" : "X   Pulse", x + 18, 767, 27, p.reload > 0 ? Mist : Ivory);
            for (int j = 0; j < 3; ++j) {
                int u = x + 214 + j * 46;
                if (j < p.charge)
                    icons_.icon(Sprite::Star, u, 737, 40);
                else
                    c_.circle(u, 737, 12, Line);
            }
            c_.fill({ x + 192, 760, 146, 11 }, Line);
            c_.fill({ x + 192, 760, int(146 * clamp01(1 - p.reload / 2.6f)), 11 }, color);
            icons_.icon(Sprite::Shield, x + 361, 747, p.shield > 0 ? 48 : 32);
        }
        std::string hint
            = f.assist ? "Catch stars to fire automatically" : "Catch stars, then pulse to break seals";
        if (f.time > 4 && f.time < 10)
            hint = "Pulse just before a spike to reflect it";
        else if (f.time >= 10)
            hint = d.warning;
        for (auto it = f.effects.rbegin(); it != f.effects.rend(); ++it) {
            if (it->age > .76f) continue;
            if (it->cue == ClashCue::Counter) {
                hint = "Reflected!   One seal broken";
                break;
            }
            if (it->cue == ClashCue::Heart) {
                hint = "Heart restored";
                break;
            }
        }
        glass({ 435, 739, 570, 52 }, 215);
        c_.text(hint, 720, 763, 28, Ivory, Center, 548);
        if (dragonStage_ == Pause) {
            c_.fill({ 0, 0, ScreenW, ScreenH }, Ink, 143);
            glass({ 449, 204, 542, 412 }, 245);
            c_.text("Flight paused", 720, 275, 57, Gold, Center);
            chip(Resume, "Enter   Resume", true);
            chip(Retry, "R   Retry");
            chip(BookButton, "K   Dragons");
        }
        return;
    }
    island_.dragonGallery(range_, t, dragonKind_, dragonStage_ == Reunion, false, wearing_);
    chip(Back, dragonStage_ == Gallery ? "Esc   Back" : "Esc   Book");
    if (dragonStage_ == Reunion) {
        glass({ 245, 627, 950, 138 }, 219);
        c_.text("The sky remembers", 720, 669, 53, Gold, Center);
        c_.text(
            "For the first time in a hundred winters, all four come home.", 720, 724, 32, Ivory, Center, 902);
        return;
    }
    bool result = dragonStage_ == Result, won = result && flight_.won();
    if (won && motion_ && t - dragonRescuedAt_ < 1.75f) {
        // Each shard sweeps out from the broken collar as the keeper takes flight.
        float u = (t - dragonRescuedAt_) / 1.75f;
        for (int j = 0; j < 58; ++j) {
            float angle = j * Pi * 2 / 58 + u * .64f;
            float radius = (1 - (1 - u) * (1 - u)) * (210 + (47 * j) % 330);
            int x = 1078 + int(radius * std::cos(angle));
            int y = 370 + int(.72f * radius * std::sin(angle) + u * u * 96);
            if (x < 655 || x >= ScreenW || y < 0 || y > 680) continue;
            auto hue = j % 2 ? Gold : d.color;
            c_.glow(x, y, 29, hue, int(118 * (1 - u)));
            c_.sparkle(x, y, 1 + int((1 - u) * (6 + j % 14)), hue);
        }
    }
    bool bound = range_.dragonStars[dragonKind_] == 0;
    glass(TrackHome, 221);
    bool roost = range_.atRoost(dragonKind_);
    c_.text("T    Track " + std::string(CityNames[d.region]), 1165, 602, 31, Ivory, Center, 410);
    c_.text(roost ? "Home skies! Start with a star" : "Start here for an extra star", 1165, 638, 26,
        roost ? Lime : d.color, Center, 410);
    if (range_.freedDragons() == DragonCount) chip(Finale, "V   Reunion", true);
    glass({ 38, 104, 597, 566 }, 238);
    c_.fill({ 62, 105, 549, 3 }, d.color);
    c_.text("DRAGONWAKE    /    " + figure(dragonKind_ + 1) + " OF 4", 68, 141, 25, Gold);
    c_.text(CityNames[d.region], 606, 141, 26, d.color, Right, 202);
    c_.text(result ? (won ? std::string(d.name) + " is free!" : "Try again") : d.name, 65, 199, 73, Ivory,
        Left, 550);
    c_.text(result ? (won ? d.ending
                             : flight_.life ? "The seals held until nightfall."
                                            : "Out of hearts. Watch for green crosses.")
                   : d.title,
        68, 254, 32, d.color, Left, 537);
    c_.fill({ 68, 281, 534, 2 }, Line);
    if (result) {
        c_.text(figure(flight_.goal - flight_.seals) + " of " + figure(flight_.goal) + " seals broken   /   "
                + figure(int(std::ceil(flight_.time))) + " s",
            68, 314, 30, Ivory);
        c_.text(figure(flight_.deflected) + " reflected    +" + figure(dragonAward_) + " dust", 68, 357, 30,
            Gold);
        for (int j = 0; j < 3; ++j) {
            if (j < flight_.medals())
                icons_.icon(Sprite::Star, 479 + 49 * j, 350, 47);
            else
                c_.circle(479 + 49 * j, 350, 12, Slate);
        }
        c_.text(won ? d.gift : "Collect stars, then pulse with X.", 68, 400, 30, Aqua, Left, 528);
        c_.text(
            flight_.assist ? "Gentle flight" : "Full hearts  /  36s or less", 68, 461, 25, Mist, Left, 272);
        chip(Gentle, "R   Replay");
    } else {
        c_.text(d.story, 68, 310, 28, Ivory, Left, 536);
        c_.text(d.gift, 68, 354, 28, Aqua, Left, 536);
        c_.text(dragonAssist_ ? "Slower waves, extra hearts, auto fire. One medal."
                              : "Steer to stars. Pulse to break the seals.",
            68, 402, 27, Mist, Left, 536);
        chip(Solo, "1   Solo", dragonParty_ == 1);
        chip(Duo, "2   Duo", dragonParty_ == 2);
        chip(Gentle, dragonAssist_ ? "H   Gentle" : "H   Standard", false, dragonAssist_ ? Lime : Aqua);
    }
    chip(Launch,
        result      ? (won ? "Enter    Next dragon" : "Enter    Try again")
            : bound ? "Enter    Free " + std::string(d.name)
                    : "Enter    Fly again",
        true);
    bool equipped = range_.dragonForm[dragonPilot_] == dragonKind_;
    chip(Wear,
        bound          ? "Win to unlock flight form"
            : equipped ? "E   Unequip " + std::string(d.name)
                       : "E   Equip " + std::string(d.name),
        false,
        bound          ? Mist
            : equipped ? Lime
                       : Aqua);
    chip(PilotChoice, "Tab   P" + figure(dragonPilot_ + 1));
    for (int k = 0; k < DragonCount; ++k) {
        auto r = chapter(k);
        const auto& entry = Dragons[k];
        bool selected = k == dragonKind_;
        glass(r, selected ? 252 : 213);
        if (selected) c_.fill({ r.x + 10, r.y + 1, r.w - 20, 4 }, entry.color);
        int x = r.x + 24;
        c_.text(entry.name, x, r.y + 38, 34, selected ? entry.color : Ivory, Left, 166);
        for (int j = 0; j < 3; ++j) {
            int u = x + 189 + j * 37;
            if (j < range_.dragonStars[k])
                icons_.icon(Sprite::Star, u, r.y + 39, 34);
            else
                c_.sparkle(u, r.y + 39, 9, selected ? entry.color : Line);
        }
    }
}
} // namespace snakecraft::wild
