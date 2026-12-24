#include "Expedition.hpp"
#include "RangeGuide.hpp"
#include "RangeLand.hpp"
#include <bit>
#include <cmath>

namespace snakecraft::wild {
namespace {
    using enum Align;
    constexpr Color Rose = 0xff94d5;
    constexpr int Cell = ChartArea.w / 4;
    static_assert(ChartArea.h == 3 * Cell);
    SDL_Point chartPosition(Vec3 p)
    {
        p = wrapRange(p);
        return { ChartArea.x + int(p.x * ChartArea.w / RangeWidth),
            ChartArea.y + int(p.z * ChartArea.h / RangeDepth) };
    }
    Vec3 chartPoint(SDL_Point p)
    {
        return { (p.x - ChartArea.x) * RangeWidth / ChartArea.w, 0,
            (p.y - ChartArea.y) * RangeDepth / ChartArea.h };
    }
    std::string num(int n)
    {
        return std::to_string(n);
    }
    constexpr const char* notes[] { "Kites over the cherry orchards", "Sweet smoke from the apiaries",
        "An old bell in the blue ice", "Pearl divers and crystal spires", "Forge fires beneath the mountain",
        "A crescent moon over the rooftops", "A watchtower above the dunes", "Lanterns in the willow marsh",
        "A city keeping perfect time", "Balloon docks in the high country",
        "Lightning behind the storm towers", "The last light on the coast" };
}

// Shade a chart from the exact height field used for flight and swimming.
// Build it lazily and cache it. Markers, routes and progress stay dynamic.
void Expedition::makeChart()
{
    constexpr int W = ChartArea.w / 2, H = ChartArea.h / 2;
    auto image = pixels(W, H);
    std::array<float, W> previous { };
    for (int y = 0; y < H; ++y) {
        auto row = reinterpret_cast<Uint32*>(static_cast<char*>(image->pixels) + y * image->pitch);
        float last = 0;
        for (int x = 0; x < W; ++x) {
            auto sample = sampleLand((x + .5f) * RangeWidth / W, (y + .5f) * RangeDepth / H);
            float rise = x && y ? (sample.bed - last) * .025f + (sample.bed - previous[x]) * .037f : 0;
            last = previous[x] = sample.bed;
            Color c = mix(sample.tint, 0x061c32, .33f);
            if (sample.bed < 0)
                c = mix(0x228da8, 0x083074, -sample.bed / 9);
            else if (sample.road)
                c = 0xf6d179;
            else {
                if (int(sample.bed) % 17 == 0 && sample.bed > 23) c = mix(c, Ink, .17f);
                c = rise > 0 ? mix(c, Ivory, std::min(.46f, rise)) : mix(c, 0x091831, std::min(.62f, -rise));
            }
            row[x] = rgba(c);
        }
    }
    chartTexture_ = c_.texture(image.get());
    SDL_SetTextureScaleMode(chartTexture_.get(), SDL_ScaleModeLinear);
}

void Expedition::rangeTravel(int region, RangeGoal goal)
{
    auto& g = range_;
    if (goal == RangeGoal::Pin) {
        if (g.relics & (1u << region)) {
            notify("Relic already collected");
            return;
        }
        g.mark(chartPlayer_, relicAt(region));
    } else if (goal == RangeGoal::Town)
        g.towardTown(chartPlayer_, region);
    else if (goal == RangeGoal::Boss && g.bossActive()) {
        g.snakes[chartPlayer_].target = { RangeGoal::Boss, region, 0,
            { HeartTree.x, landHeight(HeartTree.x, HeartTree.z), HeartTree.z } };
    } else
        g.select(chartPlayer_, region);
    menu(Page::RangePlay);
    sound_->play(Cue::Select);
}

void Expedition::chartPick(SDL_Point p, bool pin)
{
    if (SDL_PointInRect(&p, &ChartArea)) {
        Vec3 mark = chartPoint(p);
        chartRegion_ = regionAt(mark);
        if (pin) {
            range_.mark(chartPlayer_, mark);
            menu(Page::RangePlay);
        }
        notice_.clear();
        sound_->play(Cue::Select);
    } else if (SDL_PointInRect(&p, &ChartPlayer) && range_.players == 2) {
        chartPlayer_ = 1 - chartPlayer_;
        chartRegion_ = range_.snakes[chartPlayer_].target.region;
    } else if (SDL_PointInRect(&p, &ChartGo))
        rangeTravel(chartRegion_,
            range_.bossActive() && chartRegion_ == regionAt(HeartTree) ? RangeGoal::Boss : RangeGoal::Nest);
    else if (SDL_PointInRect(&p, &ChartTown))
        rangeTravel(chartRegion_, RangeGoal::Town);
    else if (SDL_PointInRect(&p, &ChartRelic))
        rangeTravel(chartRegion_, RangeGoal::Pin);
    else if (SDL_PointInRect(&p, &ChartWonders))
        openWonders();
    else if (SDL_PointInRect(&p, &ChartBack))
        menu(Page::RangePlay);
}

void Expedition::rangeChart()
{
    if (!chartTexture_) makeChart();
    auto& g = range_;
    auto& pilot = g.snakes[chartPlayer_];
    const int w = chartRegion_;
    const auto color = RegionColor[w];
    const bool lit = g.beacons & (1u << w);
    const bool relic = g.relics & (1u << w);
    const int saved = std::popcount(g.rescued[w]);
    c_.fill({ 0, 0, ScreenW, ScreenH }, 0x060f21);
    c_.glow(1224, 158, 530, color, 49);
    c_.text("Evercoil", 42, 50, 65, Ivory);
    c_.text("4.8 x 3.6 km", 283, 56, 31, Gold);
    c_.text(num(std::popcount(g.visited)) + " / 12 regions     " + num(g.cubs()) + " / 36 cubs     "
            + num(std::popcount(g.beacons)) + " / 12 beacons",
        912, 55, 27, Mist, Right, 444);
    glass(inset(ChartArea, -9), 255);
    c_.blit(chartTexture_.get(), ChartArea);
    c_.clip(&ChartArea);
    for (int i = 0; i < RegionCount; ++i) {
        auto [x, y] = chartPosition(cityAt(i));
        bool active = i == w;
        SDL_Rect box { x - Cell / 2, y - Cell / 2, Cell, Cell };
        if (!active) c_.fill(box, Ink, g.visited & (1u << i) ? 24 : 65);
        c_.fill({ box.x, box.y, box.w, 1 }, Ink, 95);
        c_.fill({ box.x, box.y, 1, box.h }, Ink, 95);
        if (active) {
            for (int dir : { -1, 1 }) {
                c_.fill({ x - 110, y + (dir > 0 ? 106 : -110), 220, 4 }, Gold);
                c_.fill({ x + (dir > 0 ? 106 : -110), y - 110, 4, 220 }, Gold);
            }
        }
        auto hue = RegionColor[i];
        c_.facet({ x - 79, y - 51, 158, 34 }, 0x0c2235, 0x061022, 9, 213);
        c_.text(Planets[i].name, x, y - 35, 25, active ? Gold : Ivory, Center, 143);
        // Crown, wisps, signal tower and winged relic correspond to real map landmarks.
        c_.circle(x, y, 13, Ink);
        for (int j = -1; j < 2; ++j)
            c_.fill({ x + j * 6 - 2, y - 6, 5, 12 }, hue);
        c_.fill({ x - 8, y - 1, 17, 8 }, hue);
        c_.fill({ x - 2, y + 2, 5, 5 }, Ink);
        auto [wx, wy] = chartPosition(lookoutAt(i));
        c_.circle(wx, wy, 9, Ink);
        c_.sparkle(wx, wy, 7, g.wonders & (1u << i) ? Aqua : Gold);
        auto [bx, by] = chartPosition(beaconAt(i));
        bool done = g.beacons & (1u << i);
        c_.facet({ bx - 10, by - 12, 21, 25 }, Ink, Ink, 10);
        c_.facet({ bx - 6, by - 8, 13, 17 }, Ivory, done ? Lime : 0x9c65ff, 6);
        if (done) c_.sparkle(bx, by, 11, Lime);
        if (!(g.relics & (1u << i))) {
            auto [u, v] = chartPosition(relicAt(i));
            c_.circle(u, v, 9, Ink);
            c_.circle(u, v, 7, Gold);
            c_.circle(u, v, 4, Ink);
        }
        for (int j = 0; j < 3; ++j) {
            if (g.rescued[i] & (1u << j)) continue;
            auto [xj, yj] = chartPosition(nestAt(i, j));
            c_.circle(xj, yj, 6, Ink);
            c_.circle(xj, yj, 4, Ivory);
        }
    }
    auto [vx, vy] = chartPosition(Haven);
    c_.circle(vx, vy, 10, Ink);
    c_.facet({ vx - 6, vy - 7, 13, 15 }, Ivory, Rose, 6);
    if (pilot.target.kind == RangeGoal::Song) {
        auto r = pilot.target.region;
        auto prev = chartPosition(songGate(r, 0));
        for (int n = 0; n < GateCount; ++n) {
            auto pt = chartPosition(songGate(r, n));
            c_.line(prev.x, prev.y, pt.x, pt.y, Gold);
            c_.circle(pt.x, pt.y, 4, n < pilot.target.index ? Lime : Gold);
            prev = pt;
        }
    }
    auto [hx, hy] = chartPosition(HeartTree);
    c_.circle(hx, hy, 11, Ink);
    c_.sparkle(hx, hy, 9, g.bossActive() ? Coral : Lime);

    // Follow the shortest wrapped route. A segment crossing an edge is
    // displayed on both sides of the chart, just as the snake travels it.
    for (int i = 0; i < g.players; ++i) {
        const auto& s = g.snakes[i];
        auto hue = i ? Rose : Aqua;
        auto delta = rangeDelta(s.p, s.target.p);
        int count = std::max(1, int(rangeDistance(s.p, s.target.p) / 47));
        for (int j = 1; j < count; ++j) {
            auto [x, y] = chartPosition(s.p + delta * (float(j) / count));
            c_.circle(x, y, 3, Ink);
            c_.circle(x, y, 2, hue);
        }
        auto [u, v] = chartPosition(s.target.p);
        c_.circle(u, v, 9, Ink);
        c_.sparkle(u, v, 9, Gold);
        auto [x, y] = chartPosition(s.p);
        c_.glow(x, y, 26, hue, 173);
        c_.circle(x, y, 9, Ink);
        c_.circle(x, y, 6, hue);
        int dx = int(13 * std::sin(s.yaw)), dy = -int(13 * std::cos(s.yaw));
        c_.circle(x + dx, y + dy, 3, hue);
        if (g.players == 2) c_.text(i ? "2" : "1", x + 14, y - 12, 22, hue, Center, 20, 2);
    }
    c_.clip(nullptr);
    c_.text("Arrows   Select    Right-click   Pin    J   Sky trails    C   Haven    G   Return", 483, 788, 24,
        Ivory, Center, 872);

    c_.text("Set course", 975, 59, 42, Ivory);
    glass(ChartPlayer, 217);
    c_.text(g.players == 2 ? (chartPlayer_ ? "P2    Switch   1" : "P1    Switch   2") : "Solo", 1296, 60, 26,
        chartPlayer_ ? Rose : Aqua, Center);
    glass({ 957, 104, 448, 653 }, 225);
    c_.text(Planets[w].name, 1181, 162, 58, color, Center, 389);
    c_.text(notes[w], 1181, 211, 27, Ivory, Center, 400);
    c_.fill({ 991, 248, 384, 1 }, Line);
    c_.text(CityNames[w], 990, 288, 32, Gold);
    c_.text(metres(rangeDistance(pilot.p, cityAt(w))), 1370, 288, 30, Ivory, Right);
    c_.text(num(saved) + "/3 cubs", 990, 337, 28, Ivory);
    c_.text(lit          ? "Beacon lit"
            : saved == 3 ? "Beacon ready"
                         : "Beacon asleep",
        1370, 337, 28, lit ? Lime : Mist, Right);
    c_.text(lit ? "Permanent gift" : "Local gift", 990, 395, 27, color);
    c_.text(RangeGifts[w], 990, 430, 31, Ivory, Left, 383);
    c_.fill({ 991, 464, 384, 1 }, Line);
    c_.text("Tracking    " + destination(pilot.target), 1181, 502, 26, Aqua, Center, 399);
    auto control = [&](SDL_Rect box, const std::string& name, bool primary = false) {
        c_.facet(box, primary ? Ivory : 0x688eb4, primary ? 0xe99129 : 0x21406b, 12);
        c_.facet(inset(box, 2), primary ? 0xffeb90 : 0x28496b, primary ? 0xffb335 : 0x102542, 10);
        c_.text(
            name, box.x + box.w / 2, box.y + box.h / 2 - 1, 29, primary ? Ink : Ivory, Center, box.w - 24);
    };
    control(ChartGo,
        g.bossActive() && w == regionAt(HeartTree) ? "Enter    Face Thornwing"
            : lit                                  ? "Enter    Return to city"
            : saved == 3                           ? "Enter    Light beacon"
                                                   : "Enter    Track next cub",
        true);
    control(ChartTown, "T    City");
    control(ChartRelic, relic ? "Relic found" : "R    Sky relic");
    control(ChartWonders, "O    Wonders");
    control(ChartBack, "G    Return");
}
} // namespace snakecraft::wild
