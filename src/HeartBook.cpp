#include "Expedition.hpp"

namespace snakecraft::wild {
namespace {
using enum Align;
using std::to_string;
constexpr const char* tabs[] { "Camp", "Evolve", "Trade", "Field guide" };
constexpr unsigned Fern = 0x87de80;
}
void Expedition::heartBook()
{
    auto& g = heart_;
    int player = heartPilot_;

    glass({ 65, 48, 1310, 711 }, 247);
    c_.text("Survival journal", 109, 92, 50, Gold);
    c_.text(g.players == 2 ? "1 / 2    Player " + to_string(player + 1) : "Day " + to_string(g.day()), 675,
        94, 29, Aqua, Center);
    c_.text("Esc   Return", 1317, 94, 29, Ivory, Right);
    for (int j = 0; j < 4; ++j) {
        int x = 105 + j * 307;
        bool on = j == bookTab_;
        c_.facet({ x, 137, 299, 56 }, on ? 0xffeb8c : Slate, on ? 0xfdae3b : Night, 9);
        c_.text(tabs[j], x + 150, 162, 33, on ? Ink : Ivory, Center);
    }
    if (bookTab_ == 3) {
        constexpr const char* guide[][3] { { "Move and sprint", "W A S D    Shift", "Arrows    Shift" },
            { "Follow trail / change goal", "Hold E    /    Tab", "Hold Enter    /    Backslash" },
            { "Bite / spit venom", "X    /    C", "Comma    /    Period" },
            { "Coil to block and squeeze", "Hold Space", "Hold slash" },
            { "Eat / drink", "R    /    T", "[    /    ]" },
            { "Track and hatch companions", "N    Nests", "N    then 2" },
            { "Track towns and guardians", "G    Atlas", "T    Town     J    Hunt" },
            { "Camera / hide display", "V    /    U", "F5    Save" } };
        c_.text("Move across supplies to collect them. Swim to refill water. A lit fire keeps hunters away.",
            111, 230, 30, Lime, Left, 1204);
        c_.text("PLAYER 1", 720, 276, 24, Aqua, Center);
        c_.text("PLAYER 2", 1116, 276, 24, 0xffa3c4, Center);
        for (int j = 0; j < 8; ++j) {
            int y = 316 + 42 * j;
            if (!(j % 2)) c_.fill({ 107, y - 17, 1219, 38 }, Slate, 130);
            c_.text(guide[j][0], 122, y, 28, Ivory);
            c_.text(guide[j][1], 720, y, 28, Aqua, Center, 363);
            c_.text(guide[j][2], 1116, y, 28, Gold, Center, 365);
        }
        c_.text("Thornjaw, Ashclaw and Silkmoon guard three seals. Break them to awaken Crowncoil.", 113, 671,
            30, Gold, Left, 1197);
    } else {
        int start = bookTab_ == 0 ? 0 : bookTab_ == 1 ? 7 : 13;
        int rows = bookTab_ == 0 ? 7 : bookTab_ == 1 ? 6 : 2;
        for (int j = 0; j < rows; ++j) {
            int y = 213 + j * 58;
            auto plan = g.recipe(player, WildRecipe(start + j));
            bool active = j == bookRow_;
            c_.facet({ 105, y, 543, 51 }, active ? 0x286461 : 0x183451, active ? 0x154143 : 0x102339, 7);
            if (active) c_.fill({ 106, y + 6, 5, 39 }, Gold);
            icons_.icon(bookTab_ == 2 ? Sprite::Golden
                    : bookTab_ == 1   ? Sprite::Shield
                                      : Sprite::Wood,
                144, y + 25, 29);
            c_.text(ProjectNames[start + j], 178, y + 23, 29, active ? Gold : Ivory, Left, 360);
            if (plan.ready()) c_.text("Ready", 626, y + 23, 24, Lime, Right);
        }
        if (bookTab_ == 2) {
            c_.text("The amber road", 116, 412, 39, Gold);
            c_.text("Trade your amber for supplies.", 116, 471, 29, Ivory);
            c_.text("Visit two trading posts to travel between", 116, 517, 28, Ivory);
            c_.text("them on the atlas. Press G, then V.", 116, 550, 28, Ivory);
            c_.text(to_string(g.ports.count()) + " of 768 trading posts visited", 116, 607, 29, Aqua);
        }
        int slot = start + bookRow_;
        auto plan = g.recipe(player, WildRecipe(slot));
        glass({ 683, 212, 643, 419 }, 214);
        c_.text(ProjectNames[slot], 721, 257, 43, Gold, Left, 566);
        c_.text(plan.benefit, 722, 305, 28, Ivory, Left, 569);
        c_.fill({ 722, 333, 566, 2 }, Line);
        c_.text("MATERIALS", 722, 364, 25, Aqua);
        c_.text("PACK    /    NEED", 1286, 364, 25, Aqua, Right);
        int row = 0;
        for (int k = 0; k < 10; ++k) {
            if (!plan.cost[k]) continue;
            int y = 405 + 35 * row++;
            c_.text(StockNames[k], 722, y, 28, Ivory);
            c_.text(to_string(g.bag[k]) + "    /    " + to_string(plan.cost[k]), 1286, y, 28,
                g.bag[k] < plan.cost[k] ? Coral : Fern, Right);
        }
        if (!row) c_.text("No supplies needed", 722, 408, 27, Ivory);
        auto status = plan.ready() ? "Enter    " + std::string(ProjectNames[slot]) : plan.blocked;
        c_.facet({ 720, 564, 570, 53 }, plan.ready() ? 0xffec9a : Slate, plan.ready() ? 0xfca839 : Night, 10);
        c_.text(status, 1005, 588, 29, plan.ready() ? Ink : Coral, Center, 535);
        for (int n = 0; n < 10; ++n) {
            int x = 104 + n * 123;
            c_.facet({ x, 644, 115, 61 }, Slate, Night, 7);
            c_.text(StockNames[n], x + 58, 659, 22, Mist, Center);
            c_.text(to_string(g.bag[n]), x + 58, 686, 29, g.bag[n] ? Gold : Ivory, Center);
        }
    }
    if (notice_.empty() || clock_ >= until_)
        c_.text("Left / Right   Section       Up / Down   Select       Enter   Make       B   Close", 720,
            730, 24, Mist, Center);
}
void Expedition::heartMap()
{
    auto& g = heart_;
    int i = heartPilot_;
    auto& s = g.snakes[i];
    int id = mapDistrict_, zone = frontierBiome(districtCenter(id)), kind = districtSite(id);
    glass({ 85, 42, 1270, 724 }, 247);
    c_.text("Frontier atlas", 142, 96, 48, Gold);
    c_.text("96 km x 72 km    /    " + to_string(g.explored.count()) + " of 6912 districts", 720, 96, 28,
        Aqua, Center);
    c_.text("Esc   Return", 1306, 96, 29, Ivory, Right);
    for (int dx = -4; dx <= 4; ++dx)
        for (int dz = -3; dz <= 3; ++dz) {
            int j = districtId(id % WildCols + dx, id / WildCols + dz);
            auto point = districtCenter(j);
            int b = frontierBiome(point), k = districtSite(j);
            int x = 145 + (dx + 4) * 80, y = 150 + (dz + 3) * 80;
            auto tone = FrontierColors[b];
            bool known = g.explored[j];
            bool marked = j == id;
            c_.facet({ x, y, 78, 78 }, marked ? Gold : known ? tone : Line, marked ? Gold : Ink, 6);
            c_.facet({ x + 3, y + 3, 72, 72 }, mix(Ink, tone, known ? .67f : .38f),
                mix(Ink, tone, known ? .38f : .21f), 5);
            for (int u = 0; u < 6; ++u)
                for (int v = 0; v < 6; ++v) {
                    auto q = point + Vec3 { (u - 2.5f) * 160, 0, (v - 2.5f) * 160 };
                    auto ground = frontierSite(q.x, q.z);
                    if (ground.bed < 0)
                        c_.fill({ x + 6 + u * 11, y + 6 + v * 11, 11, 11 }, 0x4cc7ee, 113);
                    else if (ground.bed > 17)
                        c_.fill({ x + 8 + u * 11, y + 8 + v * 11, 7, 7 }, tone, 74);
                }
            if (k == -1)
                icons_.icon(Sprite::Wood, x + 39, y + 39, 32);
            else if (k >= 0) {
                if (g.cleared[j])
                    icons_.icon(Sprite::Trophy, x + 39, y + 39, 29);
                else {
                    c_.circle(x + 39, y + 39, 16, Ink);
                    c_.text(to_string(k + 1), x + 39, y + 37, 27, SigilTone[k], Center);
                }
            }
            if (g.ports[j]) c_.sparkle(x + 62, y + 16, 8, Lime);
            auto mapDot = [&](Vec3 q, Color color) {
                auto v = frontierDelta(point, q);
                int a = x + 39 + int(v.x * .064f), b = y + 39 + int(v.z * .064f);
                c_.circle(a, b, 7, Ink);
                c_.circle(a, b, 5, color);
            };
            for (auto& d : g.dens)
                if (districtAt(d.p) == j) mapDot(d.p, Gold);
            if (districtAt(s.p) == j) mapDot(s.p, Aqua);
        }
    auto header = kind == -1 ? districtName(id) : kind >= 0 ? BeastNames[kind + 6] : "Wilderness";
    c_.text(header, 912, 181, 47, Gold, Left, 389);
    c_.text(FrontierNames[zone], 915, 229, 32, FrontierColors[zone]);
    c_.text("District  " + to_string(id % WildCols + 1) + " / " + to_string(id / WildCols + 1)
            + (g.explored[id] ? "   Explored" : "   Uncharted"),
        915, 269, 26, Ivory);
    c_.fill({ 910, 303, 382, 2 }, Line);
    for (int j = 0; j < 4; ++j) {
        int y = 343 + 40 * j;
        c_.text(to_string(j + 1) + "   " + BeastNames[6 + j], 914, y, 30, SigilTone[j]);
        c_.text((g.sigils & (1u << j))          ? "Defeated"
                : j == 3 && (g.sigils & 7) != 7 ? "Sealed"
                                                : "Hunt",
            1291, y, 25, Ivory, Right);
    }
    c_.text("T   Nearest town     J   Next hunt", 914, 526, 27, Aqua);
    for (int n = 0; n < 2; ++n) {
        int y = 578 + 61 * n;
        c_.facet({ 914, y, 388, 52 }, n ? Slate : 0xffe989, n ? Night : 0xffac38, 8);
        c_.text(n ? "V    Travel between towns" : "Enter    Mark waypoint", 1108, y + 24, 28, n ? Ivory : Ink,
            Center);
    }
    c_.text(g.players == 2
            ? "Arrows   Pan     Space   Locate     1 / 2   Switch player    P" + to_string(i + 1)
            : "Arrows   Pan    Space   Locate    Gold   Camp    Aqua   You    Tree   Trading post",
        720, 732, 24, Mist, Center);
}
void Expedition::heartOverlay()
{
    auto& g = heart_;
    bool crown = page_ == Page::HeartCrown;
    glass({ 350, 119, 740, 558 }, 245);
    icons_.icon(crown ? Sprite::Trophy : Sprite::Head, 720, 192, 84);
    c_.text(crown ? "Crown of the wild" : "Survival paused", 720, 279, 58, Gold, Center);
    c_.text(crown ? "The rivers run clear again. The frontier is yours."
                  : "Day " + to_string(g.day()) + "    /    " + to_string(g.kills) + " hunts    /    "
                + to_string(g.dens.size()) + " camps",
        720, 341, 31, Ivory, Center, 674);
    c_.text(crown ? "Keep exploring with your new crown."
                  : to_string(g.explored.count()) + " districts     " + to_string(g.opened) + " towns     "
                + to_string(std::popcount(g.sigils)) + " of 4 guardians",
        720, 392, 28, Aqua, Center);
    c_.facet({ 486, 475, 468, 61 }, 0xffee94, 0xffa831, 10);
    c_.text("Enter    Continue", 720, 504, 32, Ink, Center);
    glass({ 486, 548, 468, 61 }, 220);
    c_.text("L    Save and return to title", 720, 577, 30, Ivory, Center);
}

void Expedition::heartNest()
{
    auto& g = heart_;
    glass({ 64, 52, 1312, 703 }, 245);
    c_.text("Lost hatchlings", 115, 105, 51, Gold);
    c_.text(to_string(std::popcount(g.hatched)) + " / 12    "
            + (g.players == 2 ? "P" + to_string(heartPilot_ + 1) : "companions"),
        720, 105, 31, Aqua, Center);
    c_.text("Esc   Return", 1313, 106, 29, Ivory, Right);
    for (int b = 0; b < 12; ++b) {
        int x = 115 + b % 4 * 302, y = 160 + b / 4 * 125;
        Color hue = FrontierColors[b];
        bool known = g.hatched & (1u << b);
        c_.facet({ x, y, 288, 111 }, b == brood_ ? Gold : Line, b == brood_ ? Ivory : Night, 12);
        c_.facet({ x + 3, y + 3, 282, 105 }, mix(Ink, hue, .26f), Night, 11);
        int cx = x + 52, cy = y + 54;
        c_.glow(cx, cy, 59, hue, 86);
        if (known) {
            c_.circle(cx - 13, cy - 12, 17, hue);
            c_.circle(cx + 13, cy - 12, 17, hue);
            for (int a : { -1, 1 }) {
                c_.circle(cx + 13 * a, cy - 12, 11, Ink);
                c_.circle(cx + 13 * a + 3, cy - 16, 4, Ivory);
            }
            c_.circle(cx, cy + 8, 21, hue);
            c_.line(cx - 9, cy + 12, cx + 9, cy + 12, Ink);
            c_.fill({ cx - 2, cy + 13, 4, 10 }, Coral);
        } else {
            for (int j = -28; j <= 28; ++j) {
                int u = int((21 + j * .15f) * std::sqrt(1 - j * j / 784.f));
                c_.fill({ cx - u, cy + j, 1 + u * 2, 1 }, mix(hue, Ivory, .53f - j * .012f));
            }
            c_.circle(cx + 7, cy + 8, 6, mix(hue, Ink, .4f));
            c_.circle(cx - 4, cy - 9, 5, hue);
            c_.sparkle(cx - 13, cy - 17, 9, Ivory);
        }
        c_.text(CompanionNames[b], x + 98, y + 29, 31, hue);
        c_.text(FrontierNames[b], x + 98, y + 60, 26, Ivory, Left, 177);
        c_.text(g.companion[heartPilot_] == b ? "Following"
                : known                       ? "Hatched"
                                              : "Nest",
            x + 98, y + 85, 22, known ? Lime : Mist);
    }
    int i = heartPilot_;
    bool have = g.hatched & (1u << brood_);
    auto target = clutchAt(g.clutchSite(i, brood_));
    int gap = int(std::ceil(frontierDistance(g.snakes[i].p, target)));
    c_.text(CompanionGifts[brood_ % 4], 117, 570, 36, Aqua);
    c_.text(have ? "Choose a companion to follow your snake."
                 : std::string(g.dens.empty() ? "Build a fire, then bring " : "Bring ") + OfferingText[brood_]
                + " to this nest.",
        117, 620, 29, Ivory, Left, 648);
    c_.facet({ 789, 575, 527, 78 }, 0xffea96, 0xffa32b, 11);
    std::string label = have ? (g.companion[i] == brood_ ? "Rest companion" : "Call companion")
        : gap <= 6           ? "Hatch " + std::string(CompanionNames[brood_])
                             : "Track nest    " + to_string(gap) + " m";
    c_.text("Enter    " + label, 1052, 612, 32, Ink, Center, 498);
    c_.text(g.players == 2 ? "Arrows   Browse     1 / 2   Switch player      N   Close"
                           : "Arrows   Browse      Enter   Select      N   Close",
        720, 699, 26, Mist, Center);
}
}
