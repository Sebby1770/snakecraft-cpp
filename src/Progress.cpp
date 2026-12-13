#include "Progress.hpp"

namespace snakecraft::wild {

bool Survival::upgrade(Upgrade stat)
{
    auto i = static_cast<std::size_t>(stat);
    if (status != Status::Playing || i >= realm.ranks.size() || realm.rank(stat) >= MaxRank
        || realm.coins < realm.price(stat))
        return false;
    realm.coins -= realm.price(stat);
    ++realm.ranks[i];
    return true;
}

bool Survival::evolve(Form form)
{
    if (status != Status::Playing || form < Form::Ember || form > Form::Tempest) return false;
    if (canEvolve(realm))
        realm.form = form;
    else if (canAscend(realm) && form == realm.form)
        realm.ascended = true;
    else
        return false;
    health = stamina = 100;
    realm.cooldown = 0;
    return true;
}

bool Survival::service(int option)
{
    int town = townAt(head());
    if (status != Status::Playing || town < 0 || airborne()) return false;
    switch (option) {
    case 0: {
        const unsigned bit = 1u << town;
        if ((realm.quests & bit) || supplies(*this, town) < Jobs[town].goal) return false;
        if (town == 0) wood -= Jobs[town].goal;
        if (town == 2) ore -= Jobs[town].goal;
        realm.quests |= bit;
        realm.coins += QuestCoins;
        realm.xp += QuestXP;
        score += 125;
        break;
    }
    case 1:
        if (realm.coins < 3 || hunger >= 100) return false;
        realm.coins -= 3;
        hunger = std::min(100.f, hunger + 45);
        break;
    case 2:
        if (realm.coins < 5 || health >= 100) return false;
        realm.coins -= 5;
        health = std::min(100.f, health + 50);
        break;
    case 3:
        if (town == 0 && wood >= 2) {
            wood -= 2;
            realm.coins += 3;
        } else if (town == 1 && realm.coins >= 5) {
            realm.coins -= 5;
            wood += 2;
        } else if (town == 2 && realm.coins >= 4) {
            realm.coins -= 4;
            ++ore;
        } else
            return false;
        break;
    default:
        return false;
    }
    return true;
}

} // namespace snakecraft::wild
