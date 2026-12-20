#include "Expedition.hpp"
#include "FlightFX.hpp"
#include "Planets.hpp"
#include "Postcards.hpp"
#include "StarBeasts.hpp"

#include <bit>
#include <cmath>

namespace snakecraft::wild {
namespace {
    using enum Align;
    constexpr SDL_Rect Launch { 120, 432, 366, 66 };
    constexpr SDL_Rect PreviousPlanet { 1120, 26, 48, 48 }, NextPlanet { 1336, 26, 48, 48 };

    void arrow(Canvas& c, SDL_Rect rect, int direction)
    {
        int x = rect.x + rect.w / 2, y = rect.y + rect.h / 2;
        for (int i = -8; i <= 8; ++i)
            c.fill({ x - 2 + direction * (4 - std::abs(i)), y + i, 5, 1 }, Ivory);
    }
} // namespace

void Island::launchScene(float t, std::size_t outfit, int world, float rotation, bool duo)
{
    time_ = t;
    preview_ = true;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    float drift = std::sin(t * 1.56f);
    r.beginCosmos({ 0, 5, 51 }, { -15, -5.2f, 0 }, 46, world, t);
    float yaw = rotation + .095f * t;
    drawPlanet(r, world, right(yaw), Up, -forward(yaw), t, 3, true);

    // Two luminous ribbons sweep in front of the planet and vanish behind it.
    auto orbit = [](float a, float radius) {
        return Vec3 { radius * std::cos(a), radius * (.35f * std::cos(a) - .18f * std::sin(a)),
            radius * std::sin(a) };
    };
    for (int i = 0; i < 144; ++i) {
        float a = 2 * Pi * i / 144, b = 2 * Pi * (i + 1) / 144;
        r.pole(orbit(a, 17.6f), orbit(b, 17.6f), .068f, .068f, 0xffd096, 5, 1);
        if (i % 3) r.pole(orbit(a, 18.2f), orbit(b, 18.2f), .042f, .042f, 0xff93de, 4, 1);
        if (!(i % 12)) {
            Vec3 gem = orbit(a + .17f * t, 17.6f);
            starGem(r, gem, .57f, t + i);
            r.sparkle(gem, Gold, 1.8f, 195, true);
        }
    }

    auto pilot = [&](Vec3 head, float sign) {
        std::vector<Vec3> path;
        for (int i = 0; i < 49; ++i) {
            float s = i * .32f;
            path.push_back(head
                + Vec3 { sign * (.7f * s + .28f * std::sin(1.36f * s)),
                    .48f * (std::sin(1.31f * s - t) + std::sin(t)) - .05f * s, -.79f * s });
        }
        snake(path, sign * (-2.52f + .055f * drift), false, false);
    };
    pilot({ -1.08f, 4.06f + .105f * drift, 45.05f }, 1);
    if (duo) {
        suit_ = Outfits[outfit == 2 ? 1 : 2];
        pilot({ .87f, 4.98f - .15f * drift, 43.15f }, -1);
    } else {
        starCub(r, { 2.34f, 3.15f - .13f * drift, 42.3f }, Up, normalized(Vec3 { -.58f, .1f, 1 }), world,
            1.18f, t, 1);
    }
    for (int i = 0; i < 4; ++i) {
        Vec3 p { -3.72f + i * .55f, 5.05f + i * .53f + .1f * std::sin(t + i), 42.7f - i * .82f };
        starGem(r, p, .15f + i * .065f, t + i);
    }
    r.finish();
}

void Island::raceCover(float t, std::size_t outfit)
{
    time_ = t;
    preview_ = true;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    Vec3 eye { 0, 18, 26 };
    r.beginSky(eye, { 0, 16.8f, 16 }, 46, .77f, .62f, t);
    r.aurora(t);
    SkyRush course;
    course.gates = { { { 4.8f, 18.65f, 11 }, 3.45f, -.38f }, { { 12, 18, 4 }, 3.2f, -.53f },
        { { 21, 17, -4 }, 3.2f, -.6f } };
    drawCourse(r, course, nullptr, eye, t);
    std::vector<Vec3> body;
    for (int i = 0; i < 35; ++i) {
        float u = .4f * i;
        body.push_back({ .98f + u * .42f, 17.52f + .22f * std::sin(t * 2 - u) + u * .063f, 20 - u * .91f });
    }
    wings(r, body[3], -2.65f, t, Aqua);
    snake(body, -2.65f, false, false);
    for (int i = 0; i < 70; ++i) {
        float a = i * 2.4f, z = std::fmod(i * 1.13f + t * 7, 15.f);
        Vec3 p { 2 + 4 * std::cos(a), 18 + 4 * std::sin(a), 6 + z };
        r.pole(p, p + Vec3 { 0, 0, .86f }, .019f, .002f, i % 3 ? Aqua : Ivory, 4, 1);
    }
    r.finish();
}

void Expedition::browseGlobe(int step)
{
    homeWorld_ = (homeWorld_ + step + PlanetCount) % PlanetCount;
    globeSpin_ = 0;
    sound_->play(Cue::Select);
}

bool Expedition::menuPointer(const SDL_Event& event)
{
    if (buttons_.empty()) return false;
    bool click = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT;
    if (page_ == Page::Planets || page_ == Page::Crew) {
        if (!click) return false;
        SDL_Point p { event.button.x, event.button.y };
        if (!SDL_PointInRect(&p, &ChangeSector)) return false;
        sectorTab();
        return true;
    }
    if (page_ != Page::Home) return false;
    auto action = buttons_.at(focus_).action;
    if (click) {
        SDL_Point p { event.button.x, event.button.y };
        if (SDL_PointInRect(&p, &Launch)) {
            activate(action);
            return true;
        }
        SDL_Rect selector { PreviousPlanet.x, PreviousPlanet.y,
            NextPlanet.x - PreviousPlanet.x + NextPlanet.w, PreviousPlanet.h };
        if (action == Action::StarHub && SDL_PointInRect(&p, &selector)) {
            browseGlobe(SDL_PointInRect(&p, &PreviousPlanet) ? -1 : 1);
            return true;
        }
    }
    if (action == Action::StarHub && event.type == SDL_MOUSEMOTION && event.motion.x > 560
        && event.motion.y < 550 && (event.motion.state & SDL_BUTTON_LMASK)) {
        globeSpin_ = std::remainder(globeSpin_ + event.motion.xrel * .008f, 2 * Pi);
        return true;
    }
    return false;
}

void Expedition::homeScene(Action a)
{
    float t = motion_ ? time_ : 0;
    // The mixer crossfades the actual scores as the player browses.
    sound_->setCosmos(
        a == Action::StarHub || a == Action::StarDuo || a == Action::Help || a == Action::Options ? 0 : -1);
    sound_->setSky(a == Action::Harbor ? 0 : a == Action::Courses ? 1 : -1);
    sound_->setOcean(a == Action::Chart ? 0 : -1);
    sound_->setStory(a == Action::Book);
    switch (a) {
    case Action::Harbor: island_.skyWorld(sky_, t, 0, wearing_, SkyView::Title); break;
    case Action::Chart: island_.ocean(dive_, t, 0, wearing_, DiveView::Title); break;
    case Action::Book: island_.storyView(game_, tale_, t, wearing_, true); break;
    case Action::New:
    case Action::Load:
    case Action::Wardrobe: island_.draw(game_, t, 0, 1, true, wearing_); break;
    case Action::Classic: c_.backdrop(t); break;
    case Action::Courses: island_.raceCover(t, wearing_); break;
    default: island_.launchScene(t, wearing_, homeWorld_, globeSpin_, a == Action::StarDuo); break;
    }
}

void Expedition::home()
{
    struct Entry {
        Action action;
        const char *name, *description;
        SceneArt art = SceneArt::Galaxy;
        Sprite icon = Sprite::Count;
    };
    // Retain the keyboard order of the original launch menu.
    static constexpr Entry entries[] { { Action::Load, "Continue", "Return to your last saved Survival camp.",
                                           SceneArt::Cabin },
        { Action::StarHub, "Starcoil", "Rescue 36 cubs across twelve living planets.", SceneArt::Galaxy },
        { Action::Harbor, "Skyhold", "Rebuild your town and fly with a dragon.", SceneArt::Keep },
        { Action::Chart, "Tidebound", "Dive below the waves to save Bellhaven.", SceneArt::Reef },
        { Action::Book, "Whalesong", "Follow a lost skywhale through five chapters.", SceneArt::Whale },
        { Action::New, "Survival", "Start fresh. Build a camp and survive three nights.", SceneArt::Camp },
        { Action::Courses, "Sky Rush", "Race the clock and beat your own ghost.", SceneArt::Race },
        { Action::Wardrobe, "Wardrobe", "Try on the outfits you have discovered.", { }, Sprite::Head },
        { Action::Help, "How to play", "Learn the controls for survival on the island.", { },
            Sprite::Scroll },
        { Action::Options, "Settings", "Adjust sound, motion and display.", { }, Sprite::Gear },
        { Action::Classic, "Classic 2D", "Mine, build and rewind in a pixel valley.", SceneArt::Classic },
        { Action::StarDuo, "Co-op", "Play Starcoil together on one keyboard.", { }, Sprite::Shield } };
    int first = saved_ ? 0 : 1;
    const auto& choice = entries[focus_ + first];
    homeScene(choice.action);
    float t = motion_ ? time_ : 0;
    backdrop();
    for (int i = 0; i < 93; ++i) {
        float u = i / 92.f;
        c_.fill({ 0, 440 + 4 * i, ScreenW, 4 }, 0x060d26, int(253 * std::min(1.f, u * 1.6f)));
    }
    if (choice.action == Action::StarHub) {
        glass({ PreviousPlanet.x, 26, 264, 48 }, 194);
        arrow(c_, PreviousPlanet, -1);
        arrow(c_, NextPlanet, 1);
        c_.text(Planets[homeWorld_].name, 1252, 49, 28, Ivory, Center, 164);
    }
    constexpr int cx = 303;
    int top = 55 + int(3 * std::sin(t * 1.7f));
    c_.glow(cx, top + 115, 342, 0x2b8adb, 110);
    c_.logo(cx - 214, top, 11, true, true);
    crest(cx, top - 9, Gold);
    int sub = top + 279;
    c_.text("F A R F I E L D", cx, sub, 43, Gold, Center, 286, 3);
    for (int side : { -1, 1 }) {
        int x = cx + side * 149;
        c_.sparkle(x, sub + 1, 9, Ivory);
        c_.line(x + 16 * side, sub, cx + 222 * side, sub, Gold);
        c_.sparkle(cx + 225 * side, sub, 4, Gold);
        int sx = cx + side * 217, sy = top + (side == 1 ? 178 : 42);
        c_.glow(sx, sy, 48, 0xffffac, 154);
        c_.sparkle(sx, sy, 12 + int(4 * std::sin(2.3f * t + side)), Ivory);
    }
    c_.text(choice.description, cx, 390, 32, Ivory, Center, 504, 2);
    c_.glow(cx, 469, 228, 0xff8d38, 62);
    c_.facet({ Launch.x, Launch.y + 5, Launch.w, Launch.h }, 0x863e40, 0x702933, 16);
    c_.facet(Launch, 0xfffdd4, 0xffb53d, 16);
    c_.facet(inset(Launch, 3), 0xffec86, 0xffab2d, 14);
    for (int i = -10; i <= 10; ++i)
        c_.fill({ 153, 466 + i, 15 - std::abs(i) * 4 / 3, 1 }, 0x542a20);
    std::string verb = choice.icon != Sprite::Count || choice.action == Action::Load ? "" : "Play ";
    c_.text(verb + choice.name, 262, 462, 38, 0x32172a, Center, 175);
    c_.facet({ 373, 446, 92, 38 }, 0x552f31, 0x2f1925, 7);
    c_.text("Enter", 419, 463, 27, Ivory, Center);

    const int count = saved_ ? 8 : 7;
    const int stride = 1360 / count;
    int shortcut = 0;
    for (int i = first; i < int(std::size(entries)); ++i) {
        const auto& entry = entries[i];
        bool active = i == first + focus_;
        if (entry.icon != Sprite::Count) {
            int x = 619 + 200 * shortcut++;
            SDL_Rect box { x, 739, 188, 51 };
            buttons_.push_back({ box, entry.action });
            c_.facet(box, active ? 0xffe48b : 0x294060, active ? 0xffab2b : 0x122342, 11);
            icons_.icon(entry.icon, x + 29, 764, 30);
            c_.text(entry.name, x + 52, 762, 28, active ? Ink : Ivory, Left, 125);
            continue;
        }
        int slot = int(entry.art);
        int column = entry.action == Action::Load ? 0 : slot + int(saved_);
        int x = 46 + column * stride;
        SDL_Rect a { x, 568, stride - 12, 138 };
        buttons_.push_back({ { x, 551, a.w, 155 }, entry.action });
        if (active) a.y -= 13;
        int center = a.x + a.w / 2;
        if (active) {
            c_.glow(center, a.y + 62, 168, 0xefab46, 100);
            int y = a.y - 17 + int(3 * std::sin(t * 4));
            for (int k = 0; k < 10; ++k)
                c_.fill({ center - 12 + k, y + k, 25 - 2 * k, 2 }, Gold);
        }
        c_.facet(inset(a, active ? -4 : -1), active ? Ivory : 0x738ab1, active ? 0xffb230 : 0x28385f, 9);
        c_.facet(a, active ? 0xfff0ae : 0x243b62, active ? 0xffb234 : 0x101b35, 8);
        if (!postcards_[slot]) postcards_[slot] = postcard(c_, entry.art);
        SDL_Rect image { x + 5, a.y + 5, a.w - 10, 88 };
        c_.blit(postcards_[slot].get(), image);
        if (!active) c_.fill(image, 0x191441, 40);
        c_.text(entry.name, center, a.y + 114, 32, active ? Ink : Ivory, Center, a.w - 14);
    }
    c_.fill({ 46, 722, 1348, 1 }, 0x445775);
    hotkey(47, 764, "A D", "Browse");
    hotkey(220, 764, "M", music_ ? "Mute music" : "Play music");
    hotkey(435, 764, "Esc", "Evercoil");
}
} // namespace snakecraft::wild
