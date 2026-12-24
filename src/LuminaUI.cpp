#include "Expedition.hpp"
#include "RangeGuide.hpp"

#include <chrono>
#include <string_view>

namespace snakecraft::wild {
namespace {
using enum Align;
constexpr SDL_Rect Back { 35, 32, 153, 52 }, Clock { 879, 32, 244, 52 }, Film { 1138, 32, 264, 52 };
constexpr SDL_Rect Track { 1029, 712, 367, 63 }, Shutter { 1029, 642, 367, 56 }, Frame { 203, 32, 242, 52 };
constexpr int StripX = 54, StripY = 695, Pitch = 58;
constexpr const char* Hours[] { "Local light", "Daylight", "Golden hour", "Midnight" };
constexpr const char* Films[] { "Natural", "Honey", "Blue hour", "Silver" };
constexpr const char* Frames[] { "Orbit", "Portrait", "Overhead", "Glider" };
constexpr const char* Journal[] { "The first blossom fell up. The river followed.",
    "Bees sealed a summer afternoon in the heart of the spiral.",
    "In winter, the spires sing one note for every cub still lost.",
    "Close your eyes. The pearl remembers the sound of the sea.",
    "The smiths leave a crown of embers for the mountain each night.",
    "Every star in the well is a wish that somebody kept.",
    "The gate turns once for each dawn the desert has seen.",
    "No one steers the boats. A light at home calls each one back.",
    "The gardeners wind the clock when the last leaf falls.",
    "He carries a whole orchard to the clouds for spring.",
    "Listen between the thunderclaps. The storm is tuning up.",
    "At sunrise the last feather becomes a seed in Petalhome." };
static_assert(std::size(Journal) == RegionCount);

SDL_Rect stamp(int i)
{
    return { StripX + i * Pitch, StripY, 50, 50 };
}
}
void Expedition::openWonders()
{
    albumFrom_ = page_;
    albumPlayer_ = page_ == Page::RangeTitle ? 0 : std::min(chartPlayer_, range_.players - 1);
    albumRegion_ = page_ == Page::RangeTitle ? panorama_
        : page_ == Page::RangeMap            ? chartRegion_
                                             : range_.region(albumPlayer_);
    hour_ = film_ = 0;
    guides_ = true;
    menu(Page::RangeWonders);
    sound_->play(Cue::Select);
}
void Expedition::frameShot(int preset)
{
    framing_ = preset;
    float yaw = range_.snakes[0].yaw;
    switch (preset) {
    case 1: lens_ = { yaw + Pi + .42f, .18f, 4.1f }; break;
    case 2: lens_ = { yaw, 1.43f, 16.f }; break;
    case 3: lens_ = { yaw - 1.19f, .24f, 8.f }; break;
    default: lens_ = { rangeYaw_[0], .45f, 10.f }; break;
    }
}
void Expedition::studioView()
{
    float t = motion_ ? time_ : 0;
    if (page_ == Page::RangeWonders)
        island_.panorama(range_, t, albumRegion_, hour_, film_);
    else
        island_.rangeScene(range_, t, wearing_, 0, rangeYaw_[0], 1, &lens_, hour_, film_);
}
void Expedition::studioCapture()
{
    bool album = page_ == Page::RangeWonders;
    if (album && !(range_.wonders & (1u << albumRegion_))) {
        notify("Find this lookout to unlock its postcard");
        sound_->play(Cue::Error);
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(pictures_, ec);
    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch())
                     .count();
    std::string label = album ? WonderNames[albumRegion_] : "Evercoil";
    auto file = pictures_ / (label + "-" + std::to_string(stamp) + ".png");
    for (int n = 1; !ec && std::filesystem::exists(file, ec); ++n)
        file = pictures_ / (label + "-" + std::to_string(stamp) + "-" + std::to_string(n) + ".png");
    // Re-render the scene alone, so guides, notices and controls never enter a PNG.
    bool ok = !ec && c_.savePhoto(file, [&] { studioView(); });
    sound_->play(ok ? Cue::Photo : Cue::Error);
    notify(ok ? (album ? "Postcard saved" : "Photo saved") : "Could not save photo");
}
void Expedition::studioKey(SDL_Keycode k)
{
    bool album = page_ == Page::RangeWonders;
    if (k == SDLK_ESCAPE || k == (album ? SDLK_o : SDLK_h)) return menu(album ? albumFrom_ : Page::RangePlay);
    if (k == SDLK_TAB) {
        guides_ = !guides_;
        return;
    }
    if (k == SDLK_t)
        hour_ = (hour_ + 1) % 4;
    else if (k == SDLK_b)
        film_ = (film_ + 1) % 4;
    else if (k == SDLK_r) {
        hour_ = film_ = 0;
        if (!album) frameShot(0);
    } else if (k == SDLK_SPACE)
        return studioCapture();
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        if (!album) return studioCapture();
        if (albumFrom_ == Page::RangeTitle) rangeAction(Action::RangeBegin);
        range_.mark(albumPlayer_, lookoutAt(albumRegion_));
        chartPlayer_ = albumPlayer_;
        menu(Page::RangePlay);
        showRangeHud_ = true;
        sound_->play(Cue::Select);
        notify(std::string(albumPlayer_ ? "P2   Hold ." : "Hold E") + "   Follow the trail to "
            + WonderNames[albumRegion_]);
        return;
    } else if (album) {
        if (k == SDLK_LEFT || k == SDLK_a)
            albumRegion_ = (albumRegion_ + RegionCount - 1) % RegionCount;
        else if (k == SDLK_RIGHT || k == SDLK_d)
            albumRegion_ = (albumRegion_ + 1) % RegionCount;
        else
            return;
    } else if (k == SDLK_v)
        frameShot((framing_ + 1) % 4);
    else
        return adjustLens(k);
    sound_->play(Cue::Select);
}
void Expedition::studioClick(SDL_Point p)
{
    if (SDL_PointInRect(&p, &Back)) return studioKey(SDLK_ESCAPE);
    if (SDL_PointInRect(&p, &Clock)) return studioKey(SDLK_t);
    if (SDL_PointInRect(&p, &Film)) return studioKey(SDLK_b);
    if (SDL_PointInRect(&p, &Track)) return studioKey(SDLK_RETURN);
    if (page_ == Page::RangePhoto) {
        if (SDL_PointInRect(&p, &Frame)) studioKey(SDLK_v);
        return;
    }
    if (SDL_PointInRect(&p, &Shutter)) return studioCapture();
    for (int i = 0; i < RegionCount; ++i) {
        auto box = stamp(i);
        if (SDL_PointInRect(&p, &box)) {
            albumRegion_ = i;
            sound_->play(Cue::Select);
            return;
        }
    }
}
void Expedition::studioRender()
{
    studioView();
    if (!guides_) return;
    auto chip = [&](SDL_Rect rect, const char* key, std::string label, bool gold = false) {
        int x = rect.x, y = rect.y + rect.h / 2;
        if (gold) {
            c_.facet(rect, Ivory, 0xff8a25, 11);
            c_.facet(inset(rect, 2), 0xffee8e, 0xffb02e, 10);
        } else
            glass(rect, 225);
        int w = std::string_view(key).size() > 2 ? 78 : 37;
        c_.facet({ x + 12, y - 17, w, 34 }, gold ? 0xffc13b : 0x325377, gold ? 0xff9a32 : 0x173454, 7);
        c_.text(key, x + 12 + w / 2, y - 1, 23, gold ? Ink : Aqua, Center, w - 5);
        c_.text(label, x + 26 + w, y - 1, 28, gold ? Ink : Ivory, Left, rect.w - w - 38);
    };
    chip(Back, "Esc", "Back");
    chip(Clock, "T", Hours[hour_]);
    chip(Film, "B", Films[film_]);
    if (page_ == Page::RangePhoto) {
        chip(Frame, "V", Frames[framing_]);
        for (int x : { 35, 1404 })
            for (int y : { 112, 676 }) {
                c_.fill({ x < 720 ? x : x - 31, y, 33, 2 }, Ivory, 184);
                c_.fill({ x, y < 405 ? y : y - 31, 2, 33 }, Ivory, 184);
            }
        glass({ 35, 712, 976, 63 }, 216);
        c_.text("Drag   Orbit       Scroll   Zoom       R   Reset       Tab   Hide controls       H   Return",
            523, 742, 28, Ivory, Center, 936);
        chip(Track, "Enter", "Save photo", true);
        return;
    }
    int i = albumRegion_;
    bool seen = range_.wonders & (1u << i);
    glass({ 204, 32, 343, 52 }, 216);
    c_.text("WONDER ALBUM", 224, 57, 27, Gold);
    c_.text(std::to_string(std::popcount(range_.wonders)) + " / 12", 525, 57, 27, Ivory, Right);
    // A low gradient leaves the skylines clear even on the tallest monuments.
    for (int y = 492; y < ScreenH; ++y)
        c_.fill({ 0, y, ScreenW, 1 }, 0x061026, std::min(235, (y - 492) * 5 / 4));
    auto& pilot = range_.snakes[albumPlayer_];
    std::string player
        = albumFrom_ != Page::RangeTitle && range_.players == 2 ? (albumPlayer_ ? "P2     " : "P1     ") : "";
    c_.text(player + Planets[i].name + "     /     " + metres(rangeDistance(pilot.p, lookoutAt(i))), StripX,
        550, 30, Aqua, Left, 608, 2);
    c_.text(WonderNames[i], StripX, 598, 68, Ivory, Left, 860, 3);
    c_.text(Journal[i], StripX, 652, 29, Ivory, Left, 915, 2);
    for (int j = 0; j < RegionCount; ++j) {
        auto rect = stamp(j);
        bool found = range_.wonders & (1u << j);
        c_.facet(rect,
            i == j      ? Ivory
                : found ? Aqua
                        : 0x486789,
            i == j      ? Gold
                : found ? 0x188a94
                        : 0x274466,
            11);
        c_.facet(inset(rect, 2), i == j ? 0xffe888 : 0x183953, i == j ? 0xffa933 : 0x0b162f, 10);
        c_.text(std::to_string(j + 1), rect.x + 25, rect.y + 24, 28,
            i == j      ? Ink
                : found ? Aqua
                        : Ivory,
            Center);
        if (found) c_.sparkle(rect.x + 42, rect.y + 6, 7, Aqua);
    }
    c_.text("Left / Right    Browse          Tab    Hide controls          R    Reset lighting", StripX, 775,
        25, Mist);
    if (seen)
        chip(Shutter, "Space", "Save postcard");
    else {
        glass(Shutter, 217);
        c_.text("Visit to unlock    +12 dust", 1212, 669, 28, Gold, Center);
    }
    chip(Track, "Enter", albumFrom_ == Page::RangeTitle ? "Track in solo" : "Track lookout", true);
}
} // namespace snakecraft::wild
