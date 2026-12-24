#include "RangeLand.hpp"

namespace snakecraft::wild {
namespace {
using Dye = std::uint32_t;
struct Palette {
    Dye meadow, pasture, shore, shallows, deep, road;
};
constexpr Palette terrain[] {
    { 0x15966d, 0xadda48, 0xffda8e, 0x22dac8, 0x085db3, 0xcd7949 },
    { 0xd78b33, 0xffcb49, 0xffff9e, 0x5ac2be, 0x116792, 0xefa34b },
    { 0x83bce9, 0xddeffa, 0xd8ffff, 0x58eeff, 0x325bd9, 0xa381b9 },
    { 0x1963ac, 0x309db1, 0xdc9dc5, 0x54fff7, 0x3a45c3, 0x9589d2 },
    { 0x332448, 0x763e56, 0xc03536, 0xff941f, 0xf03926, 0xa35c52 },
    { 0x433183, 0x9555bb, 0x81ddff, 0x53f1f9, 0x1e4db6, 0xb890d5 },
    { 0xd0723f, 0xfabe59, 0xffe484, 0x51e8d4, 0x0695c6, 0xff9a43 },
    { 0x136471, 0x40af87, 0x579786, 0x45f7cf, 0x0f6cad, 0xa78962 },
    { 0x236274, 0x479c8e, 0xc29b61, 0x4ef8ff, 0x1a7bbd, 0xe19652 },
    { 0x5bb7db, 0xa7ebde, 0xffffee, 0x97eeff, 0x5376cd, 0xe7c0a7 },
    { 0x302865, 0x6355af, 0x8a8cff, 0x99caed, 0x574bc8, 0x9a7ad1 },
    { 0x2dba91, 0xa5e66b, 0xffb896, 0x85ffee, 0x439ad6, 0xe6a483 },
};
static_assert(std::size(terrain) == RegionCount);

float blend(float a, float b, float t)
{
    return a + (b - a) * t;
}
float cubic(float t)
{
    return t * t * (3 - 2 * t);
}
float smooth(float lo, float hi, float v)
{
    return cubic(std::clamp((v - lo) / (hi - lo), 0.f, 1.f));
}
Dye stain(Dye a, Dye b, float t)
{
    if (t <= 0) return a;
    if (t >= 1) return b;
    Dye rgb = 0;
    for (auto shift : { 0, 8, 16 })
        rgb |= Dye(blend((a >> shift) & 255u, (b >> shift) & 255u, t)) << shift;
    return rgb;
}
float hash(unsigned x, unsigned z)
{
    auto bits = (x * 0xa4c78315u) ^ (z * 0x94d049bbu);
    bits = (bits ^ (bits >> 16)) * 0x21f0aaadu;
    bits = (bits ^ (bits >> 15)) * 0x735a2d97u;
    return float(bits >> 8) / 8388608.f - 1;
}
// Each octave tiles exactly. Wrapped lattice neighbours keep the gradients
// continuous at both world seams, even for samples just outside the map.
template <int pitch> float noise(float x, float z)
{
    constexpr int w = int(RangeWidth) / pitch, h = int(RangeDepth) / pitch;
    static_assert(w * pitch == RangeWidth && h * pitch == RangeDepth);
    x /= pitch;
    z /= pitch;
    int i = int(x), j = int(z);
    float u = cubic(x - i), v = cubic(z - j);
    int a = (i + 1) % w, b = (j + 1) % h;
    return blend(blend(hash(i % w, j % h), hash(a, j % h), u), blend(hash(i % w, b), hash(a, b), u), v);
}

Dye paint(int biome, float bed, float tone, float path)
{
    auto& b = terrain[biome];
    if (bed < 0) return stain(b.shallows, b.deep, smooth(-.25f, 5.f, -bed));
    Dye hue = stain(b.meadow, b.pasture, tone);
    hue = stain(b.shore, hue, smooth(.55f, 2.8f, bed));
    // Variegated scree, then irregular snowfields following the folds
    // of each peak. Keep the warm rock of the volcanic and desert ranges.
    if (bed > 30) {
        bool hot = biome == 4 || biome == 6;
        auto rock = hot ? stain(0x612e57, 0xde6435, tone) : stain(0x252c58, 0x8776ae, tone);
        float height = bed + (tone - .5f) * 28;
        hue = stain(hue, rock, smooth(35, 55, height));
        hue = stain(hue, hot ? 0xffb149 : 0xd6eeff, smooth(68, 77, height));
    }
    if (path >= 4.1f) return hue;
    auto dust = stain(b.road, 0xffe6ac, .07f + tone * .36f);
    float tracks = 1 - smooth(.06f, .66f, std::abs(path - 1.64f));
    dust = stain(dust, 0xffe8b5, .22f * tracks);
    dust = stain(dust, 0x8e413a, .41f * smooth(2.53f, 3.48f, path));
    return stain(dust, hue, smooth(3.12f, 4.1f, path));
}
} // namespace

RangeSample sampleLand(float x, float z)
{
    x = wrapAxis(x, RangeWidth);
    z = wrapAxis(z, RangeDepth);
    int i = std::min(3, int(x / RegionSize)), j = std::min(2, int(z / RegionSize));
    int biome = RegionGrid[i + 4 * j];
    float u = x - (i + .5f) * RegionSize, v = z - (j + .5f) * RegionSize;
    float ax = std::abs(u), az = std::abs(v);
    constexpr float turn = 2 * Pi / RegionSize;
    // Curving cross-country roads all straighten on approach to a city.
    float column = u - smooth(136, 270, az) * 67 * std::sin(turn * v * 2 + i * 1.3f);
    float row = v - smooth(136, 280, ax) * 83 * std::sin(turn * u * 2 + j * 1.8f);
    float path = std::min(std::abs(column), std::abs(row));

    float large = noise<240>(x, z), folds = noise<120>(x, z);
    float hills = noise<60>(x, z), detail = noise<24>(x, z), speckle = noise<6>(x, z);
    float slope = smooth(15, 230, path);
    float ridges = smooth(120, 405, std::min(ax, az));
    float crest = 1 - std::abs(folds * .73f + hills * .15f);
    float bed = 12
        + (11 * large + 7 * folds + 6 * hills + 2.6f * detail + .37f * speckle) * (.54f + slope * .65f)
        + 60 * ridges * (.42f + .76f * crest + .42f * large);
    // Rivers thread through the foothills. Roads rise just above the water
    // on low causeways, without changing the controls on either bank.
    float river = std::abs(u - 207 - 66 * std::sin(turn * z + i * 1.59f) - 31 * std::sin(3 * turn * z + i)
        - 8 * hills - 3 * detail);
    float width = 21 + 37 * smooth(-.1f, .82f, folds + .37f * large);
    float valley = river - width;
    bed = blend(1.1f + .24f * detail, bed, smooth(0, 150, valley));
    bed -= 7.5f * smooth(-3, 24, -valley);
    bed = std::max(bed, 1.05f - 9 * smooth(4, 25, path));

    // Safe, level foundations and clear sightlines for the authored sites.
    // The starting view faces north along the flower-lined avenue.
    Vec3 p { x, 0, z };
    float plaza = std::sqrt(u * u + v * v) - 68;
    float nest = std::min(rangeDistance(p, beaconAt(biome)), rangeDistance(p, relicAt(biome)));
    for (int k = 0; k < 3; ++k)
        nest = std::min(nest, rangeDistance(p, nestAt(biome, k)));
    float tree = rangeDistance(p, HeartTree) - 100;
    float haven = rangeDistance(p, Haven) - 78;
    // Only suppress trees here. The landmark foundations follow the
    // existing surface and never change a saved character's elevation.
    auto view = p - wonderAt(biome);
    bool landmark = std::abs(view.x) < 49 && view.z >= -46 && view.z <= 158
        && std::abs(view.x) < std::clamp(58 - view.z * .3f, 22.f, 49.f);
    float open = std::min({ plaza, nest - 12, tree, haven });
    float flat = smooth(0, 106, std::min({ plaza, tree, haven })) * smooth(12, 130, nest);
    bed = blend(12, bed, flat);
    float tone = .52f + .37f * hills + .35f * detail + .22f * speckle;
    auto dye = paint(biome, bed, tone, path);
    // Neighbour palette blending removes square colour steps along borders.
    if (ax > 520 || az > 520) {
        int a = (i + (u < 0 ? 3 : 1)) % 4;
        int b = (j + (v < 0 ? 2 : 1)) % 3;
        float sx = .5f * smooth(520, 600, ax), sz = .5f * smooth(520, 600, az);
        auto color = [&](int m, int n) { return paint(RegionGrid[m + n * 4], bed, tone, path); };
        dye = stain(stain(dye, color(a, j), sx), stain(color(i, b), color(a, b), sx), sz);
    }
    return { bed, dye, biome, path < 4.1f, open < 1 || landmark };
}
} // namespace snakecraft::wild
