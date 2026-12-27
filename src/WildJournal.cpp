#include "Wildheart.hpp"
#include <fstream>
#include <iomanip>
#include <locale>
#include <random>

namespace snakecraft::wild {
namespace {
bool bounded(double n, double upper)
{
    return n >= 0 && n <= upper;
}
bool point(Vec3 p)
{
    return p.x >= 0 && p.z >= 0 && p.x < FrontierWidth && p.z < FrontierDepth;
}
bool valid(const Wildheart& g)
{
    if (!bounded(g.age, 1.e9) || !bounded(g.kills, 100000000) || !bounded(g.harvested, 100000000)
        || !bounded(g.drinks, 100000000) || g.sigils > 15 || (g.breeds & ~14u) || g.players < 1
        || g.players > 1 + int(g.second) || g.dens.size() > DenLimit || g.depleted.size() > 8192
        || g.animals.size() > 64 || g.opened != int(g.ports.count()) || !g.explored.any())
        return false;
    if (g.hatched >= 4096) return false;
    for (int c : g.companion)
        if (c < -1 || c >= 12 || (c >= 0 && !(g.hatched & (1u << c)))) return false;
    for (int k : g.bag)
        if (!bounded(k, StockLimit)) return false;
    for (int k : g.gear)
        if (!bounded(k, 4)) return false;
    unsigned sigils = 0;
    for (int j = 0; j < DistrictCount; ++j) {
        int kind = districtSite(j);
        if (g.ports[j] && (!g.explored[j] || kind != -1)) return false;
        if (g.cleared[j]) {
            if (kind < 0) return false;
            sigils |= 1u << kind;
        }
    }
    if (g.sigils != sigils || ((sigils & 8) && !g.crowned())) return false;
    for (int i = 0; i <= int(g.second); ++i) {
        auto& s = g.snakes[i];
        if (!point(s.p) || !point(s.marker) || !bounded(std::abs(s.yaw), Pi * 2) || !bounded(s.form, 3)
            || (s.form && !(g.breeds & (1u << s.form))) || !bounded(s.xp, 9999999)
            || !bounded(s.fallen, 10000000) || !bounded(s.health, g.maxHP(i)) || !bounded(s.down, 10)
            || (!s.health) != (s.down > 0) || !bounded(int(s.trail), int(Trail::Marker)))
            return false;
        for (float v : { s.hunger, s.thirst, s.warmth, s.stamina, s.venom, s.grace, s.hurt, s.bite, s.spit })
            if (!bounded(v, 100)) return false;
    }
    for (auto& d : g.dens)
        if (!point(d.p) || !bounded(d.fuel, 600) || d.level < 1 || d.level > 3 || !bounded(d.crop, 1))
            return false;
    for (auto [id, until] : g.depleted)
        if (!bounded(id, 12000010) || !bounded(until, g.age + 141)) return false;
    std::bitset<DistrictCount> occupied;
    for (auto& b : g.animals) {
        if (!point(b.p) || !point(b.home) || !bounded(b.kind, 9) || !bounded(std::abs(b.yaw), 1.e7)
            || !bounded(b.life, 1000) || b.life == 0 || b.hp > b.life || !std::isfinite(b.hp))
            return false;
        if (b.boss() && (b.site < 0 || b.site >= DistrictCount || districtSite(b.site) != b.kind - 6))
            return false;
        if (!b.boss() && b.site != -1) return false;
        if (b.boss() && b.hp > 0) {
            if (occupied[b.site] || g.cleared[b.site] || (b.kind == 9 && (sigils & 7) != 7)) return false;
            occupied.set(b.site);
        }
        for (float v : { b.warning, b.rest, b.rush, b.slow })
            if (!bounded(v, 10)) return false;
    }
    return true;
}
}
bool Wildheart::save(const std::filesystem::path& dir) const
{
    if (!valid(*this)) return false;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return false;
    auto tmp = dir / ("wildheart-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(tmp);
    out.imbue(std::locale::classic());
    out << std::setprecision(17);
    out << "WILDHEART 1 " << players << ' ' << second << ' ' << started << ' ' << age << ' ' << kills << ' '
        << harvested << ' ' << drinks << ' ' << opened << ' ' << sigils << ' ' << breeds << '\n';
    out << hatched << ' ' << companion[0] << ' ' << companion[1] << '\n';
    for (int n : bag)
        out << n << ' ';
    for (int n : gear)
        out << n << ' ';
    out << '\n' << explored << '\n' << ports << '\n' << cleared << '\n';
    for (int i = 0; i <= int(second); ++i) {
        auto& s = snakes[i];
        out << s.p.x << ' ' << s.p.z << ' ' << s.yaw << ' ' << s.form << ' ' << s.xp << ' ' << s.fallen << ' '
            << s.health << ' ' << s.hunger << ' ' << s.thirst << ' ' << s.warmth << ' ' << s.stamina << ' '
            << s.venom << ' ' << s.down << ' ' << s.grace << ' ' << s.hurt << ' ' << s.bite << ' ' << s.spit
            << ' ' << int(s.trail) << ' ' << s.marker.x << ' ' << s.marker.z << '\n';
    }
    out << dens.size() << '\n';
    for (auto& d : dens)
        out << d.p.x << ' ' << d.p.z << ' ' << d.level << ' ' << d.fuel << ' ' << d.crop << '\n';
    out << depleted.size() << '\n';
    for (auto [id, until] : depleted)
        out << id << ' ' << until << '\n';
    auto alive = std::count_if(animals.begin(), animals.end(), [](auto& b) { return b.hp > 0; });
    out << alive << '\n';
    for (auto& b : animals)
        if (b.hp > 0)
            out << b.kind << ' ' << b.site << ' ' << b.p.x << ' ' << b.p.z << ' ' << b.home.x << ' '
                << b.home.z << ' ' << b.yaw << ' ' << b.hp << ' ' << b.life << ' ' << b.rest << ' '
                << b.warning << ' ' << b.rush << ' ' << b.slow << '\n';
    out << "END\n";
    out.close();
    if (out) {
        std::filesystem::rename(tmp, dir / HeartFile, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}
std::optional<Wildheart> Wildheart::load(const std::filesystem::path& dir)
{
    std::error_code error;
    if (std::filesystem::file_size(dir / HeartFile, error) > 1048576 || error) return { };
    std::ifstream in(dir / HeartFile);
    in.imbue(std::locale::classic());
    Wildheart g;
    std::string text;
    int version;
    if (!(in >> text >> version) || text != "WILDHEART" || version != 1
        || !(in >> g.players >> g.second >> g.started >> g.age >> g.kills >> g.harvested >> g.drinks
            >> g.opened >> g.sigils >> g.breeds))
        return { };
    if (!(in >> g.hatched >> g.companion[0] >> g.companion[1])) return { };
    for (int& n : g.bag)
        if (!(in >> n)) return { };
    for (int& n : g.gear)
        if (!(in >> n)) return { };
    for (auto* mask : { &g.explored, &g.ports, &g.cleared }) {
        if (!(in >> text) || text.size() != DistrictCount
            || text.find_first_not_of("01") != std::string::npos)
            return { };
        *mask = std::bitset<DistrictCount>(text);
    }
    for (int i = 0; i <= int(g.second); ++i) {
        auto& s = g.snakes[i];
        int t;
        if (!(in >> s.p.x >> s.p.z >> s.yaw >> s.form >> s.xp >> s.fallen >> s.health >> s.hunger >> s.thirst
                >> s.warmth >> s.stamina >> s.venom >> s.down >> s.grace >> s.hurt >> s.bite >> s.spit >> t
                >> s.marker.x >> s.marker.z))
            return { };
        s.trail = Trail(t);
    }
    unsigned count;
    if (!(in >> count) || count > DenLimit) return { };
    g.dens.resize(count);
    for (auto& d : g.dens)
        if (!(in >> d.p.x >> d.p.z >> d.level >> d.fuel >> d.crop)) return { };
    if (!(in >> count) || count > 8192) return { };
    for (unsigned j = 0; j < count; ++j) {
        int id;
        double time;
        if (!(in >> id >> time) || !g.depleted.emplace(id, time).second) return { };
    }
    if (!(in >> count) || count > 64) return { };
    g.animals.clear();
    g.animals.resize(count);
    for (auto& b : g.animals)
        if (!(in >> b.kind >> b.site >> b.p.x >> b.p.z >> b.home.x >> b.home.z >> b.yaw >> b.hp >> b.life
                >> b.rest >> b.warning >> b.rush >> b.slow)
            || b.hp <= 0)
            return { };
    if (!(in >> text) || text != "END" || (in >> text) || !valid(g)) return { };
    for (int i = 0; i <= int(g.second); ++i) {
        g.snakes[i].p = frontierSurface(g.snakes[i].p, .55f);
        g.rebuild(i);
    }
    for (auto& d : g.dens)
        d.p = frontierSurface(d.p);
    for (auto& b : g.animals) {
        b.p = frontierSurface(b.p);
        b.home = frontierSurface(b.home);
    }
    return g;
}
} // namespace snakecraft::wild
