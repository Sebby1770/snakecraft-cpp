#include "Wildheart.hpp"
#include <limits>
#include <bit>

namespace snakecraft::wild {
namespace {
float wrap(float x, float n)
{
    float result = x - n * std::floor(x / n);
    return result >= n ? 0.f : result;
}
float delta(float x, float n)
{
    return x - n * std::round(x / n);
}
int mod(int i, int n)
{
    return (i % n + n) % n;
}
unsigned scramble(unsigned a)
{
    a ^= a >> 16;
    a *= 0x7feb352du;
    a ^= a >> 15;
    a *= 0x846ca68bu;
    return a ^ (a >> 16);
}
}
Vec3 frontierWrap(Vec3 p)
{
    return { wrap(p.x, FrontierWidth), p.y, wrap(p.z, FrontierDepth) };
}
Vec3 frontierDelta(Vec3 a, Vec3 b)
{
    return { delta(b.x - a.x, FrontierWidth), 0, delta(b.z - a.z, FrontierDepth) };
}
float frontierDistance(Vec3 a, Vec3 b)
{
    return length(frontierDelta(a, b));
}
Vec3 frontierSurface(Vec3 p, float rise)
{
    p = frontierWrap(p);
    p.y = frontierHeight(p.x, p.z) + rise;
    return p;
}
int districtId(int x, int z)
{
    return mod(x, WildCols) + WildCols * mod(z, WildRows);
}
int districtAt(Vec3 p)
{
    p = frontierWrap(p);
    return districtId(int(p.x / 1000), int(p.z / 1000));
}
Vec3 districtCenter(int id)
{
    return { 500 + 1000.f * (id % WildCols), 0, 500 + 1000.f * (id / WildCols) };
}
int districtSite(int id)
{
    constexpr int layout[] = { -2, -1, 1, 2, 3, -2, 0, -2, -2 };
    return layout[(id % WildCols) % 3 + 3 * ((id / WildCols) % 3)];
}
std::string districtName(int id)
{
    static constexpr const char* first[]
        = { "Moss", "Ash", "Cinder", "Silver", "Sun", "Willow", "Briar", "Moon", "Copper", "Hollow", "Mist",
              "Sage", "Star", "Honey", "Iron", "Fern", "Frost", "Coral", "Thunder", "Rain", "Swift", "Snow",
              "River", "Amber", "Falcon", "Wren", "Lotus", "Cloud", "Fox", "Ivy", "Salt", "Red" };
    static constexpr const char* last[] = { "haven", "watch", "brook", "water", "field", "bridge", "bay",
        "fall", "gate", "stone", "post", "crest", "ford", "wall", "hollow", "stead", "spire", "bluff", "root",
        "coil", "run", "cliff", "port", "rest" };
    return std::string(first[id % WildCols / 3]) + last[id / WildCols / 3];
}
int animalFor(int b, bool predator)
{
    constexpr int prowler[] { 3, 4, 3, 4, 5, 5, 4, 3, 5, 5, 4, 3 };
    constexpr int grazer[] { 0, 1, 2, 1, 0, 2, 0, 1, 2, 0, 2, 1 };
    return predator ? prowler[b] : grazer[b];
}

// A cell's contents never depend on visit order or which pilot loaded it.
// Only depleted ids are stored. The entire frontier has 12 million cells.
std::vector<Forage> forageAround(Vec3 p, float radius)
{
    constexpr int cell = 24, cols = int(FrontierWidth) / cell, rows = int(FrontierDepth) / cell;
    int x = int(p.x / cell), z = int(p.z / cell), n = int(radius / cell) + 1;
    std::vector<Forage> items;
    for (int i = x - n; i <= x + n; ++i)
        for (int j = z - n; j <= z + n; ++j) {
            int id = mod(i, cols) + cols * mod(j, rows);
            unsigned bits = scramble(id + 815);
            Vec3 q = frontierWrap(
                { float(i * cell + 4 + int(bits & 15)), 0, float(j * cell + 4 + int((bits >> 4) & 15)) });
            if (frontierDistance(p, q) > radius || frontierDistance(q, FrontierStart) < 32
                || frontierDistance(q, districtCenter(districtAt(q))) < 17)
                continue;
            auto site = frontierSite(q.x, q.z);
            if (site.bed < 0) continue;
            q.y = site.bed;
            unsigned roll = (bits >> 8) % 100;
            int type = roll < 19 ? 0
                : roll < 32      ? 1
                : roll < 55      ? 2
                : roll < 73      ? 3
                : roll < 84      ? 4
                : roll < 93      ? 5
                                 : 6;
            if ((bits >> 18) % 5 == 0)
                type = site.biome == 1 || site.biome == 3 || site.biome == 10 ? 6
                    : site.biome == 4 || site.biome == 9                      ? 4
                                                                              : 2;
            items.push_back({ q, type, id });
        }
    constexpr int starter[] { 0, 2, 3, 2, 4, 5, 1, 6, 0, 3, 2 };
    constexpr Vec3 offsets[] = { { 0, 0, -6 }, { 0, 0, -12 }, { 0, 0, -18 }, { 0, 0, -24 }, { -9, 0, -10 },
        { 8, 0, -14 }, { 7, 0, -5 }, { -12, 0, -21 }, { 12, 0, 3 }, { -10, 0, 6 }, { 0, 0, 14 } };
    for (int i = 0; i < int(std::size(starter)); ++i) {
        auto q = FrontierStart + offsets[i];
        if (frontierDistance(q, p) <= radius)
            items.push_back({ frontierSurface(q), starter[i], cols * rows + i });
    }
    return items;
}
float Wildheart::night() const
{
    return std::clamp(.5f + 1.85f * std::cos(hour() * Pi / 12), 0.f, 1.f);
}
WeatherFront Wildheart::weather(int i) const
{
    auto p = snakes[i].p;
    int bio = frontierBiome(p);
    if (age < 85 && bio == 0) return WeatherFront::Clear;
    if (bio == 2 || bio == 10) return WeatherFront::Frost;
    if ((bio == 1 || bio == 3) && night() < .25f) return WeatherFront::Heat;
    unsigned turn = scramble(unsigned(age / 86) + districtAt(p) * 77u) % 9;
    if (turn < 2) return WeatherFront::Rain;
    if (turn == 2 || ((day() % 4) == 0 && night() > .6f)) return WeatherFront::Storm;
    return WeatherFront::Clear;
}
int Wildheart::nextBoss() const
{
    for (int k = 0; k < 4; ++k)
        if (!(sigils & (1u << k))) return k;
    return 3;
}
int Wildheart::denNear(int i, float radius) const
{
    int result = -1;
    for (int j = 0; j < int(dens.size()); ++j) {
        float d = frontierDistance(snakes[i].p, dens[j].p);
        if (d <= radius) {
            result = j;
            radius = d;
        }
    }
    return result;
}
int Wildheart::marketNear(int i) const
{
    int id = districtAt(snakes[i].p);
    return districtSite(id) == -1 && frontierDistance(snakes[i].p, districtCenter(id)) <= 24 ? id : -1;
}
int Wildheart::closestSite(int i, int type) const
{
    auto p = snakes[i].p;
    int id = districtAt(p), result = -1;
    float best = 1e8f;
    // Search rings. Beyond two districts the closest edge is farther than
    // every site in a full inner province.
    for (int ring = 0; ring <= WildCols / 2; ++ring) {
        for (int x = -ring; x <= ring; ++x)
            for (int z = -ring; z <= ring; ++z) {
                if (std::max(std::abs(x), std::abs(z)) != ring) continue;
                int j = districtId(id % WildCols + x, id / WildCols + z);
                if (districtSite(j) != type || cleared[j]) continue;
                float d = frontierDistance(p, districtCenter(j));
                if (d < best) {
                    result = j;
                    best = d;
                }
            }
        if (best < (ring + .5f) * 1000) break;
    }
    return result;
}
bool Wildheart::available(int id) const
{
    auto it = depleted.find(id);
    return it == depleted.end() || it->second <= age;
}
Waypoint Wildheart::destination(int i) const
{
    auto& s = snakes[i];
    auto p = s.p;
    auto trail = s.trail;
    if (trail == Trail::Quest) {
        if (harvested == 0)
            trail = Trail::Food;
        else if (dens.empty() && bag[2] < 4)
            trail = Trail::Wood;
        else if (dens.empty() && bag[3] < 2)
            trail = Trail::Stone;
        else if (dens.empty()) {
            if (recipe(i, WildRecipe::Fire).ready()) return { p, "B   Make a campfire" };
            int id = districtAt(p);
            auto glade = districtCenter(id);
            if (districtSite(id) != -2) glade.x += 36;
            return { glade, "Find a campsite" };
        } else if (!drinks)
            trail = Trail::Water;
        else if (!opened && !sigils)
            trail = Trail::Market;
        else
            trail = Trail::Hunt;
    }
    if (trail == Trail::Marker) {
        if (frontierDistance(s.marker, clutchAt(districtAt(s.marker))) < .5f)
            return { s.marker, std::string(CompanionNames[frontierBiome(s.marker)]) + "'s nest" };
        return { s.marker, "Waypoint" };
    }
    if (trail == Trail::Den) {
        int j = denNear(i, 150000);
        return { j < 0 ? FrontierStart : dens[j].p, j < 0 ? "Hatching grove" : "Your den" };
    }
    if (trail == Trail::Market) {
        int j = closestSite(i, -1);
        return { districtCenter(j), districtName(j) };
    }
    if (trail == Trail::Hunt) {
        int boss = nextBoss();
        int j = closestSite(i, boss);
        if (j < 0) return { FrontierStart, "Hatching grove" };
        return { districtCenter(j), BeastNames[6 + boss] };
    }
    int item = int(trail) - 1;
    Waypoint result { districtCenter(districtAt(p)) + Vec3 { 0, 0, -42 }, "Spring" };
    float best = 1e8f;
    if (trail == Trail::Water) {
        if (frontierWater(p)) return { p, "Fresh water" };
        best = frontierDistance(p, result.p);
    } else
        result = { districtCenter(districtAt(p)), TrailNames[int(trail)] };
    auto scan = [&](auto& nodes) {
        for (auto& f : nodes) {
            if (f.item != item || !available(f.id)) continue;
            float gap = frontierDistance(p, f.p);
            if (gap < best) {
                result = { f.p, StockNames[f.item] };
                best = gap;
            }
        }
    };
    scan(forage[i]);
    if (best > 120) {
        auto area = forageAround(p, 160);
        scan(area);
        if (best > 160 && trail != Trail::Water) {
            auto far = forageAround(p, 340);
            scan(far);
        }
    }
    return result;
}
void Wildheart::mark(int i, Vec3 p)
{
    if (i < 0 || i >= players || !std::isfinite(p.x) || !std::isfinite(p.z)) return;
    snakes[i].trail = Trail::Marker;
    snakes[i].marker = frontierWrap(p);
}
bool Wildheart::warp(int i, int id)
{
    if (i < 0 || i >= players || snakes[i].down || id < 0 || id >= DistrictCount || !ports[id]
        || marketNear(i) < 0 || districtAt(snakes[i].p) == id)
        return false;
    auto& s = snakes[i];
    s.p = frontierSurface(districtCenter(id) + Vec3 { 0, 0, 5 }, .55f);
    s.speed = 0;
    s.trail = Trail::Quest;
    rebuild(i);
    report(HeartCue::Camp, i, districtName(id));
    return true;
}
} // namespace snakecraft::wild
