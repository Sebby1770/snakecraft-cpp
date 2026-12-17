#include "Expedition.hpp"
#include <bit>
#include <cmath>

namespace snakecraft::wild {
namespace {
using enum Align;
std::string num(int i)
{
    return std::to_string(i);
}
struct Message {
    const char* name;
    const char* first;
    const char* second;
};
// Each rescue is independent so players can piece together the storm in any order.
constexpr Message skyLetters[] {
    { "Postmaster Reed   /   The last delivery",
        "There's a letter in the chimney. It's stamped with all eight island seals.",
        "Inside are eight tiny keys. Bring their owners home. I'll keep the fire lit." },
    { "Juniper   /   Seed keeper",
        "That wind tore my front door right off its hinges. I thought I'd lost the garden.",
        "Look in my pocket. Six apple seeds and a worm. We'll manage." },
    { "Flint   /   Blacksmith",
        "Those iron birds have my hammer mark under their wings. I built them to carry mail.",
        "Someone wound them up so tight they've forgotten how to land." },
    { "Tinsel   /   Clockmaker",
        "I can hear the dragon's heart ticking under the ice. It skips every eighth beat.",
        "There's a gap just long enough for a little snake to slip through." },
    { "Coco   /   Ferrymaster",
        "I saw a dragon carry an island on her back once. All the way across the bay.",
        "She was so careful that the eggs in my ferry basket never even cracked." },
    { "Sol   /   Lamplighter",
        "I used to light the beacon when the mother dragon came down to feed her chick.",
        "The last time she came, an iron crown was biting into her horns." },
    { "Moss   /   Physician",
        "The little one curled up in the hood of my coat. He hasn't made a sound in weeks.",
        "Build a warm roost in Skyhold. I think he'll sing when he sees the fire." },
    { "Ash   /   Engineer",
        "I put the crown on her. I thought I could make the wind turn every mill at once.",
        "Aim at the metal when it glows. Please bring her back." },
    { "Lyra   /   Navigator",
        "The storm keeps sending my letters back. This one has tiny tooth marks in the corner.",
        "That little dragon's been flying the route himself, trying to get a letter to his mum." },
    { "Tempest Keep   /   A letter in the rain",
        "The crown cracks. A tiny envelope drops from beneath the last iron tooth.",
        "It reads, 'Mum, I can fly now.' Where should they spend their first night together?" },
    { "Home fires   /   The first post",
        "The little one lands on the chimney. His mother tries the roof. The tiles hold.",
        "In the morning the whole town wakes to the smell of apples roasting in the rain." },
    { "The long way home   /   The first post",
        "At sunrise, two shadows cross all eight islands. A letter falls on every doorstep.",
        "Each envelope is empty except for a warm, blue scale and two tiny tooth marks." }
};
std::string trial(const Skyhold& s, int i)
{
    if (!i) return "Home port";
    if (i == 9)
        return s.log.freed != Fleet ? "Rescue all eight"
            : s.log.endings         ? "Replay the duel"
                                    : "Break the crown";
    if (s.log.safe(i)) return "Rescued";
    std::string label = Trials[i] == SkyTrial::Rings ? "Fly the rings"
        : Trials[i] == SkyTrial::Sparks              ? "Catch the stars"
                                                     : "Stop the raiders";
    return label + "   " + num(s.log.progress[i]) + " / " + num(s.count(i));
}
}

void Expedition::saveSky()
{
    if (post_ || page_ == Page::Harbor || page_ == Page::PostOffice) return;
    if (sky_.patrol)
        ledger_.record = std::max(ledger_.record, sky_.log.record);
    else
        ledger_ = sky_.log;
    if (!skyCorrupt_) skyError_ = !ledger_.save(data_);
}

void Expedition::skyAction(Action a)
{
    auto& s = sky_;
    auto fly = [&] {
        menu(Page::Flight);
        angle_ = skyhold().yaw;
    };
    switch (a) {
    case Action::PostOffice:
        post_.reset();
        menu(Page::PostOffice);
        break;
    case Action::RunPost:
    case Action::RetryPost: {
        int route = post_ ? post_->route : focus_;
        post_.emplace(route);
        fly();
        sound_->play(Cue::Launch);
        break;
    }
    case Action::Harbor:
        post_.reset();
        s = Skyhold(ledger_);
        menu(Page::Harbor);
        break;
    case Action::Campaign:
        s = Skyhold(ledger_);
        if (ledger_.residents() || ledger_.chests || ledger_.rank())
            fly();
        else
            menu(Page::Dispatch);
        break;
    case Action::Patrol:
        s = Skyhold(ledger_, true);
        fly();
        sound_->play(Cue::Launch);
        break;
    case Action::Depart:
        fly();
        sound_->play(Cue::Launch);
        break;
    case Action::SkyMap:
        if (post_ || s.patrol) return;
        menu(Page::SkyMap);
        focus_ = s.target;
        break;
    case Action::SkySelect:
    case Action::SkyWarp:
        if (!s.select(focus_, a == Action::SkyWarp)) {
            notify(a == Action::SkyWarp ? "Travel to a rescued island first"
                                        : "Rescue all eight settlers first");
            sound_->play(Cue::Error);
            return;
        }
        fly();
        sound_->play(a == Action::SkyWarp ? Cue::Launch : Cue::Select);
        break;
    case Action::SkyChest:
        if (post_ || s.patrol) return;
        if (s.log.chests & (1u << s.target)) {
            notify("This island's chest is open");
            return;
        }
        s.hunting = !s.hunting;
        notify(s.hunting ? "Following the treasure signal" : "Following your route");
        break;
    case Action::Town:
        if (!post_ && !s.patrol) menu(Page::Town);
        break;
    case Action::Construct:
        if (s.log.build(focus_)) {
            saveSky();
            sound_->play(Cue::Build);
            notify(
                std::string(Districts[focus_].name) + (s.log.levels[focus_] == 1 ? " built!" : " upgraded!"));
        } else {
            notify(s.log.levels[focus_] == 2 ? "Already at maximum rank" : "Gather more wood and crystals");
            sound_->play(Cue::Error);
        }
        break;
    case Action::SkyRest:
        s.log.clock = s.night() > .2f ? 0.f : 79.f;
        s.hp = s.maxHp();
        saveSky();
        sound_->play(Cue::Quest);
        break;
    case Action::SkyPause:
        saveSky();
        menu(Page::SkyPause);
        break;
    case Action::SkyResume:
        fly();
        break;
    case Action::SkyNext:
        s.resume();
        fly();
        break;
    case Action::SkyRetry:
        s.revive();
        fly();
        break;
    case Action::SkyDawn:
    case Action::SkyDusk:
        s.conclude(a == Action::SkyDusk);
        skyHigh_ = a == Action::SkyDusk;
        owned_ |= 1u << 8;
        storePreferences();
        saveSky();
        sound_->play(Cue::Victory);
        menu(Page::SkyResult);
        break;
    case Action::Boon:
        s.boon(focus_);
        fly();
        sound_->play(Cue::Evolve);
        break;
    case Action::SkyHome:
        saveSky();
        skyAction(Action::Harbor);
        break;
    default:
        break;
    }
}

void Expedition::skyInput(SDL_Keycode k, bool down)
{
    auto& s = sky_;
    if (down && (k == SDLK_ESCAPE || k == SDLK_p)) {
        if (page_ == Page::Harbor) return menu(Page::Home);
        if (page_ == Page::Dispatch || page_ == Page::PostOffice) return skyAction(Action::Harbor);
        if (page_ == Page::SkyResult && post_) return skyAction(Action::PostOffice);
        if (page_ == Page::Flight) return skyAction(Action::SkyPause);
        if (page_ == Page::SkyResult) {
            if (s.state == SkyState::Choice) return;
            if (s.state == SkyState::Saved) return skyAction(Action::SkyNext);
            return skyAction(Action::SkyHome);
        }
        return skyAction(Action::SkyResume);
    }
    if (page_ == Page::Flight) {
        switch (k) {
        case SDLK_LEFT:
        case SDLK_a:
            pilot_.left = down;
            break;
        case SDLK_RIGHT:
        case SDLK_d:
            pilot_.right = down;
            break;
        case SDLK_UP:
        case SDLK_w:
            pilot_.fast = down;
            break;
        case SDLK_DOWN:
        case SDLK_s:
            pilot_.brake = down;
            break;
        case SDLK_SPACE:
            pilot_.rise = down;
            break;
        case SDLK_c:
            pilot_.sink = down;
            break;
        case SDLK_e:
            pilot_.guide = down;
            break;
        case SDLK_k:
            pilot_.shoot = down;
            break;
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
            if (down) pilot_.dash = true;
            break;
        case SDLK_x:
            if (down) pilot_.shield = true;
            break;
        case SDLK_TAB:
            if (down) skyAction(Action::SkyMap);
            break;
        case SDLK_b:
            if (down) skyAction(Action::Town);
            break;
        case SDLK_h:
            if (down) menu(Page::Photo);
            break;
        case SDLK_t:
            if (down) skyAction(Action::SkyChest);
            break;
        case SDLK_F5:
            if (down && !post_ && !s.patrol) {
                saveSky();
                if (!skyError_ && !skyCorrupt_) notify("Skyhold saved");
            }
            break;
        default:
            break;
        }
        return;
    }
    if (!down) return;
    if (page_ == Page::SkyPause && !post_ && !s.patrol) {
        if (k == SDLK_TAB) return skyAction(Action::SkyMap);
        if (k == SDLK_b) return skyAction(Action::Town);
    }
    if ((k == SDLK_TAB && page_ == Page::SkyMap) || (k == SDLK_b && page_ == Page::Town))
        return skyAction(Action::SkyResume);
    if (k == SDLK_r && page_ == Page::Town) return skyAction(Action::SkyRest);
    int n = int(buttons_.size());
    if (!n) return;
    if (k == SDLK_SPACE && page_ == Page::SkyMap) return skyAction(Action::SkyWarp);
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) return activate(buttons_[focus_].action);
    bool prev = k == SDLK_w || k == SDLK_a || k == SDLK_UP || k == SDLK_LEFT;
    if (prev || k == SDLK_s || k == SDLK_d || k == SDLK_DOWN || k == SDLK_RIGHT || k == SDLK_TAB) {
        focus_ = (focus_ + n + (prev ? -1 : 1)) % n;
        sound_->play(Cue::Select);
    }
}

void Expedition::skyStep(float dt)
{
    if (post_)
        postStep(dt);
    else
        sky_.step(dt, pilot_);
    auto& s = skyhold();
    pilot_.dash = pilot_.shield = false;
    float turn = std::remainder(s.yaw - angle_, 2 * Pi);
    angle_ = std::remainder(angle_ + turn * (1 - std::exp(-dt * 12)), 2 * Pi);
    if (post_) return;
    sound_->setSky(s.isBoss() ? 2 : s.enemies.empty() ? 0 : 1);
    bool checkpoint = false;
    for (auto event : s.events) {
        switch (event) {
        case SkyEvent::Resource:
            sound_->play(Cue::Mine);
            checkpoint = true;
            break;
        case SkyEvent::Treasure:
            notify("Sky chest   +4 wood    +4 crystals");
            sound_->play(Cue::Unlock);
            checkpoint = true;
            break;
        case SkyEvent::Gate:
            sound_->play(Cue::Gate);
            checkpoint = true;
            break;
        case SkyEvent::Restart:
            notify("Time up!   Try the first ring again");
            break;
        case SkyEvent::Hit:
            sound_->play(Cue::Hurt);
            break;
        case SkyEvent::Shield:
            sound_->play(Cue::Shield);
            break;
        case SkyEvent::Dash:
            sound_->play(Cue::Dash);
            break;
        case SkyEvent::Fire:
            sound_->play(Cue::Firebolt);
            break;
        case SkyEvent::Attack:
            sound_->play(Cue::Danger);
            break;
        case SkyEvent::Destroy:
            sound_->play(Cue::Coins);
            checkpoint = true;
            break;
        case SkyEvent::Arrival:
            if (s.region > 0) notify(Isles[s.region].name);
            break;
        case SkyEvent::Blocked:
            notify("Eight keys will open the keep");
            break;
        case SkyEvent::Dragon:
            sound_->play(Cue::Roar);
            break;
        case SkyEvent::Fury:
            notify(s.phase() == 2 ? "Watch for a spread of fire" : "Last stand!   Reflect with X");
            sound_->play(Cue::Roar);
            break;
        case SkyEvent::Reflected:
            sound_->play(Cue::Perfect);
            break;
        }
    }
    if (checkpoint || s.state != SkyState::Flying) saveSky();
    if (s.state != SkyState::Flying) {
        menu(Page::SkyResult);
        sound_->play(s.state == SkyState::Down || s.state == SkyState::Over ? Cue::Over : Cue::Quest);
    }
}

void Expedition::skyHub()
{
    backdrop();
    auto& l = ledger_;
    glass({ 61, 65, 522, 678 }, 214);
    c_.text("S K Y H O L D", 322, 130, 55, Gold, Center, 460, 3);
    c_.text("The eight keys", 322, 198, 43, Ivory, Center);
    c_.text("Fly between ten drifting islands.", 322, 256, 29, Mist, Center);
    c_.text("Bring your neighbours home.", 322, 293, 29, Mist, Center);
    button(Action::Campaign, { 94, 349, 456, 69 },
        l.residents() || l.chests || l.rank() ? "Continue" : "Start journey", Sprite::Scroll,
        num(l.residents()) + " / 8");
    button(Action::Patrol, { 94, 441, 456, 69 }, "Dawn Patrol", Sprite::Trophy, num(l.record) + " pts");
    button(Action::PostOffice, { 94, 529, 456, 65 }, "Sky Post", Sprite::Note, "Time trials");
    button(Action::Home, { 94, 612, 456, 57 }, "Main menu", Sprite::Head, "Esc");
    c_.text(num(l.rank()) + " / 12 upgrades    +    " + num(std::popcount(l.chests)) + " / 10 chests", 322,
        704, 27, Aqua, Center, 450);
    glass({ 762, 648, 624, 93 });
    c_.text(focus_ == 2   ? "Race the mail across the islands"
            : focus_ == 1 ? "Fight endless waves of raiders"
                          : "A town above the clouds",
        1074, 677, 33, Gold, Center);
    c_.text(focus_ == 2   ? "Dodge storms and chase a gold medal"
            : focus_ == 1 ? "Choose a power after every wave"
                          : "Your journey saves as you explore",
        1074, 714, 27, Ivory, Center);
}

namespace {
SDL_Point onChart(Vec3 p)
{
    return { std::clamp(938 + int(p.x * 4.15f), 540, 1350), std::clamp(440 + int(p.z * 2.84f), 95, 670) };
}
}
int Expedition::skyMapHit(SDL_Point point) const
{
    for (int i = 0; i < int(Isles.size()); ++i) {
        auto [x, y] = onChart(Isles[i].pos);
        if (std::abs(point.x - x) < 77 && point.y > y - 29 && point.y < y + 56) return i;
    }
    return -1;
}
void Expedition::skyMap()
{
    auto& s = sky_;
    glass({ 34, 31, 1372, 747 }, 233);
    c_.text("Island chart", 74, 80, 49, Gold);
    c_.text(num(s.log.residents()) + " / 8 keys", 483, 82, 31, Aqua, Right);
    for (int i = 0; i < int(Isles.size()); ++i) {
        auto kind = Trials[i];
        Sprite symbol = s.log.safe(i)  ? Sprite::Head
            : kind == SkyTrial::Sparks ? Sprite::Star
            : kind == SkyTrial::Rings  ? Sprite::Trophy
                                       : Sprite::Shield;
        button(Action::SkySelect, { 66, 128 + 58 * i, 431, 49 }, Isles[i].name, symbol, trial(s, i));
    }
    c_.facet({ 519, 62, 856, 650 }, 0x274376, 0x123349, 18);
    for (int i = 0; i < 15; ++i)
        c_.line(556 + i * 56, 66, 556 + i * 56, 709, Aqua, 17);
    for (int i = 0; i < 11; ++i)
        c_.line(523, 98 + i * 58, 1370, 98 + i * 58, Aqua, 17);
    for (int i = 0; i < 69; ++i)
        c_.sparkle(546 + (i * 673) % 810, 83 + (i * 303) % 593, 2 + i % 3, 0x5187a4);
    c_.text(s.log.chests & (1u << focus_) ? "Chest opened" : "Chest hidden", 1344, 99, 27, Gold, Right);
    auto from = onChart(s.head()), to = onChart(Isles[focus_].pos);
    for (int j = 1; j < 32; ++j)
        c_.circle(from.x + (to.x - from.x) * j / 32, from.y + (to.y - from.y) * j / 32, 2, Gold);
    constexpr Color colors[] { 0x88ec99, 0xffaecc, 0xffae58, 0x86f9fd, 0x35deae, 0xffcd63, 0xda93ff, 0xfd6757,
        0x68b3ff, 0xc595ff };
    for (int i = 0; i < int(Isles.size()); ++i) {
        auto [x, y] = onChart(Isles[i].pos);
        bool active = focus_ == i;
        if (active) {
            c_.glow(x, y, 83, Gold, 150);
            c_.circle(x, y, 33, Gold);
            c_.circle(x, y, 30, Night);
        }
        c_.circle(x, y + 3, 24, Ink);
        c_.circle(x, y, 23, colors[i]);
        c_.circle(x, y, 19, Night);
        icons_.icon(s.log.safe(i) ? Sprite::Head : i == 9 ? Sprite::Shield : Sprite::Star, x, y, 27);
        c_.text(Isles[i].name, x, y + 43, 25, active ? Gold : Ivory, Center, 160, 2);
    }
    c_.circle(from.x, from.y, 9, Ink);
    c_.circle(from.x, from.y, 6, Aqua);
    auto ahead = forward(s.yaw);
    for (int j = 6; j <= 16; ++j)
        c_.circle(from.x + int(j * ahead.x), from.y + int(j * ahead.z), 2, Aqua);
    hotkey(78, 745, "W S", "Choose");
    hotkey(276, 745, "Enter", "Follow route");
    hotkey(540, 745, "Space", s.log.safe(focus_) ? "Travel here" : "Travel to rescued islands");
    hotkey(1192, 745, "Tab", "Return");
}

void Expedition::skyTown()
{
    auto& s = sky_;
    auto& l = s.log;
    backdrop();
    glass({ 37, 38, 478, 735 }, 217);
    c_.text("Skyhold", 68, 91, 51, Gold);
    c_.text(num(l.rank()) + " / 12 built", 481, 95, 28, Aqua, Right);
    icons_.icon(Sprite::Wood, 87, 151, 30);
    c_.text(num(l.wood) + " wood", 119, 150, 30, Ivory);
    icons_.icon(Sprite::Ore, 297, 151, 30);
    c_.text(num(l.gems) + " crystals", 327, 150, 30, Ivory);
    constexpr Sprite icons[] = { Sprite::Stone, Sprite::Gear, Sprite::Apple, Sprite::Star, Sprite::Head,
        Sprite::Shield };
    for (int i = 0; i < 6; ++i) {
        auto level = l.levels[i];
        button(Action::Construct, { 65, 191 + i * 69, 423, 57 }, Districts[i].name, icons[i],
            level == 2  ? "Max"
                : level ? "Rank 1"
                        : "Empty");
    }
    auto d = Districts[focus_];
    int cost = l.levels[focus_] + 1;
    c_.text(d.effect, 276, 636, 32, Aqua, Center, 420);
    c_.text(cost == 3 ? "Fully upgraded"
                      : num(cost * d.wood) + " wood    +    " + num(cost * d.gems) + " crystals",
        276, 678, 28, Gold, Center);
    hotkey(69, 732, "Enter", cost == 1 ? "Build" : "Upgrade");
    hotkey(309, 732, "B", "Return");
    glass({ 955, 32, 440, 87 });
    c_.text(num(l.residents()) + " neighbours home", 1175, 56, 27, Gold, Center);
    hotkey(1020, 96, "R", s.night() > .2f ? "Heal and wait for sunrise" : "Heal and wait for night");
}

void Expedition::skyDialog()
{
    if (post_) return postDialog();
    auto& s = sky_;
    if (page_ == Page::SkyPause) {
        glass({ 476, 159, 488, 492 }, 234);
        c_.text(s.patrol ? "Dawn Patrol" : "Flight paused", 720, 217, 45, Gold, Center);
        button(Action::SkyResume, { 508, 278, 424, 62 }, "Resume", Sprite::Head, "Esc");
        if (!s.patrol) {
            button(Action::SkyMap, { 508, 359, 424, 62 }, "Island chart", Sprite::Scroll, "Tab");
            button(Action::Town, { 508, 440, 424, 62 }, "Build Skyhold", Sprite::Wood, "B");
        }
        button(Action::SkyHome, { 508, s.patrol ? 359 : 521, 424, 62 },
            s.patrol ? "End patrol" : "Save and return", Sprite::Gear);
        if (s.patrol) {
            c_.text("Wave " + num(s.wave) + "    /    " + num(s.score) + " pts", 720, 500, 33, Aqua, Center);
            c_.text("Ending a patrol resets your powers.", 720, 558, 27, Mist, Center, 436);
        }
        return;
    }
    if (s.state == SkyState::Reward) {
        glass({ 376, 159, 688, 491 }, 228);
        c_.text("Wave " + num(s.wave) + " cleared", 720, 223, 49, Gold, Center);
        c_.text("Choose a power for this patrol", 720, 282, 32, Ivory, Center);
        button(Action::Boon, { 420, 332, 600, 67 }, "Stronger bolts", Sprite::Star, "+" + num(s.power + 1));
        button(Action::Boon, { 420, 419, 600, 67 }, "Two extra hearts", Sprite::Heart,
            "+" + num(2 * (s.armor + 1)));
        button(Action::Boon, { 420, 506, 600, 67 }, "Faster attacks and skills", Sprite::Shield,
            "+" + num(s.haste + 1));
        c_.text(num(s.score) + " pts     /     Best  " + num(s.log.record), 720, 610, 29, Aqua, Center);
        return;
    }
    if (s.state == SkyState::Down || s.state == SkyState::Over) {
        glass({ 342, 219, 756, 372 }, 226);
        c_.text(s.patrol ? "Patrol over" : "Back at Skyhold", 720, 279, 52, Gold, Center);
        c_.text(s.patrol ? "Wave " + num(s.wave) + "    /    " + num(s.score) + " pts    /    Best  "
                    + num(s.log.record)
                         : "Your crew brought you home. Your supplies are safe.",
            720, 361, 31, Ivory, Center, 694);
        button(s.patrol ? Action::Patrol : Action::SkyRetry, { 385, 463, 321, 67 },
            s.patrol ? "Try again" : "Take flight", Sprite::Head);
        button(Action::SkyHome, { 734, 463, 321, 67 }, "Return", Sprite::Scroll);
        return;
    }
    bool intro = page_ == Page::Dispatch, choice = s.state == SkyState::Choice;
    int index = intro ? 0 : choice ? 9 : s.region == 9 ? 10 + int(skyHigh_) : s.region;
    const auto& letter = skyLetters[index];
    glass({ 124, 465, 1192, 311 }, 234);
    c_.text(letter.name, 175, 511, 37, Gold);
    if (!intro && !choice)
        c_.text(index < 9 ? num(s.log.residents()) + " / 8 keys" : "Stormheart unlocked", 1263, 512, 30, Aqua,
            Right);
    c_.text(letter.first, 175, 571, 31, Ivory, Left, 1080);
    c_.text(letter.second, 175, 612, 31, Ivory, Left, 1080);
    if (choice) {
        button(Action::SkyDawn, { 175, 673, 516, 63 }, "Light the chimney", Sprite::Wood);
        button(Action::SkyDusk, { 750, 673, 516, 63 }, "Fly the mail route", Sprite::Scroll);
    } else {
        c_.text(intro       ? "Hold E to follow the golden trail"
                : index < 9 ? "+6 wood    +3 crystals      B   Build in town"
                            : "Visit the wardrobe for your new outfit",
            175, 704, 30, Aqua);
        button(intro ? Action::Depart : Action::SkyNext, { 890, 670, 373, 67 },
            intro ? "Take flight" : "Keep flying", Sprite::Head, "Enter");
    }
}

void Expedition::skyHud()
{
    const auto& s = skyhold();
    const auto& l = s.log;
    auto delta = s.destination() - s.head();
    bool combat = !s.enemies.empty();
    int lock = s.aim();
    glass({ 25, 24, 300, 116 });
    if (post_) {
        const auto& route = PostRoutes[post_->route];
        c_.text(route.name, 175, 55, 33, Gold, Center, 259);
        c_.text(num(post_->done) + " / " + num(route.stops) + " stops", 49, 103, 26, Aqua);
        c_.text(num(int(std::ceil(post_->remaining()))) + " s left", 301, 103, 26,
            post_->remaining() < 10 ? Coral : Ivory, Right);
    } else {
        for (int i = 0; i < std::min(s.maxHp(), 8); ++i) {
            int x = 55 + i * 34;
            c_.circle(x, 56, 14, Ink);
            if (i < s.hp) icons_.icon(Sprite::Heart, x, 56, 30);
        }
        if (s.patrol) {
            c_.text("Wave " + num(s.wave), 47, 105, 29, Gold);
            c_.text(num(s.score) + " pts", 301, 105, 30, Ivory, Right, 121);
            if (s.maxHp() > 8) c_.text(num(s.hp), 292, 56, 21, Ivory, Center, 28, 2);
        } else {
            icons_.icon(Sprite::Wood, 57, 105, 29);
            c_.text(num(l.wood), 79, 104, 28, Ivory, Left, 55);
            icons_.icon(Sprite::Ore, 157, 105, 29);
            c_.text(num(l.gems), 180, 104, 28, Aqua, Left, 55);
            c_.text(num(l.residents()) + "/8", 301, 104, 29, Gold, Right);
        }
    }
    glass({ 457, 24, 526, s.isBoss() ? 123 : 96 });
    if (s.isBoss()) {
        auto& boss = s.enemies.front();
        c_.text("The iron crown     /     Phase " + num(s.phase()), 720, 55, 34, Gold, Center);
        c_.facet({ 489, 81, 462, 14 }, Ink, Ink, 5);
        c_.facet({ 491, 83, std::max(8, 458 * boss.hp / boss.maxHp), 10 }, Gold, Coral, 4);
        c_.text("K   Fire at the crown      X   Reflect fire", 720, 119, 26, Ivory, Center);
    } else {
        std::string heading = combat ? "Raider squadron" : Isles[s.target].name;
        if (s.hunting && !combat) heading = "Sky chest";
        c_.text(heading + "    " + num(int(length(delta))) + " m", 720, 52, 34, Gold, Center, 474, 2);
        float turn = std::remainder(std::atan2(delta.x, -delta.z) - s.yaw, 2 * Pi);
        std::string hint = std::abs(turn) > .43f ? (turn < 0 ? "A  Turn left" : "D  Turn right")
            : delta.y > 3.5f                     ? "Space  Climb"
            : delta.y < -3.5f                    ? "C  Dive"
                                                 : "Straight ahead";
        std::string task = s.hunting ? "Treasure" : trial(s, s.target);
        if (s.ringTime > 0) task += "    " + num(int(std::ceil(s.ringTime))) + " s";
        if (post_) task = post_->carrying() ? "Deliver to postbox" : "Collect envelope";
        if (combat) {
            task = num(int(s.enemies.size())) + " left";
            hint = lock < 0 ? "Approach to lock on" : "Hold K to fire";
        }
        c_.text(task + "     /     " + hint, 720, 91, 27, Ivory, Center, 475);
    }
    auto mark = island_.project(s.destination() + Up * (s.isBoss() ? 4.9f : combat ? 2.2f : 3.6f));
    if (mark.z > 0 && mark.x > 32 && mark.x < 1408 && mark.y > 170 && mark.y < 684) {
        int x = int(mark.x), y = int(mark.y);
        for (int k = -14; k <= 14; ++k) {
            int top = y - std::abs(k) * 2 / 3;
            c_.fill({ x + k, top - 7, 1, 13 }, Ink);
            if (std::abs(k) < 12) c_.fill({ x + k, top - 5, 1, 8 }, combat ? Coral : Gold);
        }
    }
    constexpr int cx = 1319, cy = 119;
    c_.circle(cx, cy, 96, Ink, 211);
    c_.circle(cx, cy, 93, Gold);
    c_.circle(cx, cy, 91, 0x172a4b);
    for (int i = 0; i < 60; ++i) {
        auto f = forward(i * Pi / 30);
        c_.circle(cx + int(87 * f.x), cy + int(87 * f.z), i % 5 ? 1 : 2, Mist, 145);
    }
    auto plot = [&](Vec3 pos, int r, Color tone, bool clamp = false) {
        auto d = pos - s.head();
        float k = combat ? 2.28f : 1.06f;
        float u = dot(d, right(angle_)) * k, v = -dot(d, forward(angle_)) * k;
        float z = std::hypot(u, v);
        if (z > 80) {
            if (!clamp) return;
            u *= 80 / z;
            v *= 80 / z;
        }
        int x = cx + int(u), y = cy + int(v);
        c_.circle(x, y, r + 1, Ink);
        c_.circle(x, y, r, tone);
    };
    for (int i = 0; i < 10; ++i) {
        plot(Isles[i].pos, combat ? 5 : 9, l.safe(i) ? 0x469977 : 0x516e95);
        if (!s.patrol && l.levels[3] && !(l.chests & (1u << i))) plot(Skyhold::chest(i), 3, Gold);
    }
    if (post_ && post_->ringActive) plot(post_->ring, 4, Lime);
    if (post_ && post_->stormActive) plot(post_->storm, 5, Coral);
    for (auto& e : s.enemies)
        plot(e.p, 5, Coral, true);
    if (!combat) plot(s.destination(), 5, Gold, true);
    for (int i = 0; i < 10; ++i)
        c_.fill({ cx - i / 2, cy - 7 + i, 1 + i, 1 }, Aqua);
    auto skill = [&](int x, const std::string& key, const std::string& label, float timer, bool active) {
        glass({ x, 660, 180, 51 });
        hotkey(x + 11, 685, key, label);
        c_.text(active  ? "On"
                : timer ? num(int(std::ceil(timer))) + "s"
                        : "OK",
            x + 166, 684, 23,
            active      ? Gold
                : timer ? Mist
                        : Aqua,
            Right);
    };
    skill(25, "Shift", "Dash", s.boost, s.dash > 0);
    skill(217, "X", "Shield", s.guard, s.shield > 0);
    if (!s.started) {
        glass({ 439, 614, 562, 95 }, 217);
        c_.text(post_    ? "Ready for the mail run?"
                : combat ? "Defend Skyhold"
                         : "Spread your wings",
            720, 642, 35, Gold, Center);
        c_.text(post_    ? "Hold W and E to fly. Shift to dash."
                : combat ? "Hold E to pursue and K to fire"
                         : "Hold E to follow the trail or steer with A and D",
            720, 680, 27, Ivory, Center, 511);
    }
    glass({ 25, 731, 1390, 55 });
    hotkey(47, 758, "A D", "Turn");
    hotkey(191, 758, "W S", "Speed");
    hotkey(340, 758, "Space C", "Height");
    hotkey(551, 758, "E", "Guide");
    if (!post_) hotkey(682, 758, "K", "Fire");
    if (!s.patrol) {
        hotkey(792, 758, "T", "Chest");
        hotkey(923, 758, "Tab", "Map");
        hotkey(1051, 758, "B", "Town");
    } else if (post_)
        c_.text(post_->warning() > .42f ? "Storm ahead!   X   Shield" : "Green rings boost your speed", 945,
            758, 26, post_->warning() > .42f ? Coral : Lime, Center, 348);
    else
        c_.text("Clear the wave to earn a power", 966, 758, 26, Aqua, Center, 339);
    hotkey(1173, 758, "H", "Photo");
    hotkey(1284, 758, "Esc", "Pause");
}

void Expedition::skyScene()
{
    buttons_.clear();
    auto view = SkyView::World;
    if (page_ == Page::PostOffice || page_ == Page::Harbor || page_ == Page::Dispatch) view = SkyView::Harbor;
    if (page_ == Page::Town) view = SkyView::Village;
    if (page_ == Page::SkyResult && sky_.region == 9
        && (sky_.state == SkyState::Choice || sky_.state == SkyState::Saved))
        view = SkyView::Ending;
    island_.skyWorld(skyhold(), motion_ ? time_ : 0, angle_, wearing_, view, nullptr,
        page_ == Page::Town ? focus_ : -1, post());
    switch (page_) {
    case Page::Flight:
        skyHud();
        break;
    case Page::Harbor:
        skyHub();
        break;
    case Page::PostOffice:
        postOffice();
        break;
    case Page::SkyMap:
        skyMap();
        break;
    case Page::Town:
        skyTown();
        break;
    default:
        skyDialog();
        break;
    }
    std::string banner;
    if ((post_ || page_ == Page::PostOffice) && (postCorrupt_ || postError_))
        banner = "Unable to save Sky Post times.";
    else if (skyCorrupt_)
        banner = "Unreadable Skyhold save. Playing without saving.";
    else if (skyError_)
        banner = "Skyhold could not save. Check disk space and permissions.";
    else if (clock_ < until_)
        banner = notice_;
    if (!banner.empty()) {
        int x = page_ == Page::Town ? 967 : 720;
        int y = page_ == Page::Flight ? 181 : page_ == Page::SkyMap ? 48 : page_ == Page::Town ? 638 : 43;
        glass({ x - 263, y - 22, 526, 45 }, 235);
        c_.text(banner, x, y, 27, skyCorrupt_ || skyError_ ? Coral : Gold, Center, 496);
    }
}
} // namespace snakecraft::wild
