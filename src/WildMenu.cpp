#include "Expedition.hpp"
#include "RangeGuide.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
std::string num(int i)
{
    return std::to_string(i);
}
constexpr Color Rose = 0xff92c6;
}

void Expedition::browseSongs(int direction)
{
    songRegion_ = (songRegion_ + RegionCount + direction) % RegionCount;
    notice_.clear();
    focus_ = 0;
    sound_->play(Cue::Select);
}

void Expedition::wildParty(int player)
{
    if (journalFrom_ == Page::RangeTitle || range_.players < 2) return;
    songPlayer_ = player;
    focus_ = 0;
    notice_.clear();
    sound_->play(Cue::Select);
}

void Expedition::wildAction(Action a)
{
    auto& g = range_;
    switch (a) {
    case Action::Concert:
        if (page_ == Page::RangeHaven) {
            auto friendId = g.snakes[songPlayer_].spirit;
            if (friendId >= 0)
                songRegion_ = friendId;
            else
                for (int j = 0; j < RegionCount; ++j)
                    if (g.best[j]) {
                        songRegion_ = j;
                        break;
                    }
        }
        if (!g.best[songRegion_]) {
            notify("Finish a sky trail to learn its song");
            return;
        }
        concertFrom_ = page_;
        show_ = { };
        menu(Page::RangeConcert);
        sound_->play(Cue::SkyBell);
        break;
    case Action::Songs:
    case Action::HavenMenu:
        if (page_ != Page::RangeSongs && page_ != Page::RangeHaven) {
            journalFrom_ = page_ == Page::RangeMap ? Page::RangePlay : page_;
            songPlayer_ = page_ == Page::RangeMap ? chartPlayer_ : 0;
            songRegion_ = page_ == Page::RangeMap                      ? chartRegion_
                : page_ == Page::RangeTitle                            ? panorama_
                : g.snakes[songPlayer_].target.kind == RangeGoal::Song ? g.snakes[songPlayer_].target.region
                                                                       : g.region(songPlayer_);
        }
        menu(a == Action::Songs ? Page::RangeSongs : Page::RangeHaven);
        sound_->play(a == Action::Songs ? Cue::SkyBell : Cue::Town);
        break;
    case Action::CloseJournal: menu(journalFrom_); break;
    case Action::Bond:
        if (!g.bond(songPlayer_, songRegion_)) {
            sound_->play(Cue::Error);
            notify("Finish the trail to earn this bond");
        } else {
            sound_->play(Cue::Evolve);
            rangeSave();
            notify(g.snakes[songPlayer_].spirit < 0
                    ? "Bond rested"
                    : std::string(Spirits[songRegion_].name) + " will fly with you");
        }
        break;
    case Action::BuildHaven: {
        if (focus_ < 0 || focus_ >= int(std::size(Projects))) return;
        auto& project = Projects[focus_];
        if (g.built(focus_)) {
            notify(project.effect);
            return;
        }
        if (!g.build(focus_)) {
            sound_->play(Cue::Error);
            notify(g.cubs() < project.cubs
                    ? "Rescue " + num(project.cubs - g.cubs()) + " more to start building"
                    : "Collect " + num(project.price - g.dust) + " more stardust");
        } else {
            sound_->play(g.buildings == AllBuildings ? Cue::Victory : Cue::Build);
            rangeSave();
            notify(std::string(project.name) + " complete!");
        }
        break;
    }
    case Action::TrackHaven:
    case Action::RaceTogether:
    case Action::FlySong: {
        bool together = a == Action::RaceTogether;
        if (journalFrom_ == Page::RangeTitle) {
            g.setPlayers(together ? 2 : 1);
            for (int j = 0; j < g.players; ++j)
                rangeYaw_[j] = g.snakes[j].yaw;
        }
        if (a == Action::TrackHaven)
            g.mark(songPlayer_, Haven);
        else if (together) {
            for (int j = 0; j < g.players; ++j)
                g.startSong(j, songRegion_);
        } else
            g.startSong(songPlayer_, songRegion_);
        menu(Page::RangePlay);
        sound_->play(Cue::Launch);
        rangeSave();
        notify(a == Action::TrackHaven ? "Follow the trail home to Haven"
                : together             ? "Hold E and period to follow the gates"
                                       : "Hold E to fly the trail    Shift to dash");
        break;
    }
    default: break;
    }
}

void Expedition::songMenu()
{
    auto& g = range_;
    int r = songRegion_;
    auto& spirit = Spirits[r];
    bool duo = journalFrom_ != Page::RangeTitle && g.players == 2;
    bool bonded = g.snakes[songPlayer_].spirit == r;
    bool gold = g.best[r] && g.best[r] <= goldTime(r);
    auto tint = RegionColor[r];
    island_.songView(g, motion_ ? time_ : 0, r);
    // Leave the guardian in the sky. The row of lights is also a direct selector.
    glass({ 38, 37, 363, 79 }, 218);
    crest(107, 78, tint);
    c_.text("Sky trails", 179, 74, 49, Ivory, Left);
    glass({ 436, 48, 370, 58 }, 207);
    c_.text(num(g.songs()) + " / 12 bonds       " + num(g.medals()) + " gold", 621, 76, 29, Gold, Center);
    glass({ 46, 593, 764, 153 }, 222);
    c_.text(spirit.name, 428, 622, 47, Ivory, Center);
    c_.text(g.best[r] ? spirit.memory : spirit.call, 428, 663, 29, tint, Center, 714);
    for (int j = 0; j < RegionCount; ++j) {
        int x = 131 + j * 54;
        auto color = g.best[j] ? g.best[j] <= goldTime(j) ? Gold : Lime : Mist;
        if (j == r) {
            c_.glow(x, 710, 39, tint, 210);
            c_.circle(x, 710, 24, Ivory);
        }
        c_.circle(x, 710, 21, Ink);
        c_.circle(x, 710, 18, j == r ? tint : 0x253953);
        c_.text(num(j + 1), x, 708, 26, j == r ? Ink : color, Center);
        if (g.best[j]) c_.sparkle(x + 15, 697, 7, color);
    }
    for (int j : { -1, 1 })
        c_.text(j < 0 ? "<" : ">", 428 + 347 * j, 708, 39, Gold, Center);
    glass({ 245, 754, 366, 38 }, 200);
    c_.text("Left / Right    Change trail", 428, 771, 26, Ivory, Center, 336, 1);

    glass({ 854, 40, 538, 730 }, 238);
    c_.text(Planets[r].name, 892, 88, 35, tint);
    c_.text(duo ? (songPlayer_ ? "P2    Switch 1" : "P1    Switch 2") : "TRAIL  " + num(r + 1), 1352, 87, 26,
        duo ? (songPlayer_ ? Rose : Aqua) : Mist, Right);
    c_.text(spirit.course, 892, 145, 58, Ivory, Left, 458);
    if (g.chorus & (1u << r)) {
        c_.glow(1336, 143, 41, Gold, 210);
        icons_.icon(Sprite::Note, 1336, 143, 34);
    }
    c_.text("Fly through nine gates. Beat the guardian for gold.", 892, 193, 26, Mist, Left, 457);
    for (int j = 0; j < 2; ++j) {
        int x = 890 + j * 238;
        c_.facet({ x, 229, 222, 89 }, 0x1f3a55, 0x0c2036);
        c_.text(j ? "Gold pace" : "Best time", x + 111, 252, 25, j ? Gold : Mist, Center);
        c_.text(songTime(j ? goldTime(r) : g.best[r]), x + 111, 291, 35, j || gold ? Gold : Ivory, Center);
    }
    c_.text(Aspects[r % 4], 892, 362, 35, Ivory);
    c_.text(bonded      ? "Active"
            : g.best[r] ? "Befriended"
                        : "+18 dust",
        1354, 362, 27, bonded ? Lime : Gold, Right);
    c_.text(Gifts[r % 4], 892, 400, 28, tint, Left, 455);
    button(Action::FlySong, { 891, 441, 464, 62 },
        duo ? "Set player trail"
            : g.best[r] ? "Fly again"
                        : "Fly the trail",
        Sprite::Star, duo ? (songPlayer_ ? "P2" : "P1") : "Solo");
    if (duo || journalFrom_ == Page::RangeTitle)
        button(Action::RaceTogether, { 891, 517, 464, 61 }, "Race together", Sprite::Trophy, "Split screen");
    if (g.best[r]) {
        button(Action::Bond, { 891, 592, 218, 61 }, bonded ? "Rest" : "Equip", Sprite::Count, "B");
        button(Action::Concert, { 1120, 592, 235, 61 }, "Concert", Sprite::Count, "N");
    } else
        c_.text("Finish to unlock this bond", 1123, 621, 26, Mist, Center);
    if (g.best[r] && !duo && journalFrom_ != Page::RangeTitle) {
        c_.text(g.chorus & (1u << r) ? "Golden wings    Faster dash recharge"
                                     : "Win the concert to earn golden wings",
            1123, 550, 26, Gold, Center, 450);
    }
    button(Action::CloseJournal, { 891, 680, 464, 54 }, "Back", Sprite::Scroll, "Esc");
}

void Expedition::havenMenu()
{
    auto& g = range_;
    island_.havenView(g, motion_ ? time_ : 0);
    glass({ 43, 40, 450, 92 }, 225);
    c_.text("Haven", 74, 84, 59, Ivory);
    c_.text(num(g.cubs()) + (g.cubs() == 1 ? " cub" : " cubs"), 456, 83, 33, Aqua, Right);
    int count = std::popcount(g.buildings);
    if (g.songs()) {
        glass({ 522, 51, 302, 68 }, 210);
        c_.text("N    Lantern concert", 673, 83, 31, Gold, Center);
    }
    glass({ 43, 660, 785, 105 }, 224);
    c_.text(count == 6 ? "A home for every song"
            : count    ? "A village takes root"
                       : "A clearing for the lost cubs",
        78, 689, 36, Gold);
    std::string tip = "Rescue the first cub to open the hearth lodge.";
    if (count == 6)
        tip = g.songs() == 12 ? "All twelve guardians have joined the chorus."
                              : "Bring all twelve guardian songs back to Haven.";
    else if (focus_ >= 0 && focus_ < 6) {
        auto& project = Projects[focus_];
        if (g.cubs() < project.cubs)
            tip = "Rescue " + num(project.cubs) + " cubs to unlock the " + project.name + ".";
        else
            tip = project.effect;
    } else
        tip = "Each building helps both players across Evercoil.";
    c_.text(tip, 78, 730, 29, Ivory, Left, 704);
    glass({ 864, 39, 535, 732 }, 240);
    c_.text("Build Haven", 900, 91, 49, Ivory);
    icons_.icon(Sprite::Star, 1240, 93, 29);
    c_.text(num(g.dust), 1360, 91, 34, Gold, Right, 92);
    c_.text(num(count) + " / 6 built", 899, 141, 27, Aqua);
    bool duo = journalFrom_ != Page::RangeTitle && g.players == 2;
    c_.text(duo ? (songPlayer_ ? "P2   Switch 1" : "P1   Switch 2") : "Shared village", 1359, 141, 27, Mist,
        Right);
    constexpr Sprite icons[] { Sprite::Wood, Sprite::Apple, Sprite::Gear, Sprite::Heart, Sprite::Star,
        Sprite::Note };
    for (int i = 0; i < 6; ++i) {
        auto& project = Projects[i];
        button(Action::BuildHaven, { 899, 182 + i * 67, 466, 55 }, project.name, icons[i],
            g.built(i)                    ? "Built"
                : project.cubs > g.cubs() ? num(project.cubs) + " cubs"
                                          : num(project.price) + " dust");
    }
    c_.fill({ 900, 590, 462, 1 }, Line);
    button(Action::TrackHaven, { 899, 610, 466, 61 }, "Travel to Haven", Sprite::Head, "T");
    button(Action::CloseJournal, { 899, 686, 466, 54 }, "Back", Sprite::Scroll, "Esc");
}
} // namespace snakecraft::wild
