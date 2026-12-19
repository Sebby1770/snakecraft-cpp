#include "Expedition.hpp"
#include <bit>
#include <cmath>
#include <random>

namespace snakecraft::wild {
namespace {
using enum Align;
std::string number(int n)
{
    return std::to_string(n);
}
std::string raceSeconds(float seconds)
{
    if (!seconds) return "--";
    int centis = int(std::round(std::min(seconds, 1000000.f) * 100));
    return number(centis / 100) + "." + (centis % 100 < 10 ? "0" : "") + number(centis % 100) + " s";
}
constexpr Color Rose = 0xff92d6;
struct Chapter {
    const char *title, *first, *second, *message, *hazard;
};
constexpr Chapter stories[] {
    { "A sky without morning",
        "Pip counted six suns last night. Then the great ray Atlas swallowed every one.",
        "This morning, a little sun is beating inside Pip's chest. The hunters can hear it.",
        "Pip presses an ear to the ground. Five more heartbeats answer.", "Follow the stars to each nest" },
    { "A spoonful of daylight", "Nectar used to seal a drop of summer in every jar of honey.",
        "Three jars are humming on the wind. Catch them before the hunters do.",
        "Nectar holds out a teaspoon. For one second, you can taste July.", "Chase the drifting nests" },
    { "Under the listening ice", "Floe has scratched a map into the lake. Every line ends at a black dot.",
        "Look through the ice. Those dots are hunters, waiting for the light to return.",
        "The cracks in the lake spell a name. Atlas was trying to warn us.", "Brake early on the ice" },
    { "The tide turns twice", "Pearl's mother tied a bell to each cradle so she could find it at high tide.",
        "The bells are still ringing, but something else is ringing back.",
        "Pearl taps a broken hunter shell. It echoes the same three notes.", "Cross the shifting currents" },
    { "The furnace keeper", "Flint built the hunters to gather the last sparks of dying stars.",
        "They learned that it was easier to take the light from living ones.",
        "Flint melts down the first hunter and makes a key for you.", "Pulse before a solar flare" },
    { "The sixth heartbeat", "Luna opens a wing. A tiny sun rolls into your coils like a warm marble.",
        "Atlas swallowed the suns to hide them. Now the hunters have chained her here.",
        "At last the great ray closes her eyes. You can feel all six suns breathing.",
        "Watch for tides, drifting nests and flares" }
};
constexpr const char* craft[] { "Heartwood", "Pulse core", "Silk scales", "Solar fins" };
constexpr const char* benefit[] { "Add one heart to each snake", "Recharge your pulse faster",
    "Close each loop faster", "Increase cruising and boost speeds" };
constexpr Sprite glyphs[] { Sprite::Heart, Sprite::Shield, Sprite::Body, Sprite::Star };
}

void Expedition::saveStars()
{
    if (stars_.circuit()) return;
    if (page_ == Page::StarPlay || starPhoto_) starBook_ = stars_.book;
    if (!starCorrupt_) starError_ = !starBook_.save(data_);
}

void Expedition::starAction(Action a)
{
    auto& g = stars_;
    auto start = [&](OrbitMode mode) {
        unsigned seed = seed_ ? *seed_ : std::random_device { }();
        if (mode == OrbitMode::Rally) planet_ = int(seed % 6);
        g = Starcoil(starBook_, planet_, party_, mode, seed);
        menu(Page::StarPlay);
        sound_->play(Cue::Orbit);
    };
    switch (a) {
    case Action::StarDuo:
        party_ = 2;
        [[fallthrough]];
    case Action::StarHub:
        g = Starcoil(starBook_);
        menu(Page::StarHub);
        break;
    case Action::AtlasStars:
        menu(Page::Planets);
        g.book = starBook_;
        for (int j = 0; j < 6; ++j)
            if (starBook_.open(j) && starBook_.locks[j] < 3) {
                focus_ = j;
                break;
            }
        break;
    case Action::OpenWorld:
        if (!starBook_.open(focus_)) {
            notify(focus_ == 5 ? "Restore the first five suns" : "Free Petalhome's guardian first");
            sound_->play(Cue::Error);
            return;
        }
        planet_ = focus_;
        menu(Page::StarIntro);
        break;
    case Action::MakeCourse:
        cursor_ = course_.cells[nest_];
        menu(Page::Maker);
        break;
    case Action::RaceCourse:
        g = Starcoil(party_, course_);
        menu(Page::StarPlay);
        sound_->play(Cue::Orbit);
        break;
    case Action::StartRally:
        start(OrbitMode::Rally);
        break;
    case Action::StarLaunch:
        start(OrbitMode::Story);
        break;
    case Action::StarRetry:
        if (g.circuit())
            starAction(Action::RaceCourse);
        else
            start(g.mode);
        break;
    case Action::StarResume:
        menu(Page::StarPlay);
        break;
    case Action::StarExit:
        if (g.circuit()) return starAction(Action::MakeCourse);
        saveStars();
        starAction(Action::StarHub);
        break;
    case Action::StarFinish:
        starAction(g.circuit() ? Action::MakeCourse : g.rally() ? Action::StarHub : Action::AtlasStars);
        break;
    case Action::GiveSuns:
    case Action::KeepSuns:
        starHigh_ = a == Action::KeepSuns;
        starBook_.endings |= starHigh_ ? 2u : 1u;
        owned_ |= 1u << 9;
        saveStars();
        if (!starCorrupt_) storePreferences();
        menu(Page::StarResult);
        sound_->play(Cue::Victory);
        break;
    case Action::Workshop:
        menu(Page::Workshop);
        break;
    case Action::Crew:
        menu(Page::Crew);
        focus_ = std::max(0, starBook_.friendId);
        break;
    case Action::Enhance:
        if (starBook_.upgrade(focus_)) {
            sound_->play(Cue::Build);
            saveStars();
            notify(std::string(craft[focus_]) + " upgraded");
        } else {
            sound_->play(Cue::Error);
            notify(starBook_.level[focus_] == 3 ? "Already at maximum rank" : "Collect more stardust");
        }
        break;
    case Action::Recruit:
        if (starBook_.locks[focus_] == 3) {
            starBook_.friendId = focus_;
            saveStars();
            sound_->play(Cue::Hatch);
            notify(std::string(Planets[focus_].cub) + " will travel with you");
        } else
            notify(std::string("Restore ") + Planets[focus_].name + " first");
        break;
    default:
        break;
    }
}

void Expedition::starInput(SDL_Keycode k, bool down)
{
    if (down && (k == SDLK_ESCAPE || k == SDLK_p)) {
        switch (page_) {
        case Page::StarHub:
            return menu(Page::Home);
        case Page::StarPlay:
            saveStars();
            return menu(Page::StarPause);
        case Page::StarPause:
            return menu(Page::StarPlay);
        case Page::StarIntro:
            return starAction(Action::AtlasStars);
        case Page::StarEnding:
            return;
        case Page::StarResult:
            return starAction(Action::StarFinish);
        default:
            return starAction(Action::StarHub);
        }
    }
    if (page_ == Page::Maker) {
        if (down) makerInput(k);
        return;
    }
    if (page_ == Page::StarPlay) {
        auto& one = coilKeys_[0];
        auto& two = coilKeys_[1];
        switch (k) {
        case SDLK_a:
            one.left = down;
            break;
        case SDLK_d:
            one.right = down;
            break;
        case SDLK_w:
            one.fast = down;
            break;
        case SDLK_s:
            one.brake = down;
            break;
        case SDLK_e:
            one.guide = down;
            break;
        case SDLK_SPACE:
            one.coil = down;
            break;
        case SDLK_LSHIFT:
        case SDLK_x:
            if (down) one.pulse = true;
            break;
        case SDLK_TAB:
            if (down) stars_.cycle(0);
            break;
        case SDLK_LEFT:
            two.left = down;
            break;
        case SDLK_RIGHT:
            two.right = down;
            break;
        case SDLK_UP:
            two.fast = down;
            break;
        case SDLK_DOWN:
            two.brake = down;
            break;
        case SDLK_PERIOD:
            two.guide = down;
            break;
        case SDLK_SLASH:
            two.coil = down;
            break;
        case SDLK_COMMA:
        case SDLK_RSHIFT:
            if (down) two.pulse = true;
            break;
        case SDLK_RETURN:
            if (down) stars_.cycle(1);
            break;
        case SDLK_h:
            if (down && party_ == 1)
                menu(Page::Photo);
            else if (down)
                notify("Photos are available in solo play");
            break;
        case SDLK_F5:
            if (down && !stars_.rally() && !stars_.circuit()) {
                saveStars();
                notify("Journey saved");
            }
            break;
        default:
            break;
        }
        return;
    }
    if (!down) return;
    if ((k == SDLK_2 || k == SDLK_1) && (page_ == Page::StarHub || page_ == Page::Planets)) {
        party_ = k == SDLK_1 ? 1 : 3 - party_;
        sound_->play(Cue::Select);
        return;
    }
    int n = int(buttons_.size());
    if (!n) return;
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) return activate(buttons_[focus_].action);
    bool previous = k == SDLK_a || k == SDLK_w || k == SDLK_UP || k == SDLK_LEFT;
    if (previous || k == SDLK_d || k == SDLK_s || k == SDLK_RIGHT || k == SDLK_DOWN || k == SDLK_TAB) {
        focus_ = (focus_ + n + (previous ? -1 : 1)) % n;
        sound_->play(Cue::Select);
    }
}

void Expedition::starStep(float dt)
{
    auto& g = stars_;
    g.step(dt, coilKeys_);
    for (auto& k : coilKeys_)
        k.pulse = false;
    sound_->setCosmos(g.boss() ? 2 : g.rally() || !g.meteors.empty() ? 1 : 0);
    bool changed = false;
    for (auto event : g.events) {
        switch (event) {
        case OrbitEvent::Collect:
            sound_->play(Cue::Star);
            changed = !g.rally();
            break;
        case OrbitEvent::Bind:
            sound_->play(Cue::LowBell);
            break;
        case OrbitEvent::Rescue:
            changed = !g.rally();
            if (g.boss()) notify("Atlas is here!   Coil around the locks");
            sound_->play(g.boss() ? Cue::Boss : Cue::Loop);
            break;
        case OrbitEvent::Lock:
            changed = true;
            sound_->play(Cue::NovaBurst);
            break;
        case OrbitEvent::Down:
            sound_->play(Cue::LowBell);
            break;
        case OrbitEvent::Revive:
            sound_->play(Cue::Rescue);
            break;
        case OrbitEvent::Repel:
            sound_->play(Cue::Perfect);
            break;
        case OrbitEvent::Hit:
            sound_->play(Cue::Hurt);
            break;
        case OrbitEvent::Shield:
            sound_->play(Cue::Shield);
            break;
        case OrbitEvent::Warning:
            sound_->play(Cue::Danger);
            break;
        case OrbitEvent::Strike:
            sound_->play(Cue::Firebolt);
            break;
        }
    }
    if (changed || g.state != OrbitState::Playing) saveStars();
    if (g.state != OrbitState::Playing) {
        if (g.circuit() && g.state == OrbitState::Cleared) {
            auto& best = course_.best[party_ - 1];
            if (!best || g.elapsed < best) {
                best = g.elapsed;
                saveCourse();
            }
        }
        menu(!g.circuit() && g.world == 5 && g.state == OrbitState::Cleared ? Page::StarEnding
                                                                            : Page::StarResult);
        sound_->play(g.state == OrbitState::Lost ? Cue::Over : Cue::Victory);
    }
}

void Expedition::starMenu()
{
    auto& b = starBook_;
    backdrop();
    glass({ 45, 42, 516, 724 }, 215);
    std::string title = page_ == Page::StarHub ? "S T A R C O I L"
        : page_ == Page::Planets               ? "Planet atlas"
        : page_ == Page::Crew                  ? "Your crew"
                                               : "Workshop";
    c_.text(title, 303, 105, 52, Gold, Center, 462, 3);
    std::string party = party_ == 1 ? "Solo" : "Two players";
    if (page_ == Page::StarHub) {
        c_.text("Six suns have gone missing", 303, 167, 32, Ivory, Center, 460);
        button(
            Action::AtlasStars, { 78, 211, 450, 62 }, "Story", Sprite::Scroll, number(b.cleared()) + " / 6");
        button(Action::StartRally, { 78, 287, 450, 62 }, "Star Rally", Sprite::Trophy, "90 s");
        button(Action::Workshop, { 78, 363, 450, 62 }, "Workshop", Sprite::Gear, number(b.dust) + " dust");
        button(Action::Crew, { 78, 439, 450, 62 }, "Crew", Sprite::Head,
            b.friendId < 0 ? "None" : Planets[b.friendId].cub);
        button(Action::MakeCourse, { 78, 515, 450, 62 }, "Planet Maker", Sprite::Apple, "Create");
        button(Action::Home, { 78, 591, 450, 55 }, "Main menu", Sprite::Star, "Esc");

        constexpr const char* desc[] { "Find Atlas and return the suns", "Race to claim the most stars",
            "Spend stardust on new abilities", "Choose a travelling companion",
            "Build a course to share or race", "Return to Snakecraft" };
        glass({ 689, 660, 679, 97 });
        c_.text(desc[focus_], 1029, 692, 34, Gold, Center, 630);
        c_.text(focus_ == 1   ? "Best  " + number(b.best) + " pts     /     Powered loops score 150"
                : focus_ == 4 ? "Choose a planet and place three nests"
                              : number(b.cubs()) + " / 18 cubs      Press 2 for solo or split screen",
            1029, 731, 26, Ivory, Center, 610);
    } else if (page_ == Page::Planets || page_ == Page::Crew) {
        bool crew = page_ == Page::Crew;
        c_.text(
            crew ? "Companion gifts" : number(b.cleared()) + " suns restored", 303, 162, 33, Aqua, Center);
        for (int i = 0; i < 6; ++i) {
            auto& p = Planets[i];
            bool won = b.locks[i] == 3;
            std::string status = crew ? (b.friendId == i ? "Active"
                                                : won    ? "Ready"
                                                         : "Locked")
                : won                 ? "Remix"
                : !b.open(i)          ? "Locked"
                                      : number(std::popcount(b.rescued[i])) + " / 3";
            button(crew ? Action::Recruit : Action::OpenWorld, { 78, 207 + i * 71, 450, 58 },
                crew ? p.cub : p.name,
                crew      ? Sprite::Head
                    : won ? Sprite::Trophy
                          : Sprite::Star,
                status);
        }
        auto& p = Planets[focus_];
        c_.text(crew ? p.gift : stories[focus_].hazard, 303, 660, 28, Aqua, Center, 450);
        if (crew) {
            hotkey(93, 719, "Enter", "Bring along");
            hotkey(358, 719, "Esc", "Back");
        }
        glass({ 715, 678, 594, 70 });
        c_.text(crew ? p.name : stories[focus_].title, 1012, 713, 34, Gold, Center, 555);
    } else {
        c_.text(number(b.dust) + " stardust", 303, 170, 33, Aqua, Center);
        for (int i = 0; i < 4; ++i) {
            button(Action::Enhance, { 78, 222 + 88 * i, 450, 67 }, craft[i], glyphs[i],
                b.level[i] == 3 ? "Max" : number(b.price(i)) + " dust");
            for (int j = 0; j < 3; ++j)
                c_.fill({ 97 + j * 133, 293 + 88 * i, 126, 5 }, j < b.level[i] ? Gold : Line);
        }
        c_.text(benefit[focus_], 303, 614, 29, Ivory, Center, 442);
        c_.text("Upgrades apply to both players in Story", 303, 656, 26, Mist, Center, 440);
        hotkey(90, 719, "Enter", "Upgrade");
        hotkey(361, 719, "Esc", "Back");
    }
    if (page_ == Page::StarHub || page_ == Page::Planets) {
        hotkey(88, 714, "2", "Switch players");
        c_.text(party, 511, 714, 29, Gold, Right);
    }
}

void Expedition::starDialog()
{
    auto& g = stars_;
    if (page_ == Page::StarPause) {
        glass({ 458, 177, 524, 455 }, 234);
        c_.text(g.circuit() ? "Race paused"
                : g.rally() ? "Rally paused"
                            : "Orbit paused",
            720, 242, 48, Gold, Center);
        button(Action::StarResume, { 497, 304, 446, 63 }, "Resume", Sprite::Head, "Esc");
        button(Action::StarRetry, { 497, 385, 446, 63 },
            g.circuit()     ? "Restart race"
                : g.rally() ? "New rally"
                            : "Restart at checkpoint",
            Sprite::Star);
        button(Action::StarExit, { 497, 466, 446, 63 },
            g.circuit()     ? "Planet Maker"
                : g.rally() ? "Leave rally"
                            : "Save and return",
            Sprite::Scroll);
        c_.text(g.circuit() ? "Race the same route for a faster time"
                : g.rally() ? "Leaving ends the match"
                            : "Rescues, locks and stardust are saved",
            720, 583, 27, Aqua, Center, 465);
        return;
    }
    if (page_ == Page::StarResult && g.circuit()) {
        glass({ 320, 189, 800, 436 }, 239);
        c_.text(
            g.state == OrbitState::Lost ? "Race interrupted" : "Course complete", 720, 262, 54, Gold, Center);
        c_.text(
            Planets[g.world].name + std::string("    /    ") + course_.encode(), 720, 342, 33, Ivory, Center);
        c_.text(
            "Time    " + raceSeconds(g.elapsed) + "        Best    " + raceSeconds(course_.best[party_ - 1]),
            720, 414, 34, Aqua, Center);
        button(Action::StarRetry, { 358, 511, 337, 65 }, "Race again", Sprite::Head);
        button(Action::MakeCourse, { 745, 511, 337, 65 }, "Edit route", Sprite::Apple);
        return;
    }
    if (page_ == Page::StarResult && (g.rally() || g.state == OrbitState::Lost)) {
        glass({ 316, 192, 808, 424 }, 235);
        std::string winner = "Time's up!";
        int a = g.snakes[0].score, b = g.snakes[1].score;
        if (g.players == 2)
            winner = a == b ? "A perfect tie" : a > b ? "Player one wins!" : "Player two wins!";
        c_.text(g.rally() ? winner : "A light in the dark", 720, 260, 54, Gold, Center);
        if (g.rally()) {
            c_.text("P1    " + number(a) + (g.players == 2 ? "          P2    " + number(b) : " points"), 720,
                346, 45, Ivory, Center);
            c_.text("Best score    " + number(starBook_.best), 720, 420, 33, Aqua, Center);
        } else {
            c_.text("The cubs carried you back to the ship.", 720, 354, 33, Ivory, Center);
            c_.text("Your rescue progress is safe.", 720, 412, 31, Aqua, Center);
        }
        button(
            Action::StarRetry, { 348, 499, 355, 66 }, g.rally() ? "Play again" : "Try again", Sprite::Head);
        button(
            Action::StarFinish, { 737, 499, 355, 66 }, g.rally() ? "Return" : "Planet atlas", Sprite::Scroll);
        return;
    }
    const auto& chapter = stories[planet_];
    glass({ 96, 470, 1248, 306 }, 235);
    std::string title, first, second;
    if (page_ == Page::StarIntro) {
        title = std::string(Planets[planet_].name) + "    /    " + chapter.title;
        first = chapter.first;
        second = chapter.second;
    } else if (page_ == Page::StarEnding) {
        title = "The last star ray";
        first = "Atlas lifts a wing. Six tiny suns are nestled in its folds. The cubs wait for your answer.";
        second = "Will you let the suns live among the cubs, or send them back into the sky?";
    } else if (planet_ == 5) {
        title = starHigh_ ? "The new constellations" : "The lantern festival";
        first = starHigh_
            ? "Six suns leap into the dark. As the planets turn, a seventh light follows."
            : "The cubs carry their suns home. Every night the villages trade tiny jars of daylight.";
        second = starHigh_ ? "It's Atlas, flying free. From here her shadow looks just like a snake."
                           : "Atlas comes back for the festival. Pip always leaves a jar out for her.";
    } else {
        title = std::string(Planets[planet_].name) + "    /    Sun restored";
        first = chapter.message;
        second =
            std::string(Planets[planet_].cub) + " can now join your crew.  " + Planets[planet_].gift + ".";
    }
    c_.text(title, 148, 516, 40, Gold, Left, 1136);
    c_.text(first, 148, 574, 31, Ivory, Left, 1136);
    c_.text(second, 148, 615, 31, Ivory, Left, 1136);
    if (page_ == Page::StarEnding) {
        button(Action::GiveSuns, { 151, 668, 537, 66 }, "Give the cubs the suns", Sprite::Heart);
        button(Action::KeepSuns, { 748, 668, 537, 66 }, "Light the sky", Sprite::Star);
    } else if (page_ == Page::StarIntro) {
        c_.text(party_ == 1 ? "Hold E to approach. Hold Space to coil."
                            : "P1   E + Space      P2   Period + Slash",
            148, 702, 30, Aqua);
        button(Action::StarLaunch, { 842, 668, 446, 66 },
            starBook_.locks[planet_] == 3 ? "Play remix" : "Land here", Sprite::Head, "Enter");
    } else {
        c_.text(planet_ == 5 ? "Eclipse outfit unlocked"
                             : number(starBook_.dust) + " stardust   /   Visit the workshop",
            148, 702, 31, Aqua);
        button(Action::StarFinish, { 842, 668, 446, 66 }, "Planet atlas", Sprite::Star, "Enter");
    }
}

void Expedition::starHud(int i)
{
    const auto& g = stars_;
    const auto& s = g.snakes[i];
    bool split = party_ == 2;
    int width = ScreenW / party_, left = i * width, mid = left + width / 2;
    SDL_Rect viewport { left, 0, width, ScreenH };
    c_.clip(&viewport);
    Color hue = i ? Rose : Aqua;
    std::string name = split ? i ? "P2" : "P1" : Planets[g.world].name;
    std::string coil = i ? "Slash" : "Space", pulse = i ? "Comma" : "X", guide = i ? "Period" : "E";
    int top = split ? 18 : 24;
    int panel = split ? width - 36 : 366;
    glass({ left + 18, top, panel, 91 }, 217);
    c_.text(name, left + 39, top + 26, 31, hue, Left, 164);
    if (g.rally()) {
        c_.text(number(s.score) + " pts", left + panel - 6, top + 26, 30, Gold, Right);
        c_.text(number(s.loops) + " loops", left + 39, top + 62, 27, Ivory);
        c_.text(number(int(std::ceil(g.remaining()))) + " s", left + panel - 6, top + 61, 32,
            g.remaining() < 10 ? Coral : Ivory, Right);
    } else {
        int hpX = left + 39;
        for (int j = 0; j < g.maxHp(); ++j) {
            c_.circle(hpX + 12 + j * 26, top + 63, 12, Ink);
            if (j < s.hp) icons_.icon(Sprite::Heart, hpX + 12 + j * 26, top + 63, 24);
        }
        if (!g.circuit()) icons_.icon(Sprite::Star, left + panel - 85, top + 26, 23);
        c_.text(g.circuit() ? raceSeconds(g.elapsed) : number(g.book.dust), left + panel - 5, top + 26, 29,
            Gold, Right, 112);
        if (s.powered) icons_.icon(Sprite::Shield, left + panel - 19, top + 63, 27);
    }
    std::string mission = g.circuit() ? "Race the clock"
        : g.rally()                   ? "Star Rally"
        : g.boss()                    ? "Free Atlas"
                                      : "Rescue the cubs";
    if (!g.rally()) mission += "    " + number(g.boss() ? g.locks : g.count()) + " / 3";
    if (split)
        c_.text(mission, mid + 55, top + 27, 29, Ivory, Center, 326);
    else {
        glass({ 480, top, 480, 69 }, 220);
        c_.text(mission, 720, top + 34, 35, Gold, Center, 440);
    }

    float arc = std::acos(std::clamp(dot(s.p, g.goal(i)), -1.f, 1.f));
    float bearing = std::atan2(dot(cross(s.camera, s.p), g.goal(i)), dot(s.camera, g.goal(i)));
    if (!split) {
        // A polar chart centred on the player works on either hemisphere.
        constexpr int x = 1318, y = 123;
        c_.circle(x, y, 96, Ink, 210);
        c_.circle(x, y, 92, hue, 206);
        c_.circle(x, y, 90, 0x111c42);
        for (int j = 0; j < 48; ++j) {
            float a = j * Pi / 24;
            c_.circle(x + int(84 * std::sin(a)), y - int(84 * std::cos(a)), j % 4 ? 1 : 2, Mist, 162);
        }
        auto plot = [&](Vec3 v, Color color, int radius) {
            float dist = std::acos(std::clamp(dot(s.p, v), -1.f, 1.f)) / Pi;
            int r = int(80 * std::sqrt(dist));
            float az = std::atan2(dot(cross(s.camera, s.p), v), dot(s.camera, v));
            int dx = x + int(r * std::sin(az)), dy = y - int(r * std::cos(az));
            c_.circle(dx, dy, radius + 1, Ink);
            c_.circle(dx, dy, radius, color);
        };
        for (auto& h : g.hunters)
            plot(h.p, Coral, 4);
        if (!g.boss())
            for (int j = 0; j < 3; ++j)
                if (!(g.rescued & (1u << j))) plot(g.sites[j], Ivory, 4);
        plot(g.goal(i), Gold, 7);
        for (int j = 0; j < 11; ++j)
            c_.fill({ x - j / 2, y - 8 + j, 1 + j, 1 }, hue);
    }
    if (s.binding < 0 && !s.down) {
        int x = mid + int(std::sin(bearing) * (split ? 209 : 280)), y = 356 - int(std::cos(bearing) * 155);
        if (std::abs(bearing) < .34f && arc < 1.05f) y = 194;
        c_.glow(x, y, 39, Gold, 105);
        for (int j = -14; j <= 14; ++j) {
            int y1 = y - std::abs(j) * 2 / 3;
            c_.fill({ x + j, y1 - 5, 1, 13 }, Ink);
            if (std::abs(j) < 12) c_.fill({ x + j, y1 - 3, 1, 8 }, Gold);
        }
        c_.text(number(int(std::round(arc * GlobeRadius))) + " m", x, y - 28, 27, Gold, Center, 92, 3);
    }
    int barWidth = split ? 350 : 460;
    std::string hint;
    if (split && i && s.binding < 0 && !s.down && !g.inReach(i) && g.started) guide = ".";
    if (s.down)
        hint = "Reviving in " + number(int(std::ceil(s.down))) + " s";
    else if (s.binding >= 0) {
        if (g.boss() && s.progress >= .42f && !s.tuned)
            hint = s.cooldown > 0 ? "Hold the loop for pulse" : "Tap " + pulse + " to break the lock!";
        else
            hint = "Hold " + coil + "    /    " + number(int(100 * s.progress)) + "%";
    } else if (g.inReach(i))
        hint = "Hold " + coil + " to coil";
    else if (!g.started)
        hint = "Hold " + guide + " to follow the trail";
    else if (std::abs(bearing) > .4f)
        hint = std::string(bearing > 0 ? "Turn right" : "Turn left") + "    /    Hold " + guide;
    else
        hint = "On course    /    Hold " + guide;
    glass({ mid - barWidth / 2, 637, barWidth, 64 }, 221);
    c_.text(hint, mid, 664, 30, s.down ? Coral : s.binding >= 0 ? Gold : Ivory, Center, barWidth - 24);
    c_.fill({ mid - barWidth / 2 + 19, 686, barWidth - 38, 5 }, Line);
    c_.fill({ mid - barWidth / 2 + 19, 686, int((barWidth - 38) * s.progress), 5 }, hue);
    int skill = left + 26;
    glass({ skill, 637, split ? 138 : 192, 64 }, 219);
    c_.text(pulse + (g.circuit() ? "   Boost" : "   Pulse"), skill + (split ? 69 : 96), 658, 26, hue, Center);
    c_.text(s.cooldown > 0 ? number(int(std::ceil(s.cooldown))) + " s" : "Ready", skill + (split ? 69 : 96),
        684, 23, s.cooldown ? Mist : Gold, Center);
    if (g.weather >= 5 || (g.boss() && g.waveTimer < 1.f)) {
        glass({ mid - 178, 120, 356, 42 }, 228);
        c_.text(g.weather >= 5 ? "Solar flare!   Pulse to shield" : "Shock wave incoming", mid, 141, 26,
            Coral, Center);
    }
    glass({ left + 18, 727, width - 36, 59 }, 213);
    if (split) {
        hotkey(left + 37, 756, i ? "Arrows" : "WASD", "Move");
        hotkey(left + 222, 756, i ? "." : "E", "Guide");
        hotkey(left + 353, 756, coil, "Coil");
        hotkey(left + 529, 756, i ? "Enter" : "Tab", "Target");
    } else {
        hotkey(48, 756, "A D", "Turn");
        hotkey(207, 756, "W S", "Speed");
        hotkey(392, 756, "E", "Guide");
        hotkey(546, 756, "Space", "Coil");
        hotkey(715, 756, "X", "Pulse");
        hotkey(860, 756, "Tab", "Target");
        hotkey(1067, 756, "H", "Photo");
        hotkey(1240, 756, "Esc", "Pause");
    }
    c_.clip(nullptr);
}

void Expedition::starScene()
{
    buttons_.clear();
    auto t = motion_ ? time_ : 0;
    if (page_ == Page::Maker)
        makerScene(t);
    else if (page_ == Page::StarPlay || page_ == Page::StarPause) {
        for (int i = 0; i < party_; ++i) {
            island_.starWorld(stars_, t, wearing_, StarView::Play, i);
            if (page_ == Page::StarPlay) starHud(i);
        }
        if (party_ == 2) c_.fill({ 718, 0, 4, 810 }, Ink);
        if (page_ == Page::StarPause) starDialog();
    } else if (page_ == Page::StarHub || page_ == Page::Crew || page_ == Page::Workshop
        || page_ == Page::Planets) {
        auto view = page_ == Page::Crew ? StarView::Crew : StarView::Atlas;
        int w = page_ == Page::Planets || page_ == Page::Crew ? focus_ : std::min(5, starBook_.cleared());
        island_.starWorld(stars_, t, wearing_, view, w);
        starMenu();
    } else {
        auto view = page_ == Page::StarIntro ? StarView::Intro : StarView::Win;
        if (page_ == Page::StarResult && stars_.state == OrbitState::Cleared && stars_.world == 5)
            view = starHigh_ ? StarView::Suns : StarView::Lanterns;
        island_.starWorld(stars_, t, wearing_, view, planet_);
        starDialog();
    }
    std::string banner = starCorrupt_ ? "Unreadable Starcoil save. Progress will stay in memory."
        : starError_                  ? "Could not save Starcoil progress."
        : clock_ < until_             ? notice_
                                      : "";
    if ((page_ == Page::Maker || stars_.circuit()) && (makerError_ || makerCorrupt_))
        banner = "Could not save the course. Copy its code to keep it.";
    if (!banner.empty()) {
        int x = page_ == Page::StarPlay ? 720 : 1004;
        int y = page_ == Page::StarPlay ? 572 : 55;
        glass({ x - 280, y - 24, 560, 48 }, 234);
        c_.text(banner, x, y, 26, starCorrupt_ || starError_ ? Coral : Gold, Center, 531);
    }
}
} // namespace snakecraft::wild
