#pragma once

#include "Raster.hpp"
#include <array>

namespace snakecraft::wild {

enum class Trim { Plain, Fins, Flowers, Horns, Cobra, Crown, Aurora, Moonfin, Storm, Eclipse, Solstice };
struct Outfit {
    const char* name;
    const char* goal;
    Color scales, flank, spots, highlight, belly, scarf;
    Trim trim;
};

// Order corresponds to the permanent wardrobe unlock bits in the preferences file.
inline constexpr std::array<Outfit, 11> Outfits { {
    { "Sprout", "Your first adventure", 0xa3dc27, 0x7cbd26, 0x419842, 0xc9f23e, 0xffec92, 0xff293a,
        Trim::Plain },
    { "Lagoon", "Dive into the blue", 0x28d6e0, 0x149bd0, 0x1651a1, 0x8ffff1, 0xc5ffed, 0xff7724,
        Trim::Fins },
    { "Cherry Bloom", "Eat 10 apples in one run", 0xff8cae, 0xeb6591, 0xc63f78, 0xffdaea, 0xffedcf, 0x2cc492,
        Trim::Flowers },
    { "Stardust", "Collect all 3 stars to hatch Nova", 0x9162e6, 0x6b48be, 0x422798, 0x6fffee, 0xdaeeff,
        0x42e2ea, Trim::Horns },
    { "Sun King", "Survive all 3 nights", 0xffb133, 0xf57823, 0xc63733, 0xfff286, 0xffefba, 0xb90048,
        Trim::Crown },
    { "Royal Cobra", "Defeat the King Cobra", 0x5338b0, 0x382b78, 0xffb732, 0xffeb80, 0xffe2b1, 0xe7397b,
        Trim::Cobra },
    { "Aurora", "Finish all three Sky Rush courses", 0x48ebc1, 0x117d9e, 0x4a49b3, 0xf7e8ff, 0xd4fff9,
        0xc960ee, Trim::Aurora },
    { "Moonfin", "Bring Bellhaven home in Tidebound", 0x715aff, 0x3972ae, 0x26245e, 0x65ffed, 0xe4f8ff,
        0xff6d80, Trim::Moonfin },
    { "Stormheart", "Save the dragon of Tempest Keep", 0x193781, 0x1263ac, 0xffab36, 0x70f3ff,
        0xffeea7, 0xf63e55, Trim::Storm },
    { "Eclipse", "Free the guardian of Nightbloom", 0x7151ce, 0x352781, 0xfb8ac2, 0xffef89,
        0xbbfcff, 0xff5079, Trim::Eclipse },
    { "Solstice", "Decide the fate of Everdawn", 0x20d9b9, 0x097c9d, 0x26418a, 0xffd94e,
        0xffefd0, 0xff5673, Trim::Solstice },
} };

struct PhotoLens {
    float yaw = 0, pitch = .24f, distance = 6.4f;
    void adjust(float turn, float tilt, float zoom);
};

void headpiece(Raster& r, Vec3 head, float yaw, const Outfit& suit);
void wings(Raster& r, Vec3 root, float yaw, float time, Color accent);
void starGem(Raster& r, Vec3 center, float radius, float time);
void shrine(Raster& r, Vec3 base, float time, bool collected);

} // namespace snakecraft::wild
