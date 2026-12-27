#include "FrontierLand.hpp"

namespace snakecraft::wild {
namespace {
constexpr int Columns = int(FrontierWidth) / 1000, Rows = int(FrontierDepth) / 1000;

float wrap(float v, float size)
{
    return v - size * std::floor(v / size);
}
float ease(float x)
{
    return x * x * (3 - 2 * x);
}
float smooth(float lo, float hi, float x)
{
    return ease(std::clamp((x - lo) / (hi - lo), 0.f, 1.f));
}
unsigned hash(unsigned x, unsigned z)
{
    unsigned v = (x * 0x3472af57U) ^ (z * 0x1b983793U) ^ 0xfa5c5b21U;
    v = (v ^ (v >> 16)) * 0x7feb352dU;
    v = (v ^ (v >> 15)) * 0x846ca68bU;
    return v ^ (v >> 16);
}

// Each district belongs to its nearest jittered plate. Computing the map once
// keeps district lookups constant-time without storing anything per metre.
const auto& districts()
{
    static const auto table = [] {
        std::array<unsigned char, Columns * Rows> map { };
        for (int z = 0; z < Rows; ++z) {
            for (int x = 0; x < Columns; ++x) {
                unsigned region = 0;
                float nearest = 100;
                for (int j = z / 2 - 1; j <= z / 2 + 1; ++j) {
                    for (int i = x / 2 - 1; i <= x / 2 + 1; ++i) {
                        auto seed = hash((i + Columns / 2) % (Columns / 2), (j + Rows / 2) % (Rows / 2));
                        float dx = x - 2 * i + .35f - 1.7f * float(seed & 255u) / 255;
                        float dz = z - 2 * j + .35f - 1.7f * float((seed >> 8) & 255u) / 255;
                        float d = dx * dx + dz * dz;
                        if (d < nearest) {
                            nearest = d;
                            region = (seed >> 16) % FrontierNames.size();
                        }
                    }
                }
                map[z * Columns + x] = static_cast<unsigned char>(region);
            }
        }
        // A complete set of habitats surrounds the first glade.
        constexpr unsigned char cradle[5][5] { { 2, 2, 10, 3, 3 }, { 2, 7, 10, 8, 3 }, { 9, 7, 0, 8, 1 },
            { 9, 5, 4, 11, 1 }, { 5, 5, 6, 6, 11 } };
        for (int j = 0; j < 5; ++j)
            for (int i = 0; i < 5; ++i)
                map[(Rows / 2 - 2 + j) * Columns + Columns / 2 - 2 + i] = cradle[j][i];
        return map;
    }();
    return table;
}
int region(float x, float z)
{
    int i = std::min(Columns - 1, int(x / 1000)), j = std::min(Rows - 1, int(z / 1000));
    return districts()[j * Columns + i];
}

// All octaves use lattices whose periods divide both dimensions. Wrapping
// the four corner indices preserves slopes through a seam.
template <int Pitch> float noise(float x, float z)
{
    constexpr int w = int(FrontierWidth) / Pitch, h = int(FrontierDepth) / Pitch;
    static_assert(w * Pitch == int(FrontierWidth) && h * Pitch == int(FrontierDepth));
    x /= Pitch;
    z /= Pitch;
    int i = int(x), j = int(z);
    float u = ease(x - i), v = ease(z - j);
    auto sample
        = [](int a, int b) { return float(hash((a % w) + Pitch, (b % h) + Pitch) >> 8) / 8388608.f - 1.f; };
    float a = sample(i, j), b = sample(i, j + 1);
    a += u * (sample(i + 1, j) - a);
    b += u * (sample(i + 1, j + 1) - b);
    return a + v * (b - a);
}
} // namespace

int frontierBiome(Vec3 p)
{
    return region(wrap(p.x, FrontierWidth), wrap(p.z, FrontierDepth));
}

FrontierSite frontierSite(float x, float z)
{
    x = wrap(x, FrontierWidth);
    z = wrap(z, FrontierDepth);
    int i = std::min(Columns - 1, int(x / 1000)), j = std::min(Rows - 1, int(z / 1000));
    int biome = districts()[j * Columns + i];
    float u = x - (1000 * i + 500), v = z - (1000 * j + 500);
    float radius = std::sqrt(u * u + v * v);
    float detail = noise<20>(x, z), grain = noise<5>(x, z), hills = noise<60>(x, z);
    float hue = .51f + .22f * hills + .32f * detail + .29f * grain;
    constexpr float lawn = 1.65f;
    if (radius <= 26) return { lawn, hue, radius, biome };

    float land = noise<400>(x, z), folds = noise<160>(x, z);
    // Biome-specific relief fades to a common profile at district borders.
    float local = 1 - smooth(376, 500, std::max(std::abs(u), std::abs(v)));
    bool peaks = biome == 2 || biome == 3 || biome == 10;
    bool wet = biome == 4 || biome == 6 || biome == 9;
    float climate = peaks ? 1.69f : wet ? .31f : 1.f;
    float strength = 1 + (climate - 1) * local;
    float ridge = 1 - std::abs(folds + .14f * hills + .035f * detail);
    float rise = smooth(84, 355, radius) * (ridge * ridge + .37f * land);
    float bed
        = 10 + 5.7f * hills + 2.1f * detail + .31f * grain + strength * (6 * land + 7 * folds + 61 * rise);
    if (wet) bed -= local * 10.7f;

    // Two interlocking meandering rivers cross every district. Their centre
    // lines are periodic and never reach a parallel district boundary.
    constexpr float k = 2 * Pi / 1000;
    float river = u + 226 + 71 * std::sin(k * v + i) + 24 * std::sin(3 * k * v - i) + hills * 9;
    float brook = v - 233 + 61 * std::sin(k * u - j) + 30 * std::cos(2 * k * u + j) - hills * 11;
    float bank = std::min(std::abs(river) - 24, std::abs(brook) - 13) - (1 + detail) * 6 - (1 + folds) * 8;
    float margin = 1.22f + .35f * detail;
    bed = margin + (bed - margin) * smooth(0, 113, bank) - 7 * smooth(-3, 17, -bank);
    bed = lawn + (bed - lawn) * smooth(26, 103, radius);

    // A spring north of each village is reachable even in the driest desert.
    float north = v + 42;
    float pool = .47f * u * u + north * north;
    if (pool < 576) bed += (-3.35f - bed) * (1 - smooth(7, 15, std::sqrt(pool) + detail + grain * .33f));
    return { bed, hue, radius, biome };
}

float frontierHeight(float x, float z)
{
    return std::max(0.f, frontierSite(x, z).bed);
}
bool frontierWater(Vec3 p)
{
    return frontierSite(p.x, p.z).bed < 0;
}
} // namespace snakecraft::wild
