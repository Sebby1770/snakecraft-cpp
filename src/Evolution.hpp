#pragma once

#include "Kingdom.hpp"
#include "Starfall.hpp"

namespace snakecraft::wild {

struct Lineage {
    const char* name;
    const char* benefit;
    Color scales, shade, light;
};
inline constexpr std::array<Lineage, 4> Forms {
    { { "Hatchling", "Collect XP to evolve", 0x9fdd43, 0x247c5c, 0x8effdd },
        { "Ember", "Double pulse damage", 0xff6636, 0xa81940, 0xffe43e },
        { "Glacier", "24% less damage and longer stuns", 0x58dfff, 0x2450b9, 0xb5fffc },
        { "Tempest", "Faster pulses and 5-second glides", 0x906bff, 0x4939b1, 0x6affee } }
};
inline const Lineage& lineage(Form form)
{
    return Forms[static_cast<std::size_t>(form)];
}

void applyForm(Outfit& suit, Form form, bool ascended);
void drawForm(
    Raster& r, Vec3 head, const std::vector<Vec3>& spine, float yaw, Form form, bool ascended, float time);
void drawPulse(Raster& r, const Realm& realm);
} // namespace snakecraft::wild
