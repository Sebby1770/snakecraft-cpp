#include "Expedition.hpp"
#include <cmath>

namespace snakecraft::wild {
namespace {
using enum Align;
std::string seconds(float time)
{
    if (time <= 0) return "No time";
    int hundredths = int(std::round(time * 100));
    return std::to_string(hundredths / 100) + "." + (hundredths % 100 < 10 ? "0" : "")
        + std::to_string(hundredths % 100) + " s";
}
}

void Expedition::postOffice()
{
    backdrop();
    glass({ 61, 65, 553, 678 }, 219);
    c_.text("S K Y   P O S T", 338, 126, 54, Gold, Center);
    c_.text("Collect the blue letters.", 338, 196, 32, Ivory, Center);
    c_.text("Deliver to red postboxes.", 338, 234, 32, Ivory, Center);
    for (int i = 0; i < 3; ++i) {
        auto best = times_.best[i];
        auto& route = PostRoutes[i];
        button(Action::RunPost, { 96, 287 + i * 83, 485, 65 }, route.name,
            best && best <= route.gold ? Sprite::Trophy : Sprite::Scroll, seconds(best));
    }
    button(Action::Harbor, { 96, 543, 485, 62 }, "Back to Skyhold", Sprite::Head, "Esc");
    if (focus_ < 3) {
        auto& route = PostRoutes[focus_];
        c_.text(std::to_string(route.stops) + " stops   /   " + std::to_string(int(route.limit)) + " seconds",
            338, 649, 31, Aqua, Center);
        c_.text("Gold  " + seconds(route.gold) + "     Silver  " + seconds(route.silver), 338, 695, 28, Gold,
            Center);
    }
    glass({ 751, 613, 631, 123 });
    c_.text("Fly through green rings for a boost", 1067, 650, 32, Lime, Center);
    c_.text("Shield against storms or lose two seconds", 1067, 698, 28, Ivory, Center);
}

void Expedition::postDialog()
{
    const auto& run = *post_;
    if (page_ == Page::SkyPause) {
        glass({ 475, 189, 490, 421 }, 227);
        c_.text("Mail run paused", 720, 254, 43, Gold, Center);
        button(Action::SkyResume, { 513, 316, 414, 65 }, "Resume", Sprite::Head, "Esc");
        button(Action::RetryPost, { 513, 399, 414, 65 }, "Restart", Sprite::Star);
        button(Action::PostOffice, { 513, 482, 414, 65 }, "Change route", Sprite::Scroll);
        return;
    }
    const auto& route = PostRoutes[run.route];
    constexpr const char* awards[] { "Time up", "Bronze medal", "Silver medal", "Gold medal" };
    glass({ 305, 183, 830, 438 }, 230);
    c_.text(route.name, 720, 239, 34, Aqua, Center);
    c_.text(awards[run.medal()], 720, 307, 55, Gold, Center);
    c_.text(seconds(run.time()) + "    /    " + std::to_string(run.boosts) + " boosts    /    "
            + std::to_string(run.strikes) + " storms hit",
        720, 383, 32, Ivory, Center);
    c_.text(personalBest_ ? "New personal best!" : "Best   " + seconds(times_.best[run.route]), 720, 440, 29,
        Aqua, Center);
    button(Action::RetryPost, { 350, 503, 347, 66 }, "Fly again", Sprite::Head);
    button(Action::PostOffice, { 743, 503, 347, 66 }, "Routes", Sprite::Scroll);
}

void Expedition::postStep(float dt)
{
    auto& run = *post_;
    run.step(dt, pilot_);
    sound_->setSky(run.warning() > .1f ? 1 : 0);
    for (auto cue : run.flight.events) {
        switch (cue) {
        case SkyEvent::Gate:
            sound_->play(Cue::Gate);
            break;
        case SkyEvent::Hit:
            sound_->play(Cue::Hurt);
            notify("Storm!   +2 seconds");
            break;
        case SkyEvent::Reflected:
            sound_->play(Cue::Perfect);
            notify("Storm blocked!");
            break;
        case SkyEvent::Dash:
            sound_->play(Cue::Dash);
            break;
        case SkyEvent::Shield:
            sound_->play(Cue::Shield);
            break;
        case SkyEvent::Arrival:
            sound_->play(Cue::Quest);
            notify(run.carrying() ? "Letter collected" : "Delivered!");
            break;
        default:
            break;
        }
    }
    if (run.state == PostState::Flying) return;
    personalBest_ = times_.record(run);
    if (!postCorrupt_ && (personalBest_ || postError_)) postError_ = !times_.save(data_);
    menu(Page::SkyResult);
    sound_->play(run.state == PostState::Finished ? Cue::Victory : Cue::Over);
}
} // namespace snakecraft::wild
