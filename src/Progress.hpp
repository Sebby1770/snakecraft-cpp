#pragma once

#include "Survival.hpp"

namespace snakecraft::wild {

struct Commission {
    const char* title;
    const char* request;
    const char* trade;
    int goal;
};
inline constexpr std::array<Commission, 3> Jobs {
    { { "Repair the gates", "Bring me 2 wood for the gates.", "Sell 2 wood for 3 coins", 2 },
        { "Harvest feast", "Taste 6 apples across the island.", "Buy 2 wood for 5 coins", 6 },
        { "Light the beacon", "I need 2 ore for our beacon.", "Buy 1 ore for 4 coins", 2 } }
};
inline constexpr int QuestXP = 25, QuestCoins = 12;
inline int supplies(const Survival& game, int town)
{
    return town == 0 ? game.wood : town == 1 ? game.eaten : game.ore;
}
inline bool canAscend(const Realm& r)
{
    return r.form != Form::Hatchling && !r.ascended && r.xp >= AscendXP && r.visited == 7;
}
inline bool canEvolve(const Realm& r)
{
    return r.form == Form::Hatchling && r.xp >= EvolveXP;
}

} // namespace snakecraft::wild
