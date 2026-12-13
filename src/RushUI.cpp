#include "Expedition.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
using std::to_string;
constexpr Color Mint = 0x73ffe2;
constexpr Color Medals[] = { 0x7892a0, 0xff935f, 0xd1ecff, Gold };
constexpr const char* Names[] = { "Finished", "Bronze", "Silver", "Gold" };

std::string timer(float n)
{
    int cs = int(std::round(std::min(99999.f, std::max(0.f, n)) * 100));
    auto two = [](int i) { return (i < 10 ? "0" : "") + to_string(i); };
    return to_string(cs / 6000) + ":" + two(cs / 100 % 60) + "." + two(cs % 100);
}
}

const FlightRecord* Expedition::ghost() const
{
    if (!rush_ || !showGhost_ || rush_->finished()) return nullptr;
    auto& rec = records_[rush_->course];
    return rec.splits.size() == rush_->gates.size() ? &rec : nullptr;
}

void Expedition::coursePreview(int index)
{
    rush_.emplace().begin(game_, index);
    angle_ = game_.yaw;
    island_.reset();
    sound_->setRacing(true);
    sound_->setNight(Island::nightLevel(game_.phase()));
}

void Expedition::startRace(int index)
{
    menu(Page::Play);
    coursePreview(index);
    lap_ = { };
    newBest_ = false;
    ready_ = true;
    splitUntil_ = 0;
    sound_->play(Cue::Start);
}

void Expedition::raceStep(float dt, Input input)
{
    auto& race = *rush_;
    auto previous = game_.head();
    int before = race.passed, perfect = race.perfect;
    race.step(game_, dt, input);
    lap_.sample(previous, game_.head(), race.elapsed);
    if (race.passed == before) return;
    auto& record = records_[race.course];
    bool bonus = race.perfect > perfect;
    for (int i = before; i < race.passed; ++i) {
        lap_.splits.push_back(race.elapsed);
        if (motion_) island_.effect(Event::Star, race.gates[i].center, time_);
    }
    split_ = bonus ? "Perfect!   Speed boost" : "Gate " + to_string(race.passed);
    if (record.splits.size() == race.gates.size()) {
        float d = race.elapsed - record.splits[race.passed - 1];
        split_ += std::string(d < 0 ? "    -" : "    +") + timer(std::abs(d));
    }
    splitUntil_ = race.elapsed + 1.15f;
    if (!race.finished()) {
        sound_->play(bonus ? Cue::Perfect : Cue::Gate);
        return;
    }
    newBest_ = !record.seconds || race.elapsed < record.seconds;
    menu(Page::Finish);
    if (newBest_) {
        record = std::move(lap_);
        if (!record.save(data_, race.course)) notify("Could not save this record");
        if (!unlocked(6) && std::all_of(records_.begin(), records_.end(), [](const auto& lap) {
                return lap.seconds > 0;
            })) {
            owned_ |= 1u << 6;
            storePreferences();
            notify("New outfit!   Aurora");
        }
    }
    sound_->play(Cue::Victory);
}

void Expedition::badge(int x, int y, int medal)
{
    auto color = Medals[medal];
    for (int s : { -1, 1 })
        for (int i = 0; i < 18; ++i)
            c_.fill({ x + s * (6 + i / 3) - 5, y + 8 + i, 11, 1 }, s > 0 ? 0x9068e5 : 0x5437a1);
    c_.circle(x, y, 19, Ink);
    c_.circle(x, y, 16, color);
    c_.circle(x, y, 13, mix(color, Ink, .38f));
    icons_.icon(Sprite::Star, x, y, 21);
}

void Expedition::courseMenu()
{
    backdrop();
    c_.text("SKY RUSH", 68, 82, 86, Ivory, Left, 421, 4);
    c_.text("Race through the rings in order", 71, 147, 31, Mint, Left, 440, 2);
    for (int i = 0; i < 3; ++i) {
        int y = 196 + 115 * i;
        auto& rec = records_[i];
        auto& track = RushCourses[i];
        bool on = focus_ == i;
        SDL_Rect area { 65, y, 432, 99 };
        c_.panel(area, on ? 0x244458 : 0x0b1b32, on ? Gold : 0x426182);
        if (on) c_.box({ area.x + 7, y + 11, 5, 77 }, Gold, 2);
        if (rec.seconds > 0)
            badge(114, y + 45, track.medal(rec.seconds));
        else
            c_.text("0" + to_string(i + 1), 115, y + 51, 38, on ? Gold : Mist, Center);
        c_.text(track.name, 160, y + 33, 39, on ? Gold : Ivory);
        c_.text(rec.seconds > 0 ? "Best   " + timer(rec.seconds) : "No time yet", 161, y + 69, 26,
            rec.seconds > 0 ? Mint : Mist);
        buttons_.push_back({ area, Action(int(Action::RunA) + i) });
    }
    auto& course = RushCourses[rush_->course];
    glass({ 66, 553, 431, 83 }, 222);
    for (int i = 0; i < 3; ++i) {
        int x = 96 + 137 * i;
        badge(x, 590, 3 - i);
        c_.text(to_string(int(i == 0 ? course.gold
                        : i == 1     ? course.silver
                                     : course.bronze))
                + "s",
            x + 28, 593, 33, Medals[3 - i]);
    }
    button(Action::Home, { 65, 664, 194, 56 }, "Back");
    button(Action::Ghost, { 269, 664, 227, 56 }, showGhost_ ? "Ghost on" : "Ghost off");
    c_.text("Enter   Race       G   Ghost       Esc   Back", 280, 757, 26, Ivory, Center, 430, 2);
    glass({ 700, 661, 675, 97 });
    c_.text(to_string(rush_->gates.size()) + " gates    /    " + course.name, 1037, 690, 33, Gold, Center);
    c_.text("Glide through the centre for a speed boost.", 1037, 728, 29, Ivory, Center);
}

void Expedition::raceHud()
{
    auto& race = *rush_;
    auto& rec = records_[race.course];
    glass({ 26, 26, 274, 125 });
    c_.text(RushCourses[race.course].name, 47, 53, 30, Mint);
    c_.text(timer(race.elapsed), 46, 94, 51, Ivory);
    c_.text("Best    " + (rec.seconds > 0 ? timer(rec.seconds) : " --"), 48, 127, 23, Mist);
    glass({ 1133, 26, 279, 113 });
    c_.text(
        "Gate   " + to_string(race.passed + 1) + " / " + to_string(race.gates.size()), 1155, 55, 33, Gold);
    auto p = race.gates[race.passed].center;
    compass(1369, 69, p, Gold);
    c_.text(to_string(int(std::ceil(distance(game_.head(), p)))) + " m", 1156, 86, 25, Ivory);
    int n = int(race.gates.size()), w = 237 / n;
    for (int i = 0; i < n; ++i)
        c_.box({ 1156 + i * w, 112, w - 2, 8 },
            i < race.passed        ? Mint
                : i == race.passed ? Gold
                                   : 0x3b566d,
            2);
    c_.text("Perfect   " + to_string(race.perfect), 1393, 167, 27, Ivory, Right, 160, 3);
    if (race.elapsed < splitUntil_) {
        glass({ 514, 40, 412, 63 });
        c_.text(split_, 720, 71, 34, Mint, Center, 396);
    }
    if (ready_) {
        SDL_Rect box { 447, 568, 546, 121 };
        c_.panel(box, 0x10253d, Gold);
        c_.text("Hold W to race", 720, 605, 41, Gold, Center);
        c_.text("A / D   Steer        Shift   Dash        Space   Glide", 720, 654, 26, Ivory, Center, 510);
        buttons_.push_back({ box, Action::Start });
    }
    glass({ 26, 717, 250, 64 });
    c_.text("Stamina", 45, 737, 22, Mist);
    c_.box({ 44, 754, 211, 9 }, 0x283552, 3);
    c_.box({ 44, 754, int(2.11f * game_.stamina), 9 }, Mint, 3);
    actions();
    glass({ 1131, 730, 280, 51 });
    hotkey(1146, 756, "R", "Retry");
    hotkey(1259, 756, "Esc", "Pause");
    buttons_.push_back({ { 1131, 730, 117, 51 }, Action::Retry });
    buttons_.push_back({ { 1248, 730, 163, 51 }, Action::Pause });
}

void Expedition::raceDialog()
{
    bool finish = page_ == Page::Finish;
    auto& race = *rush_;
    c_.fill({ 0, 0, ScreenW, ScreenH }, 0x050c21, 139);
    c_.panel({ 422, 63, 596, 682 }, 0x0d1d37, 0x7b9aaa);
    c_.text(RushCourses[race.course].name, 720, 119, 36, Mint, Center);
    c_.text(
        finish ? Names[race.medal()] : "Paused", 720, 185, 73, finish ? Medals[race.medal()] : Ivory, Center);
    c_.text(timer(race.elapsed), 720, 252, 60, Ivory, Center);
    c_.text(to_string(race.passed) + " gates     " + to_string(race.perfect) + " perfect", 720, 308, 29, Mist,
        Center);
    auto best = records_[race.course].seconds;
    c_.text(finish && newBest_ ? "New personal best!"
            : best > 0         ? "Best    " + timer(best)
                               : "Sky Rush",
        720, 358, 33, Gold, Center);
    if (!finish) button(Action::Resume, { 526, 403, 388, 57 }, "Resume", Sprite::Head);
    button(Action::Retry, { 526, finish ? 403 : 472, 388, 57 }, "Retry course", Sprite::Star);
    if (finish) button(Action::NextCourse, { 526, 472, 388, 57 }, "Next course", Sprite::Trophy);
    button(Action::Courses, { 526, 541, 388, 57 }, "Course select", Sprite::Scroll);
    button(Action::Home, { 526, 610, 388, 57 }, "Main menu", Sprite::Wood);
    c_.text(finish
            ? (unlocked(6) ? "Aurora outfit unlocked" : "Complete all 3 courses for the Aurora outfit.")
            : "R    Restart        Esc    Resume",
        720, 704, 26, Mist, Center);
}

void Expedition::actions()
{
    auto slot = [&](int mid, Action action, const char* key, const char* label, Color c, float fill) {
        SDL_Rect area { mid - 87, 716, 174, 65 };
        glass(area, 224);
        hotkey(mid - 72, 743, key, label);
        c_.box({ mid - 70, 766, 140, 5 }, 0x2b4963, 2);
        if (fill > .02f) c_.fill({ mid - 70, 766, int(140 * fill), 5 }, c);
        buttons_.push_back({ area, action });
    };
    slot(535, Action::Jump, "Space", game_.gliding() ? "Glide" : "Jump", 0xb3eaff, game_.stamina / 100);
    slot(720, Action::Dash, "Shift", "Dash", Aqua, 1 - clamp01(game_.dashCooldown / DashDelay));
    if (rush_ && records_[rush_->course].seconds == 0)
        slot(905, Action::Photo, "H", "Photo", 0xb398ff, 1.f);
    else if (rush_)
        slot(905, Action::Ghost, "G", ghost() ? "Ghost on" : "Ghost off", 0xb398ff, ghost() ? 1.f : 0.f);
    else
        slot(905, Action::Pulse, "K", "Pulse", Gold,
            1 - clamp01(game_.realm.cooldown / game_.realm.recharge()));
}
}
