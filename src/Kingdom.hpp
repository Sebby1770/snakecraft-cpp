#pragma once

#include "Terrain.hpp"

#include <array>
#include <vector>

namespace snakecraft::wild {

struct Town {
    const char* name;
    const char* host;
    float x, z;
    Vec3 at(float dx = 0, float dz = 0) const { return { x + dx, ground(x + dx, z + dz), z + dz }; }
};

inline constexpr std::array<Town, 3> Towns { { { "Crownspire", "Queen Saffron", 0, -20 },
    { "Petalwick", "Pip the gardener", -23, -6 }, { "Frostcoil", "Skadi the keeper", 22, 9 } } };
inline constexpr float TownRadius = 9.f;
struct Lot {
    float x, z, radius;
};
inline constexpr std::array<Lot, 11> Lots { { { -5.6f, 4, 1.58f }, { 5.6f, 4, 1.58f }, { -6, -.5f, 1.68f },
    { 6, -.5f, 1.68f }, { -4.8f, -5, 1.64f }, { 4.8f, -5, 1.64f }, { 0, -6.2f, 2.1f }, { -3, 6.6f, .48f },
    { 3, 6.6f, .48f }, { -2.8f, -1.4f, .88f }, { 2.8f, -1.4f, .88f } } };

enum class EnemyKind { Beetle, Viper, King };
struct Enemy {
    EnemyKind kind = EnemyKind::Beetle;
    Vec3 pos;
    float yaw = 0, stun = 0, windup = 0, charge = 0, cooldown = 0;
    int hp = 1;
};

enum class Form { Hatchling, Ember, Glacier, Tempest };
enum class Upgrade { Scales, Lungs, Pulse };
inline constexpr int EvolveXP = 60, AscendXP = 175;
inline constexpr int MaxRank = 3;
inline constexpr int enemyHealth(EnemyKind k)
{
    return k == EnemyKind::King ? 12 : k == EnemyKind::Viper ? 3 : 2;
}

struct Realm {
    int coins = 0, xp = 0, victories = 0;
    unsigned visited = 0, quests = 0;
    std::array<int, 3> ranks { };
    Form form = Form::Hatchling;
    bool ascended = false, kingDefeated = false;
    float cooldown = 0, wave = 0;
    Vec3 origin;
    std::vector<Enemy> enemies;

    int rank(Upgrade stat) const { return ranks[static_cast<int>(stat)]; }
    float reach() const { return 5.4f + rank(Upgrade::Pulse) * 1.2f + (ascended ? 1.4f : 0); }
    float recharge() const { return (form == Form::Tempest ? 1.25f : 2.1f) - (ascended ? .25f : 0); }
    int power() const { return 1 + (form == Form::Ember ? 1 : 0) + (ascended ? 1 : 0); }
    float damageScale() const
    {
        return 1.f - .12f * rank(Upgrade::Scales) - (form == Form::Glacier ? .24f : 0);
    }
    float staminaScale() const { return 1.f - .16f * rank(Upgrade::Lungs); }
    int price(Upgrade stat) const { return 6 + rank(stat) * 6; }
};
inline int townAt(Vec3 p)
{
    for (int i = 0; i < int(Towns.size()); ++i) {
        float x = p.x - Towns[i].x, z = p.z - Towns[i].z;
        if (x * x + z * z <= TownRadius * TownRadius) return i;
    }
    return -1;
}
} // namespace snakecraft::wild
