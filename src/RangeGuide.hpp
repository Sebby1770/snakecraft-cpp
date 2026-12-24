#pragma once
#include "Evercoil.hpp"
#include "Starcoil.hpp"
#include "Graphics.hpp"
#include <string>

namespace snakecraft::wild {
inline constexpr SDL_Rect ChartArea { 44, 99, 880, 660 };
inline constexpr SDL_Rect ChartPlayer { 1195, 37, 202, 49 };
inline constexpr SDL_Rect ChartGo { 978, 547, 406, 55 };
inline constexpr SDL_Rect ChartTown { 978, 613, 198, 51 };
inline constexpr SDL_Rect ChartRelic { 1186, 613, 198, 51 };
inline constexpr SDL_Rect ChartBack { 1186, 684, 198, 56 };
inline constexpr SDL_Rect ChartWonders { 978, 684, 198, 56 };
inline std::string songTime(int score)
{
    if (!score) return "--";
    return std::to_string(score / 100) + "." + std::to_string(score / 10 % 10) + std::to_string(score % 10)
        + " s";
}
inline std::string metres(float distance)
{
    if (distance < 1000) return std::to_string(int(std::round(distance))) + " m";
    int tenths = int(std::round(distance / 100.f));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " km";
}

inline const char* cubName(int region, int index)
{
    constexpr const char* siblings[RegionCount][2] { { "Clover", "Bud" }, { "Bumble", "Maple" },
        { "Rime", "Flurry" }, { "Cove", "Ripple" }, { "Cinder", "Soot" }, { "Orbit", "Dusk" },
        { "Pollen", "Sunny" }, { "Glim", "Reed" }, { "Bolt", "Tick" }, { "Cirrus", "Breeze" },
        { "Flash", "Rumble" }, { "Ray", "Dew" } };
    return index == 0 ? Planets[region].cub : siblings[region][index - 1];
}

inline std::string destination(const RangeTarget& target)
{
    switch (target.kind) {
    case RangeGoal::Town: return CityNames[target.region];
    case RangeGoal::Nest: return std::string(cubName(target.region, target.index)) + "'s nest";
    case RangeGoal::Beacon: return std::string(Planets[target.region].name) + " beacon";
    case RangeGoal::Song:
        return std::string(Spirits[target.region].name) + "    " + std::to_string(target.index + 1) + "/"
            + std::to_string(GateCount);
    case RangeGoal::Boss: return "The Heart Tree";
    case RangeGoal::Pin:
        if (rangeDistance(target.p, lookoutAt(target.region)) < 10) return WonderNames[target.region];
        if (rangeDistance(target.p, Haven) < 4) return "Haven";
        return rangeDistance(target.p, relicAt(target.region)) < 10 ? "Sky relic" : "Your marker";
    }
    return { };
}
} // namespace snakecraft::wild
