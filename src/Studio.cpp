#include "Expedition.hpp"

#include <bit>
#include <chrono>

namespace snakecraft::wild {

void Expedition::backdrop()
{
    for (int i = 0; i < 180; ++i) {
        float v = clamp01(1.f - (i - 48) / 123.f);
        c_.fill({ 4 * i, 0, 4, ScreenH }, 0x07132b, int(223 * v * v * (3 - 2 * v)));
    }
}

SDL_Rect Expedition::swatch(std::size_t i)
{
    return { 312 + int(i) * 50 - 25 * (int(Outfits.size()) - 1) - 24, 363, 48, 54 };
}

void Expedition::wardrobe()
{
    backdrop();
    using enum Align;
    const auto& suit = Outfits[browsing_];
    constexpr int center = 312;
    c_.text("Wardrobe", center, 115, 80, Gold, Center, 452, 4);
    c_.text(
        std::to_string(std::popcount(owned_)) + " of " + std::to_string(Outfits.size()) + " outfits unlocked",
        center, 185, 31, Ivory, Center);
    c_.panel({ 22, 253, 580, 291 }, 0x0f223e, 0x496693);
    c_.text(suit.name, center, 316, 56, suit.scales, Center, 422, 2);
    for (int i = 0; i < int(Outfits.size()); ++i) {
        auto area = swatch(i);
        int x = area.x + area.w / 2;
        const auto& option = Outfits[i];
        bool selected = i == int(browsing_);
        c_.box(area, selected ? Gold : 0x365373, 9);
        c_.box({ x - 23, 367, 46, 46 }, Ink, 7);
        c_.box({ x - 20, 370, 40, 40 }, option.scales, 6);
        c_.box({ x - 15, 375, 30, 7 }, option.highlight, 3);
        c_.box({ x - 15, 398, 30, 7 }, option.spots, 3);
        if (!unlocked(i)) {
            c_.box({ x - 8, 380, 16, 15 }, Ink, 4);
            c_.box({ x - 5, 383, 10, 9 }, option.scales, 3);
            c_.box({ x - 11, 389, 22, 15 }, Ink, 2);
            c_.box({ x - 2, 392, 4, 8 }, Gold, 2);
        }
        if (selected) c_.box({ x - 14, 423, 28, 4 }, Gold, 2);
    }
    const char* status = !unlocked(browsing_) ? "Locked" : wearing_ == browsing_ ? "Equipped" : "Unlocked";
    c_.text(status, center, 465, 31, unlocked(browsing_) ? Aqua : Gold, Center);
    c_.text(suit.goal, center, 506, 27, Ivory, Center, 418);
    auto control = [&](Action action, int x, int width, const char* text) {
        bool active = action == Action::Equip;
        c_.panel({ x, 570, width, 60 }, active ? Gold : Slate, active ? 0xd47741 : 0x49708f);
        c_.text(text, x + width / 2, 600, 31, active ? Ink : Ivory, Center, width - 14);
        buttons_.push_back({ { x, 570, width, 60 }, action });
    };
    control(Action::Previous, 75, 109, "Prev");
    control(Action::Equip, 198, 228,
        !unlocked(browsing_)        ? "How to unlock"
            : wearing_ == browsing_ ? "Done"
                                    : "Equip");
    control(Action::Next, 440, 109, "Next");
    c_.text("A / D   Browse     Enter   Select     Esc   Back", center, 696, 25, Mist, Center);
    buttons_.push_back({ { center - 67, 727, 134, 43 }, Action::Back });
    c_.text("Back", center, 747, 31, Ivory, Center);
}

void Expedition::capturePhoto()
{
    shutter_ = false;
    std::error_code ec;
    std::filesystem::create_directories(pictures_, ec);
    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch())
                     .count();
    auto file = pictures_ / ("Snakecraft-" + std::to_string(stamp) + ".png");
    while (!ec && std::filesystem::exists(file, ec))
        file = pictures_ / ("Snakecraft-" + std::to_string(++stamp) + ".png");
    if (!ec && c_.savePhoto(file, [&] {
            if(starPhoto_){
                island_.starWorld(stars_,motion_?time_:0,wearing_,StarView::Play,0,&lens_);
                return;
            }
            if (skyPhoto_) {
                island_.skyWorld(skyhold(), motion_ ? time_ : 0, angle_, wearing_, SkyView::World, &lens_, -1, post());
                return;
            }
            if (divePhoto_) {
                island_.ocean(dive_, motion_ ? time_ : 0, angle_, wearing_, DiveView::Swim, &lens_);
                return;
            }
            island_.draw(game_, motion_ ? time_ : 0, 0, 1, false, wearing_, &lens_, -1, Form::Hatchling,
                false, race(), ghost(), withNori(), nullptr, withTavi());
        })) {
        sound_->play(Cue::Photo);
        notify(pictures_.filename() == "Snakecraft" ? "Saved in Pictures / Snakecraft" : "Photo saved");
    } else
        notify("Could not save photo");
}

void Expedition::photo()
{
    if (shutter_) capturePhoto();
    if (!guides_) return;
    glass({ 32, 31, 212, 59 });
    icons_.icon(Sprite::Star, 67, 60, 30);
    c_.text("Photo Mode", 98, 60, 32, Gold);
    glass({ 295, 733, 850, 54 });
    c_.text("Drag   Orbit      Scroll   Zoom      Tab   Hide", 557, 759, 27, Ivory, Align::Center, 488);
    c_.text("Enter   Save PNG", 905, 759, 27, Gold, Align::Center, 188);
    c_.text("Esc   Back", 1075, 759, 27, Ivory, Align::Center, 123);
    buttons_.push_back({ { 806, 733, 198, 55 }, Action::Shutter });
    buttons_.push_back({ { 1005, 733, 140, 55 }, Action::ReturnGame });
}

} // namespace snakecraft::wild
