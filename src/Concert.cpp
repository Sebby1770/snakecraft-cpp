#include "RangeScape.hpp"
#include "Expedition.hpp"
#include "RangeGuide.hpp"
#include "RangeLand.hpp"
#include "Sanctuary.hpp"
#include "WildSkies.hpp"
#include "WildSpirits.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
// Each phrase is a call and an answer, in four notes of the same pentatonic scale.
constexpr const char* Songs[RegionCount] { "1234321213234211", "2313213212432312", "4342321213432321",
    "1424342123412341", "1133224434142311", "3134231423432132", "2234142331213231", "4123432321234141",
    "1313232342423121", "1432143223431241", "4421324124313241", "1234213243421321" };
constexpr Color Tones[] { 0x70ecdf, 0xffc74a, 0xff8dba, 0xbfa7ff };
constexpr float Window = .19f;
float period(int region)
{
    return .575f - .015f * region;
}
int lane(int region, int note)
{
    return Songs[region][note] - '1';
}
float cueTime(int region, int note)
{
    return period(region) * (note + 4);
}
std::string num(int n)
{
    return std::to_string(n);
}
}

void Island::concertView(const Evercoil& g, float t, int region, float beat, bool finale)
{
    Vec3 center = Haven + Up * landHeight(Haven.x, Haven.z);
    Vec3 eye = center + Vec3 { 6.f * std::sin(.18f * t), 21, 68 };
    r.beginRange(eye, center + Up * 13, 53, .95f, .19f, t);
    wildSkies(r, center, t, .95f, .19f, t != 0);
    drawRangeLand(r, t, center);
    drawSanctuary(r, center, t, g);
    for (int j = 0; j < 52; ++j) {
        float a = j * 2.4f;
        auto at
            = center + forward(a) * (18 + 5 * (j % 6)) + Up * (6 + std::fmod(j * 7.34f + 1.65f * t, 43.f));
        auto c = Tones[(region + j) % 4];
        r.orb(at, { .37f, .63f, .37f }, c, 6, 4, .88f);
        r.sparkle(at, c, 1.2f + beat * .55f, 180, true);
    }
    auto hero
        = eye + r.aim * 22 + r.up * (3.25f + std::sin(1.6f * t) * .56f) + r.side * (4 * std::sin(.55f * t));
    drawSpirit(r, hero, Pi + .6f * std::cos(.55f * t), 14, region, t, true);
    if (finale) {
        for (int j = 0; j < 5; ++j) {
            auto at = center + Vec3 { (j - 2) * 24.f, 32.f + 12 * (j % 2), -23.f };
            float phase = std::fmod(t * .49f + j * .4f, 1.f);
            for (int k = 0; k < 32; ++k) {
                float a = k * (Pi / 16);
                auto v = at + Vec3 { std::sin(a), std::cos(a), .5f * std::cos(a * 8) } * (phase * 18)
                    - Up * (phase * phase * 6);
                r.sparkle(v, Tones[j % 4], 1.6f, int((1 - phase) * 240), true);
            }
        }
    }
    r.finish();
}

void Expedition::concertStep(float dt)
{
    auto& a = show_;
    if (a.paused) return;
    time_ += dt;
    if (!a.live) return;
    int r = songRegion_;
    a.now += std::min(dt, .25f);
    // Count in, then keep a quiet downbeat even when a lantern is missed.
    int beat = int(a.now / period(r));
    if (beat != a.beat && beat < 20) {
        a.beat = beat;
        sound_->play(beat < 4 ? Cue::CountIn : beat % 2 ? Cue::Upbeat : Cue::Downbeat);
    }
    a.feedback = std::max(0.f, a.feedback - dt);
    while (a.next < 16 && a.now > cueTime(r, a.next) + Window) {
        ++a.next;
        a.combo = 0;
        a.feedback = .22f;
        a.lane = -1;
    }
    if (a.now < cueTime(r, 16)) return;
    a.live = false;
    if (a.hits >= 12) {
        a.award = !(range_.chorus & (1u << r));
        if (a.award) {
            range_.chorus |= 1u << r;
            range_.dust = std::min(99999, range_.dust + 25);
            rangeSave();
        }
        sound_->play(Cue::Victory);
    } else
        sound_->play(Cue::LowBell);
}

void Expedition::concertKey(SDL_Keycode k)
{
    auto& a = show_;
    if (k == SDLK_ESCAPE || k == SDLK_n) return menu(concertFrom_);
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) {
        if (!a.live) {
            a = { };
            a.live = true;
        } else
            a.paused = !a.paused;
        return;
    }
    int note = k - SDLK_1;
    if (note < 0 || note > 3 || a.paused || !a.live || a.next >= 16) return;
    if (std::abs(a.now - cueTime(songRegion_, a.next)) > Window) return;
    a.feedback = .25f;
    if (note == lane(songRegion_, a.next)) {
        sound_->play(Cue(int(Cue::LowBell) + note));
        ++a.hits;
        a.longest = std::max(a.longest, ++a.combo);
        a.lane = note;
    } else {
        sound_->play(Cue::Error);
        a.lane = -1;
        a.combo = 0;
    }
    ++a.next;
}

void Expedition::concertMenu()
{
    auto& a = show_;
    int r = songRegion_;
    bool done = !a.live && a.next == 16;
    bool win = done && a.hits >= 12;
    float beat = motion_ ? 1 - std::fmod(a.now / period(r), 1.f) : 0;
    island_.concertView(range_, motion_ ? time_ : 0, r, beat, win);
    glass({ 36, 34, 181, 58 }, 215);
    c_.text("Esc    Back", 126, 62, 28, Ivory, Center);
    glass({ 1020, 32, 383, 98 }, 217);
    c_.text("Lantern concert", 1211, 58, 34, Gold, Center);
    c_.text(std::string(Spirits[r].name) + "    /    " + Spirits[r].course, 1211, 98, 27, Ivory, Center, 343);
    if (!a.live || a.paused) {
        glass({ 340, 427, 760, 329 }, 235);
        std::string title = a.paused ? "Intermission"
            : win                    ? "The lanterns rise"
            : done                   ? "One more verse"
                                     : "Play with " + std::string(Spirits[r].name);
        c_.text(title, 720, 483, 63, Gold, Center, 702);
        std::string line = done ? num(a.hits) + " / 16 notes       Best streak    " + num(a.longest)
                                : "Press 1 to 4 or click a lane as a note reaches the gold line.";
        c_.text(line, 720, 550, 31, Ivory, Center, 714);
        bool earned = range_.chorus & (1u << r);
        auto hint = a.award ? "+25 dust    Golden wings and faster dashes with this guardian"
            : earned        ? "Golden wings earned. Play again for a perfect streak."
                            : "Light 12 of 16 lanterns to earn golden wings.";
        c_.text(hint, 720, 595, 29, Aqua, Center, 704);
        c_.facet({ 480, 653, 480, 63 }, 0xfff294, 0xffaa27, 13);
        c_.text(a.paused ? "Enter    Resume"
                : done   ? "Enter    Play again"
                         : "Enter    Start concert",
            720, 683, 34, Ink, Center);
        return;
    }
    glass({ 378, 416, 684, 355 }, 213);
    for (int j = 0; j < 4; ++j) {
        int x = 475 + j * 163;
        auto tone = Tones[j];
        c_.fill({ x - 77, 432, 155, 316 }, tone, 19);
        c_.facet({ x - 70, 691, 140, 56 }, a.feedback && j == a.lane ? Ivory : tone, tone, 12);
        c_.text(num(j + 1), x, 717, 37, Ink, Center);
        if (a.feedback && j == a.lane) c_.glow(x, 670, 100, tone, int(a.feedback * 800));
    }
    c_.fill({ 394, 664, 652, 4 }, Gold);
    for (int j = a.next; j < 16; ++j) {
        int n = lane(r, j), x = 475 + n * 163;
        int y = 666 + int(103 * (a.now - cueTime(r, j)) / period(r));
        if (y < 448) break;
        c_.facet({ x - 55, y - 21, 110, 42 }, Ivory, Tones[n], 16);
        c_.text(num(n + 1), x, y - 2, 31, Ink, Center);
    }
    glass({ 56, 560, 270, 160 }, 215);
    c_.text("LIGHTS", 191, 591, 29, Mist, Center);
    c_.text(num(a.hits) + " / 16", 191, 647, 57, Gold, Center);
    c_.text("Goal   12", 191, 692, 26, Ivory, Center);
    glass({ 1114, 560, 270, 160 }, 215);
    c_.text("STREAK", 1249, 591, 29, Mist, Center);
    c_.text(num(a.combo), 1249, 647, 57, Aqua, Center);
    c_.text("Space    Pause", 1249, 692, 25, Ivory, Center);
    if (a.beat < 4 || a.feedback > 0) {
        glass({ 569, 334, 302, 61 }, 212);
        c_.text(a.beat < 4    ? num(4 - std::max(0, a.beat))
                : a.lane >= 0 ? "In tune!"
                              : "Miss",
            720, 362, 36, a.lane < 0 && a.beat >= 4 ? Coral : Ivory, Center);
    }
}
} // namespace snakecraft::wild
