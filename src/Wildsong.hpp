#pragma once
#include "RangeMap.hpp"

namespace snakecraft::wild {
struct Spirit {
    const char* name;
    const char* course;
    const char* call;
    const char* memory;
};
inline constexpr std::array<Spirit, RegionCount> Spirits {
    { { "Briar", "Blossom Run", "I lost the sound of spring in the windmills.",
          "A pink bud opens on every antler." },
        { "Saffron", "Honey Drift", "The bees left before I could learn their dance.",
            "The hives hum a low, familiar chord." },
        { "Runa", "Glacier Dive", "My little brother is asleep under the ice.",
            "A second set of wings beats below the lake." },
        { "Iris", "Opal Arch", "Can a flame find its way across the sea?",
            "The divers light their lamps from a feather." },
        { "Forge", "Cinder Crown", "The smiths rang my bell until it cracked.",
            "An old hammer strikes a perfect note." },
        { "Vela", "Moonwake", "I carried the moon until the tide took it.",
            "A silver disc rises from the flood." },
        { "Tamar", "Dune Harp", "Listen for the strings beneath the sand.",
            "A caravan turns toward a forgotten well." },
        { "Wisp", "Lantern Rise", "Follow my sparks. Mind the sleeping reeds.",
            "Tiny lanterns float out of the marsh." },
        { "Tock", "Clocktower", "Someone stole the last minute of the day.",
            "The city gets one more minute of sunset." },
        { "Zephyr", "Kite Line", "A child tied a letter to the highest kite.",
            "The letter says, 'I knew you would come.'" },
        { "Volt", "Thunderhead", "The storm forgot how to let go of the rain.",
            "The first drop lands on a thirsty seed." },
        { "Aster", "First Light", "I kept one ember for the longest night.",
            "Every window faces the sunrise." } }
};
inline constexpr const char* Aspects[] = { "Bloom stag", "Tide manta", "Frost wyrm", "Sun phoenix" };
inline constexpr const char* Gifts[] = { "Dash to recover one heart", "Use half as much flight energy",
    "Dash to drive off nearby hunters", "Pulse recharges twice as fast" };
struct Project {
    const char* name;
    const char* effect;
    int cubs, price;
};
inline constexpr Project Projects[] { { "Hearth lodge", "Recover health and energy at Haven", 1, 5 },
    { "Orchard", "Stars restore an extra 12 energy", 2, 10 },
    { "Windmill", "Dash recharges one second sooner", 4, 15 },
    { "Bathhouse", "Recover from a fall twice as fast", 6, 20 },
    { "Observatory", "Draw in stars from 24 metres", 9, 25 },
    { "Concert hall", "Double the dust from sky trails", 12, 30 } };
inline constexpr unsigned AllBuildings = (1u << std::size(Projects)) - 1;
inline constexpr int GateCount = 9;
inline constexpr float GateRadius = 11;
Vec3 songGate(int region, int index);
Vec3 gateNormal(int region, int index);
int goldTime(int region); // hundredths, from first gate to last
} // namespace snakecraft::wild
