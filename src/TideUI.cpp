#include "Expedition.hpp"

#include <bit>
#include <cstdio>

namespace snakecraft::wild {
namespace {
using enum Align;
constexpr Color Pearl = 0xffadea;
struct Tale {
    const char *speaker, *first, *second, *task;
};
constexpr Tale Openings[] { { "Tavi   /   Last light",
                                "Nori said to look for a snake with a hole in its scarf. Is that you?",
                                "I went to fetch my sisters. When we turned round, our whole town was gone.",
                                "Find the three hatchlings. Lead them through the reef arch." },
    { "Fig   /   The royal mailboat",
        "The Wren used to bring our post. That's our front door bell on her mast.",
        "And the baker's bell. And the school bell. Why would anyone take them?",
        "Send a sonar pulse near each bell. Watch out for jellyfish." },
    { "Tavi   /   A moving island", "Bellhaven grew on a sleeping manta. The bells kept her awake for years.",
        "Grandad took them down so she could rest. Now she needs a way home.",
        "Choose a current. Swim through the rings to guide her home." } };
constexpr Tale Endings[] { { "Violet   /   Under the arch",
                               "Look at this. A brass key with a crescent on it. Grandad's boat!",
                               "He always said he'd fish the moon out of the sea for us.",
                               "A trail of brass filings leads to the wreck of the Wren." },
    { "Grandad   /   A note inside the last bell",
        "My dears, I owe you a moon. I caught something else instead.",
        "Follow the lights. I'll be on the porch, keeping the kettle warm.",
        "A shadow the size of a town stirs beneath the sand." },
    { "The low road   /   A thousand small moons",
        "The manta brushes the sand. A thousand pearls wink on beneath her.",
        "Grandad has set the table for five. He saved you the seat by the window.",
        "Moonfin unlocked. Press J in Survival to call Tavi or send her home." },
    { "The high road   /   A moon for the mantelpiece",
        "At the surface, Grandad fills a teacup with the moon's reflection.",
        "Tavi takes it in both flippers. All the way home, she doesn't spill a drop.",
        "Moonfin unlocked. Press J in Survival to call Tavi or send her home." } };

std::string diveTime(int ticks)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d:%02d.%02d", ticks / 6000, ticks / 100 % 60, ticks % 100);
    return buffer;
}
std::string number(int n)
{
    return std::to_string(n);
}
std::string apples(int count)
{
    return number(count) + (count == 1 ? " apple" : " apples");
}
std::string depth(float value)
{
    return number(int(std::round(std::abs(value)))) + " m";
}
}

void Expedition::saveTides()
{
    tideError_ = !tides_.save(data_);
}

void Expedition::tideAction(Action a)
{
    auto start = [&](int zone, bool high, bool tour) {
        dive_ = Dive(zone, tides_.pearls, high, tour);
        if (voyage_ == Voyage::Riptide) dive_.hunt.emplace(zone);
        angle_ = 0;
        menu(Page::Diving);
        sound_->play(Cue::Bubble);
    };
    auto intro = [&](int zone) {
        dive_ = Dive(zone, tides_.pearls);
        menu(Page::Prologue);
        sound_->play(Cue::Select);
    };
    switch (a) {
    case Action::Chart: {
        int zone = page_ == Page::Home ? tides_.unlocked : dive_.zone;
        if (page_ == Page::Home) voyage_ = Voyage::Story;
        dive_ = Dive(zone, tides_.pearls);
        menu(Page::Chart);
        focus_ = zone;
        break;
    }
    case Action::FreeSwim:
    case Action::Riptide: {
        auto mode = a == Action::Riptide ? Voyage::Riptide : Voyage::Explore;
        voyage_ = voyage_ == mode ? Voyage::Story : mode;
        notice_.clear();
        if (focus_ >= 3) focus_ = dive_.zone;
        sound_->play(Cue::Bubble);
        break;
    }
    case Action::Reef:
    case Action::Wreck:
    case Action::City: {
        int zone = int(a) - int(Action::Reef);
        if (voyage_ != Voyage::Story)
            start(zone, false, voyage_ == Voyage::Explore);
        else if (zone <= tides_.unlocked)
            intro(zone);
        else {
            notify(std::string("Finish ") + Seas[zone - 1] + " first");
            sound_->play(Cue::Error);
        }
        break;
    }
    case Action::Plunge:
    case Action::HighTide:
    case Action::DeepTide:
        start(dive_.zone, a == Action::HighTide, false);
        break;
    case Action::DivePause:
        menu(Page::DivePause);
        break;
    case Action::DiveResume:
        menu(Page::Diving);
        break;
    case Action::DiveRetry:
        start(dive_.zone, dive_.high, dive_.freeSwim);
        break;
    case Action::DiveNext:
        if (dive_.zone == 2)
            tideAction(Action::Chart);
        else
            intro(dive_.zone + 1);
        break;
    case Action::Seek:
        if (dive_.hunt) return;
        if (dive_.nearestPearl() < 0) {
            notify("All three pearls found here");
            return;
        }
        dive_.seeking = !dive_.seeking;
        sound_->play(Cue::Select);
        break;
    default:
        break;
    }
}

void Expedition::tideInput(SDL_Keycode k, bool down)
{
    if (down && (k == SDLK_ESCAPE || k == SDLK_p)) {
        if (page_ == Page::Chart) return menu(Page::Home);
        if (page_ == Page::Diving) return menu(Page::DivePause);
        if (page_ == Page::DivePause) return menu(Page::Diving);
        return tideAction(Action::Chart);
    }
    if (page_ == Page::Diving) {
        switch (k) {
        case SDLK_LEFT:
        case SDLK_a:
            swim_.left = down;
            break;
        case SDLK_RIGHT:
        case SDLK_d:
            swim_.right = down;
            break;
        case SDLK_UP:
        case SDLK_w:
            swim_.fast = down;
            break;
        case SDLK_DOWN:
        case SDLK_s:
            swim_.brake = down;
            break;
        case SDLK_e:
            swim_.guide = down && !dive_.hunt;
            break;
        case SDLK_SPACE:
            swim_.rise = down;
            break;
        case SDLK_c:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
            swim_.sink = down;
            break;
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
            if (down) swim_.dash = true;
            break;
        case SDLK_k:
            if (down) swim_.ping = true;
            break;
        case SDLK_TAB:
            if (down) tideAction(Action::Seek);
            break;
        case SDLK_h:
            if (down) menu(Page::Photo);
            break;
        default:
            break;
        }
        return;
    }
    if (!down) return;
    if (page_ == Page::Chart && k == SDLK_r) return tideAction(Action::Riptide);
    if (page_ == Page::Chart && k == SDLK_TAB) return tideAction(Action::FreeSwim);
    if (k == SDLK_r && (page_ == Page::DivePause || page_ == Page::Debrief))
        return tideAction(Action::DiveRetry);
    int n = int(buttons_.size());
    if (!n) return;
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) return activate(buttons_[focus_].action);
    bool prev = k == SDLK_w || k == SDLK_UP || k == SDLK_a || k == SDLK_LEFT;
    if (prev || k == SDLK_s || k == SDLK_DOWN || k == SDLK_d || k == SDLK_RIGHT || k == SDLK_TAB) {
        focus_ = (focus_ + n + (prev ? -1 : 1)) % n;
        sound_->play(Cue::Select);
    }
}

void Expedition::tideStep(float dt)
{
    auto& d = dive_;
    d.step(dt, swim_);
    swim_.ping = swim_.dash = false;
    float turn = std::remainder(d.yaw - angle_, 2 * Pi);
    angle_ = std::remainder(angle_ + turn * (1 - std::exp(-dt * 12)), 2 * Pi);
    for (auto event : d.events) {
        switch (event) {
        case TideEvent::Pearl: {
            tides_.pearls |= d.pearls;
            saveTides();
            int count = std::popcount(d.pearls);
            notify(count == 3    ? "Larger air tank unlocked"
                    : count == 6 ? "Stronger sonar unlocked"
                    : count == 9 ? "Golden wake unlocked"
                                 : number(count) + " / 9 pearls   +   Full air");
            sound_->play(Cue::Unlock);
            break;
        }
        case TideEvent::Sting:
            notify(d.hunt ? "Jelly sting!   Lost 3 seconds" : "Jelly sting!   K stuns nearby jellies");
            sound_->play(Cue::Hurt);
            break;
        case TideEvent::Rescue:
            notify(std::string(Hatchlings[d.goal - 1]) + " is following you");
            sound_->play(Cue::Rescue);
            break;
        case TideEvent::Echo:
            sound_->play(Cue(int(Cue::LowBell) + d.goal - 1));
            break;
        case TideEvent::Ring:
            sound_->play(Cue::Gate);
            break;
        case TideEvent::Boost:
            sound_->play(Cue::Dash);
            break;
        case TideEvent::Sonar:
            sound_->play(Cue::Sonar);
            break;
        case TideEvent::Refill:
            sound_->play(Cue::Bubble);
            break;
        case TideEvent::Low:
            sound_->play(Cue::Danger);
            break;
        case TideEvent::Won:
            tideRecord_ = d.finish(tides_);
            saveTides();
            if (d.zone == 2) {
                owned_ |= 1u << 7;
                storePreferences();
            }
            menu(Page::Debrief);
            sound_->play(d.zone == 2 ? Cue::Victory : Cue::Quest);
            break;
        case TideEvent::Charge:
            sound_->play(Cue::Danger);
            break;
        case TideEvent::Shark:
            notify("Shark bite!   Lost 6 seconds");
            sound_->play(Cue::Hurt);
            break;
        case TideEvent::Apple:
            sound_->play(d.hunt->chain > 1 ? Cue::Perfect : Cue::Gold);
            break;
        case TideEvent::Out:
            if (d.hunt) {
                tideRecord_ = d.finish(tides_);
                if (tideRecord_) saveTides();
            }
            menu(Page::Debrief);
            sound_->play(Cue::Over);
            break;
        }
    }
}

void Expedition::chart()
{
    bool racing = voyage_ == Voyage::Riptide;
    bool touring = voyage_ == Voyage::Explore;
    bool campaign = voyage_ == Voyage::Story;
    backdrop();
    glass({ 60, 48, 509, 714 }, 209);
    c_.text("T I D E B O U N D", 314, 97, 36, Aqua, Center);
    c_.text(racing ? "Riptide" : touring ? "Free Swim" : "The Lost Town", 314, 163, 66, Gold, Center, 445, 3);
    c_.text(racing    ? "Eat golden apples to buy time"
            : touring ? "All seas open   /   Unlimited air"
                      : "A voyage in three dives",
        314, 211, 28, Ivory, Center);
    for (int i = 0; i < 3; ++i) {
        int y = 254 + 79 * i;
        bool locked = campaign && tides_.unlocked < i;
        std::string status = racing ? number(tides_.scores[i]) + " pts"
            : locked                ? "Locked"
            : touring               ? "Explore"
            : tides_.best[i]        ? diveTime(tides_.best[i])
                                    : "Dive";
        if (i == 2 && campaign && tides_.endings)
            status = number(std::popcount(tides_.endings)) + " / 2 paths";
        button(Action(int(Action::Reef) + i), { 87, y, 455, 64 }, Seas[i], Sprite::Count, status);
        for (int j = 0; j < 3; ++j) {
            bool lit = tides_.pearls & (1u << (3 * i + j));
            c_.circle(276 + 19 * j, y + 65, 7, Ink);
            c_.circle(276 + 19 * j, y + 65, 5, lit ? Pearl : Line);
            if (lit) c_.sparkle(274 + 19 * j, y + 63, 3, Ivory);
        }
    }
    button(Action::FreeSwim, { 87, 508, 222, 56 }, touring ? "Story" : "Free Swim");
    button(Action::Riptide, { 320, 508, 222, 56 }, racing ? "Story" : "Riptide");
    if (focus_ != 3) c_.text("Tab", 288, 536, 23, touring ? Gold : Mist, Right);
    if (focus_ != 4) c_.text("R", 511, 536, 23, racing ? Gold : Mist, Right);
    c_.text(number(std::popcount(tides_.pearls)) + " of 9 pearls", 314, 612, 34, Pearl, Center);
    for (int i = 0; i < 3; ++i) {
        constexpr const char* labels[] = { "3   More air", "6   Sonar", "9   Gold wake" };
        c_.text(labels[i], 160 + 151 * i, 654, 25, std::popcount(tides_.pearls) >= 3 * i + 3 ? Gold : Mist,
            Center);
    }
    button(Action::Home, { 87, 686, 455, 49 }, "Main menu", Sprite::Count, "Esc");
    glass({ 780, 682, 593, 79 });
    auto line = racing    ? "Dodge the shark and chain apples for points"
        : touring         ? "Search for pearls or take photos with H"
        : dive_.zone == 0 ? "Find Tavi and her sisters"
        : dive_.zone == 1 ? "Recover the bells of a missing town"
                          : "Choose a path through the currents";
    c_.text(line, 1077, 721, 33, Ivory, Center, 550, 2);
}

void Expedition::seaDialog()
{
    auto& d = dive_;
    if (page_ == Page::DivePause || d.state == DiveState::Stranded) {
        bool pause = page_ == Page::DivePause;
        c_.fill({ 0, 0, ScreenW, ScreenH }, Ink, 131);
        glass({ 387, 112, 666, 586 }, 244);
        c_.text(pause    ? "Dive paused"
                : d.hunt ? (tideRecord_ ? "New record!" : "Time's up")
                         : "Out of air",
            720, 182, 65, Gold, Center);
        if (d.hunt) {
            c_.text(number(d.hunt->score) + " points    /    " + apples(d.hunt->eaten), 720, 255, 38, Ivory,
                Center);
            c_.text("Best in this sea    " + number(tides_.scores[d.zone]), 720, 300, 31, Aqua, Center);
            c_.text("Use K to stun the shark or Shift to dodge.", 720, 345, 27, Gold, Center);
        } else {
            c_.text(
                "Rise to the surface or swim through bubbles to refill.", 720, 255, 28, Ivory, Center, 595);
            c_.text("K stuns jellyfish. Dash through them with Shift.", 720, 300, 28, Aqua, Center, 574);
            c_.text("Tab tracks pearls. H opens the photo camera.", 720, 345, 28, Pearl, Center, 574);
        }
        if (pause) button(Action::DiveResume, { 495, 411, 450, 63 }, "Resume", Sprite::Head);
        button(Action::DiveRetry, { 495, 495, 450, 63 }, "Retry dive", Sprite::Star, "R");
        button(Action::Chart, { 495, 579, 450, 63 }, "Sea chart", Sprite::Scroll);
        return;
    }
    bool intro = page_ == Page::Prologue;
    auto line = intro ? Openings[d.zone] : Endings[d.zone + int(d.high)];
    int record = tides_.best[d.zone + int(d.high)];
    std::string title = "0" + number(d.zone + 1) + "    /    " + Seas[d.zone];
    if (!intro)
        title += "     +     " + diveTime(int(std::round(d.seconds * 100)))
            + (tideRecord_ ? "    New best!" : "    Best " + diveTime(record));
    glass({ 381, 29, 678, 59 });
    c_.text(title, 720, 57, 32, Gold, Center, 636);
    glass({ 127, 477, 1186, 304 }, 233);
    c_.text(line.speaker, 720, 516, 36, Gold, Center);
    c_.text(line.first, 720, 560, 33, Ivory, Center, 1112);
    c_.text(line.second, 720, 600, 33, Ivory, Center, 1112);
    c_.text(line.task, 720, 652, 29, Aqua, Center, 1112);
    if (intro && d.zone == 2) {
        for (int i = 0; i < 2; ++i)
            button(i ? Action::HighTide : Action::DeepTide, { 244 + i * 491, 693, 460, 62 },
                i ? "The high road" : "The low road", Sprite::Star,
                tides_.best[2 + i] ? diveTime(tides_.best[2 + i])
                    : i            ? "Sky"
                                   : "Sand");
    } else if (intro)
        button(Action::Plunge, { 520, 693, 400, 62 }, "Dive in", Sprite::Head, "Enter");
    else {
        button(Action::DiveNext, { 319, 693, 423, 62 }, d.zone == 2 ? "Sea chart" : "Next dive", Sprite::Head,
            "Enter");
        button(Action::DiveRetry, { 761, 693, 360, 62 }, "Replay", Sprite::Star, "R");
    }
}

void Expedition::diveHud()
{
    auto& d = dive_;
    bool guide = !d.freeSwim || d.seeking;
    bool bell = !d.hunt && !d.seeking && !d.freeSwim && d.zone == 1 && d.gap() <= d.reach();
    bool low = d.air < 24;
    Color tint = d.seeking ? Pearl : Gold;
    auto delta = d.target() - d.head();
    float bearing = std::remainder(std::atan2(delta.x, -delta.z) - angle_, 2 * Pi);
    glass({ 27, 24, 304, 111 });
    c_.text(Seas[d.zone], 49, 54, 31, Ivory, Left, 261);
    if (d.hunt) {
        c_.text(number(d.hunt->score) + " pts", 49, 98, 32, Gold);
        c_.text("x" + number(std::max(1, d.hunt->chain)), 300, 98, 33, Aqua, Right);
        c_.fill({ 45, 121, int(260 * clamp01(d.hunt->combo / 4.5f)), 3 }, Gold);
    } else if (!d.freeSwim) {
        c_.text("AIR", 49, 99, 24, low ? Coral : Aqua);
        c_.box({ 96, 91, 150, 18 }, Ink);
        c_.box({ 99, 94, std::max(1, int(144 * d.air / d.capacity())), 12 }, low ? Coral : Aqua);
        c_.text(number(int(std::ceil(d.air))), 305, 99, 26, Ivory, Right);
    } else
        c_.text("Free Swim    /    Unlimited air", 49, 100, 25, Aqua);
    glass({ 27, 149, 304, 51 });
    c_.text(depth(14 - d.head().y) + " deep", 49, 174, 25, Ivory);
    c_.text(d.hunt ? apples(d.hunt->eaten) : number(std::popcount(d.pearls)) + " / 9 pearls", 304, 174, 25,
        Pearl, Right);

    std::string task;
    if (d.hunt)
        task = "Riptide    /    " + number(int(std::ceil(d.hunt->remaining))) + " s";
    else if (d.seeking)
        task = "Find a pearl";
    else if (d.freeSwim)
        task = "Explore the sea";
    else if (d.zone == 0)
        task = d.atExit() ? "Lead them through the arch" : std::string("Find ") + Hatchlings[d.goal];
    else if (d.zone == 1)
        task = "Ring the bells    " + number(d.goal) + " / 5";
    else
        task = "Ride the current    " + number(d.goal) + " / 10";
    glass({ 495, 24, 450, 94 });
    c_.text(task, 720, 52, 34, tint, Center, 414);
    std::string hint = "H   Take a photo";
    if (guide) {
        std::string steer = std::abs(bearing) < .23f ? "Ahead" : bearing > 0 ? "Turn right" : "Turn left";
        if (std::abs(delta.y) > 1.65f) steer += delta.y > 0 ? "  /  Rise" : "  /  Dive";
        hint = depth(d.gap()) + "    " + steer;
    }
    if (bell) hint = d.cooldown ? "Sonar charging" : "Press K to sound the bell";
    if (low) hint = "Hold Space for air!";
    if (d.hunt && d.hunt->anger > 0 && !d.hunt->stunned) {
        hint = d.cooldown ? "Shark!   Dash with Shift" : "Shark!   K to stun up close";
        low = true;
    }
    c_.text(hint, 720, 90, 26, low ? Coral : Ivory, Center, 418);
    if (guide && d.gap() > 2.4f) {
        auto mark = island_.project(d.target() + Up * 1.48f);
        if (mark.z > 0 && mark.x > 25 && mark.x < 1415 && mark.y > 147 && mark.y < 690) {
            int x = int(mark.x), y = int(mark.y);
            c_.glow(x, y, 38, tint, 131);
            for (int k = -13; k <= 13; ++k) {
                int top = y - std::abs(k) * 2 / 3;
                c_.fill({ x + k, top - 6, 1, 13 }, Ink);
                c_.fill({ x + k, top - 4, 1, 8 }, tint);
            }
        }
    }
    // The map rotates with the chase camera. All blips use the same three-dimensional
    // positions as contact detection, flattened here to show the horizontal route.
    constexpr int cx = 1317, cy = 119;
    c_.circle(cx, cy, 95, Ink, 208);
    c_.circle(cx, cy, 90, 0x76cfe0);
    c_.circle(cx, cy, 88, 0x0b344d);
    c_.circle(cx, cy, 45, 0x174357);
    auto point = [&](Vec3 p) {
        return SDL_Point { cx + int(dot(p, right(angle_)) * 2.65f),
            cy - int(dot(p, forward(angle_)) * 2.65f) };
    };
    auto pin = [&](Vec3 p, Color c, int size) {
        auto pt = point(p);
        c_.circle(pt.x, pt.y, size + 2, Ink);
        c_.circle(pt.x, pt.y, size, c);
    };
    if (d.hunt) {
        for (auto p : d.hunt->fruit)
            pin(p, Gold, 4);
        pin(d.hunt->shark, d.hunt->stunned ? Aqua : 0xff3451, 7);
    } else
        for (auto p : d.vents)
            pin(p, Aqua, 4);
    for (int i = 0; i < d.jellyCount(); ++i)
        if (!d.freeSwim) pin(d.jellies[i], d.stunned[i] ? Mist : Coral, 3);
    if (!d.hunt)
        for (int i = 0; i < 3; ++i)
            if (!d.found(i)) pin(d.treasure[i], Pearl, 4);
    if (guide) {
        pin(d.target(), tint, 7);
        auto at = point(d.target());
        c_.sparkle(at.x, at.y, 7, Ivory);
    }
    auto me = point(d.head());
    for (int k = -6; k <= 6; ++k)
        c_.fill({ me.x + k, me.y - 9 + 2 * std::abs(k), 1, 14 - std::abs(k) * 2 }, Ivory);
    std::string clock = d.freeSwim ? "Free Swim" : diveTime(int(d.seconds * 100));
    glass({ 1243, 226, 148, 44 });
    c_.text(clock, cx, 247, 27, Ivory, Center, 134);

    if (!d.started) {
        glass({ 377, 602, 686, 101 }, 227);
        c_.text("A / D   Steer      W   Swim faster      S   Hold still", 720, 634, 30, Ivory, Center, 635);
        c_.text(d.hunt  ? "Eat for time. Chain for points. K stuns the shark."
                : guide ? "Hold E to follow the lights"
                        : "Explore with the arrow keys",
            720, 671, 29, Gold, Center);
    }
    glass({ 128, 731, 1184, 56 });
    hotkey(151, 758, "Space", "Rise");
    hotkey(308, 758, "C", "Dive");
    hotkey(421, 758, "Shift", d.dashCooldown ? "Charging" : "Dash");
    hotkey(613, 758, "K", d.cooldown ? "Charging" : "Sonar");
    if (d.hunt)
        c_.text("Best   " + number(tides_.scores[d.zone]), 909, 758, 27, Gold, Center);
    else {
        hotkey(769, 758, "Tab", d.seeking ? "Stop tracking" : "Find pearls");
        hotkey(971, 758, "E", "Guide");
        buttons_.push_back({ { 765, 731, 203, 56 }, Action::Seek });
    }
    hotkey(1086, 758, "H", "Photo");
    hotkey(1196, 758, "Esc", "Pause");
    buttons_.push_back({ { 1193, 731, 119, 56 }, Action::DivePause });
    buttons_.push_back({ { 1083, 731, 108, 56 }, Action::Photo });
}

void Expedition::tideScene()
{
    buttons_.clear();
    if (page_ == Page::Chart && focus_ < 3 && focus_ != dive_.zone) {
        dive_ = Dive(focus_, tides_.pearls);
        sound_->setOcean(focus_);
    }
    auto view = page_ == Page::Chart      ? (voyage_ == Voyage::Riptide ? DiveView::Arcade : DiveView::Chart)
        : page_ == Page::Prologue         ? DiveView::Intro
        : dive_.state == DiveState::Clear ? DiveView::End
                                          : DiveView::Swim;
    island_.ocean(dive_, motion_ ? time_ : 0, angle_, wearing_, view);
    if (page_ == Page::Chart)
        chart();
    else if (page_ == Page::Diving)
        diveHud();
    else
        seaDialog();
    if (tideError_ || (clock_ < until_ && !notice_.empty())) {
        int y = page_ == Page::Chart ? 605 : 154;
        int x = page_ == Page::Chart ? 1077 : 720;
        glass({ x - 252, y - 23, 504, 46 }, 235);
        c_.text(tideError_ ? "Couldn't save Tidebound progress" : notice_, x, y, 26,
            tideError_ ? Coral : Gold, Center, 475);
    }
}
} // namespace snakecraft::wild
