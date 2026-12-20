#include "Starcoil.hpp"
#include "PlanetCode.hpp"
#include <bit>
#include <fstream>
#include <numeric>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr auto File = "starcoil.txt";
constexpr Vec3 North { 0, 1, 0 }, East { 1, 0, 0 };
constexpr float Step = .41f;

bool valid(const StarBook& b)
{
    if (b.dust < 0 || b.dust > 99999 || b.friendId < -1 || b.friendId >= PlanetCount || b.endings > 3
        || b.farEndings > 3 || b.best < 0 || b.best > 999999)
        return false;
    for (auto rank : b.level)
        if (rank < 0 || rank > 3) return false;
    for (int i = 0; i < PlanetCount; ++i) {
        if (b.rescued[i] > 7 || b.locks[i] > 3 || (b.locks[i] && b.rescued[i] != 7)) return false;
        if (b.rescued[i] && !b.open(i)) return false;
    }
    return (!b.endings || b.cleared(0) == SectorSize) && (!b.farEndings || b.cleared(1) == SectorSize)
        && (b.friendId < 0 || b.locks[b.friendId] == 3);
}
Vec3 tangent(Vec3 dir, Vec3 p)
{
    auto v = dir - p * dot(dir, p);
    if (length(v) < .0001f) v = cross(p, std::abs(p.x) > .9f ? North : East);
    return normalized(v);
}
void decay(float& value, float dt)
{
    value = std::max(0.f, value - dt);
}
}

int StarBook::cleared() const
{
    return int(std::count(locks.begin(), locks.end(), 3u));
}
int StarBook::cleared(int sector) const
{
    if (sector < 0 || sector >= PlanetCount / SectorSize) return 0;
    auto first = locks.begin() + sector * SectorSize;
    return int(std::count(first, first + SectorSize, 3u));
}
int StarBook::cubs() const
{
    int n = 0;
    for (auto bits : rescued)
        n += std::popcount(bits);
    return n;
}
bool StarBook::open(int w) const
{
    if (w < 0 || w >= PlanetCount) return false;
    int first = w - w % SectorSize;
    if (w == first) return true;
    if (w == first + SectorSize - 1)
        return std::all_of(locks.begin() + first, locks.begin() + w, [](unsigned v) { return v == 3; });
    return locks[first] == 3;
}
bool StarBook::upgrade(int i)
{
    if (i < 0 || i >= 4 || level[i] >= 3 || dust < price(i)) return false;
    dust -= price(i);
    ++level[i];
    return true;
}

bool StarBook::save(const std::filesystem::path& dir) const
{
    if (!valid(*this)) return false;
    auto tmp = dir / ("starcoil-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(tmp);
    if (!out) return false;
    out << "STARCOIL 2 " << dust << ' ' << friendId << ' ' << best << ' ' << endings << ' ' << farEndings;
    for (auto v : rescued)
        out << ' ' << v;
    for (auto v : locks)
        out << ' ' << v;
    for (auto v : level)
        out << ' ' << v;
    out << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(tmp, dir / File, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}
std::optional<StarBook> StarBook::load(const std::filesystem::path& dir)
{
    std::ifstream in(dir / File);
    StarBook b;
    std::string magic;
    int version;
    if (!(in >> magic >> version >> b.dust >> b.friendId >> b.best >> b.endings) || magic != "STARCOIL"
        || (version != 1 && version != 2))
        return { };
    // Version 1 ended with six rescue masks, six lock counts and the workshop.
    // Read only those indices and leave the second sector untouched.
    if (version == 2 && !(in >> b.farEndings)) return { };
    int n = version == 1 ? SectorSize : PlanetCount;
    for (int i = 0; i < n; ++i)
        if (!(in >> b.rescued[i])) return { };
    for (int i = 0; i < n; ++i)
        if (!(in >> b.locks[i])) return { };
    for (auto& v : b.level)
        if (!(in >> v)) return { };
    in >> std::ws;
    if (!in.eof() || !valid(b)) return { };
    return b;
}

// Keep speeds, collision radii and link spacing in metres on both sizes of globe.
Vec3 Starcoil::along(Vec3 p, Vec3 dir, float meters) const
{
    float a = meters / planetRadius(world);
    return normalized(p * std::cos(a) + dir * std::sin(a));
}
float Starcoil::gap(Vec3 p, Vec3 q) const
{
    return distance(p, q) * planetRadius(world);
}

float Starcoil::random()
{
    rng_ = rng_ * 1664525u + 1013904223u;
    return float(rng_ >> 8) / 16777216.f;
}
Vec3 Starcoil::randomPoint()
{
    float y = random() * 2 - 1, phi = 2 * Pi * random();
    return forward(phi) * std::sqrt(std::max(0.f, 1.f - y * y)) + North * y;
}
int Starcoil::count() const
{
    return std::popcount(rescued);
}
int Starcoil::maxHp() const
{
    return rally() ? 5 : 5 + book.level[0] + int(book.friendId == 0);
}
float Starcoil::pulseTime() const
{
    return rally() ? 3.6f : 4.2f - .37f * book.level[1] - (book.friendId == 4 ? .6f : 0);
}
Starcoil::Starcoil(StarBook journal, int planet, int party, OrbitMode kind, unsigned code)
    : book(journal)
    , world(std::clamp(planet, 0, PlanetCount - 1))
    , players(std::clamp(party, 1, 2))
    , mode(kind)
    , seed(code)
    , rng_(seed + world * 7183u)
{
    if (mode == OrbitMode::Story) {
        if (!book.open(world)) world -= world % SectorSize;
        if (book.locks[world] == 3)
            mode = OrbitMode::Remix;
        else {
            rescued = book.rescued[world];
            locks = int(book.locks[world]);
        }
    }
    for (int i = 0; i < 3; ++i) {
        float phi = i * 2.13f + (mode == OrbitMode::Story ? .15f * world : random() * .8f);
        float route = (i == 0 ? 9.5f : i == 1 ? 18.f : 26.f) * (planetRadius(world) / GlobeRadius);
        sites[i] = along(North, forward(phi), route);
    }
    if (rally() && players == 2) {
        // Mirror the opening gates so either pilot can reach the first loop at the same time.
        sites[0] = along(North, forward(-.91f), 12);
        sites[1] = along(North, forward(.91f), 12);
        sites[2] = along(North, forward(Pi), 19);
    }
    populate();
}

Starcoil::Starcoil(int party, const PlanetCode& course)
    : world(std::clamp(course.world, 0, PlanetCount - 1))
    , players(std::clamp(party, 1, 2))
    , mode(OrbitMode::Circuit)
    , seed(1770)
    , rng_(seed + world * 7183u)
{
    for (int j = 0; j < 3; ++j)
        sites[j] = course.site(j);
    populate();
}

void Starcoil::populate()
{
    for (int i = 0; i < players; ++i) {
        auto& s = snakes[i];
        s.p = along(North, East, players == 1 ? 0 : i ? 2.f : -2.f);
        s.hp = maxHp();
        s.focus = s.p;
        choose(i);
        s.camera = s.heading = tangent(sites[s.target], s.p);
        for (int j = 0; j < 54 + 4 * count(); ++j)
            s.body.push_back(along(s.p, -s.heading, j * Step));
        // A first star lies on each player's route, before the first loop.
        sparks.push_back({ along(s.p, s.heading, 3.1f) });
    }
    // Preserve the density of collectible stars across the extra surface area.
    float scale = planetRadius(world) / GlobeRadius;
    for (int j = 0; j < int(42 * scale * scale); ++j)
        sparks.push_back({ randomPoint() });
    spawn();
}

void Starcoil::spawn()
{
    hunters.clear();
    meteors.clear();
    wave = 0;
    waveTimer = 4;
    if (rally()) return;
    int patrols = 1 + (world % SectorSize) / 2 + int(boss());
    if (world >= 8 && !circuit()) ++patrols;
    for (int j = 0; j < patrols; ++j) {
        auto p = along(North, forward(1.64f + j * 1.83f), 13.f + 4 * j);
        hunters.push_back({ p, tangent(North, p), 3.1f + j * .9f, 0, j % players });
    }
}

Vec3 Starcoil::goal(int player) const
{
    return sites[snakes[player].target];
}
bool Starcoil::inReach(int player) const
{
    return gap(snakes[player].p, goal(player)) <= goalRadius() + 1.6f;
}
void Starcoil::choose(int player)
{
    auto& s = snakes[player];
    if (boss()) {
        s.target = std::min(locks, 2);
        return;
    }
    float best = 1000;
    for (int i = 0; i < 3; ++i) {
        if (rescued & (1u << i)) continue;
        float d = gap(s.p, sites[i]);
        if (players == 2 && (player || snakes[1].binding >= 0) && snakes[1 - player].target == i)
            d += 2.5f * planetRadius(world);
        if (d < best) {
            best = d;
            s.target = i;
        }
    }
}
void Starcoil::cycle(int player)
{
    if (state != OrbitState::Playing || player < 0 || player >= players || boss()
        || snakes[player].binding >= 0)
        return;
    auto& s = snakes[player];
    do {
        s.target = (s.target + 1) % 3;
    } while (rescued & (1u << s.target));
}
void Starcoil::award(int i, int amount)
{
    if (circuit()) return;
    if (rally())
        snakes[i].score += amount;
    else
        book.dust = std::min(99999, book.dust + amount);
}

void Starcoil::steer(int i, float dt, CoilKeys k)
{
    auto& s = snakes[i];
    for (auto ptr : { &s.hurt, &s.stun, &s.invulnerable, &s.cooldown, &s.pulse })
        decay(*ptr, dt);
    if (s.down > 0) {
        decay(s.down, dt * (gap(s.p, snakes[1 - i].p) < 4 ? 5.f : 1.f));
        if (!s.down) {
            s.hp = maxHp();
            s.invulnerable = 3;
            events.push_back(OrbitEvent::Revive);
        }
        return;
    }
    if (k.pulse && !s.cooldown) {
        if (boss() && s.binding >= 0 && s.progress >= .42f) s.tuned = true;
        s.cooldown = pulseTime();
        s.pulse = 1.f + (!rally() && book.friendId == 2 ? .55f : 0);
        events.push_back(OrbitEvent::Shield);
        for (auto& h : hunters)
            if (gap(h.p, s.p) < 9.f) h.stun = book.friendId == 8 ? 6.2f : 3.1f;
        if (rally() && players == 2 && gap(snakes[1 - i].p, s.p) < 6 && !snakes[1 - i].pulse) {
            auto& other = snakes[1 - i];
            other.stun = .56f;
            other.binding = -1;
            other.progress = 0;
            events.push_back(OrbitEvent::Repel);
        }
    }
    if (s.stun) return;
    const auto center = goal(i);
    if (k.coil && inReach(i)) {
        if (s.binding < 0) {
            s.binding = s.target;
            s.tuned = false;
            s.radial = tangent(s.p, center);
            s.progress = 0;
            events.push_back(OrbitEvent::Bind);
        }
        float rate = rally() ? .38f : .36f + .025f * book.level[2] + (book.friendId == 5 ? .06f : 0);
        // Hold at the glowing link until the player pulses to unlock it.
        float limit = boss() && !s.tuned ? .72f : 1.f;
        float d = std::min(limit - s.progress, dt * rate);
        s.progress += d;
        auto side = normalized(cross(center, s.radial));
        s.radial = normalized(s.radial * std::cos(2 * Pi * d) + side * std::sin(2 * Pi * d));
        float angle = std::acos(std::clamp(dot(s.p, center), -1.f, 1.f)) * planetRadius(world);
        angle += std::clamp(goalRadius() - angle, -dt * 13, dt * 13);
        s.p = along(center, s.radial, angle);
        s.heading = normalized(cross(center, s.radial));
        s.speed = goalRadius() * 2 * Pi * rate;
    } else {
        s.binding = -1;
        s.progress = 0;
        auto side = normalized(cross(s.heading, s.p));
        float turn = float(k.right) - float(k.left);
        float pace = (k.fast ? 11.f : 6.9f) + (!rally() ? book.level[3] * .65f : 0);
        if (k.guide && !turn) {
            auto aim = tangent(center, s.p);
            float error = std::atan2(dot(aim, side), dot(aim, s.heading));
            turn = std::clamp(error * 2.2f, -1.f, 1.f);
            pace *= std::clamp(1.45f - std::abs(error), 0.f, 1.f);
            if (gap(s.p, center) < goalRadius() + .6f) pace = 0;
        }
        if (!circuit() && !rally()) {
            if (s.powered && (world == 6 || book.friendId == 6)) pace *= 1.28f;
            if (s.pulse && (world == 9 || world == 11 || book.friendId == 9)) pace *= 1.65f;
        }
        if (circuit() && s.pulse) pace *= 1.55f;
        float grip = !rally() && world == 2 ? 4.f : 12.f;
        s.speed += ((k.brake ? 0 : pace) - s.speed) * (1 - std::exp(-dt * grip));
        float a = dt * turn * 3.35f;
        auto h = normalized(s.heading * std::cos(a) + side * std::sin(a));
        s.p = along(s.p, h, s.speed * dt);
        s.heading = tangent(h, s.p);
    }
    // Keep the horizon steady throughout a loop. Move the camera along the
    // sphere by projecting its previous direction onto the new tangent plane.
    s.camera = tangent(s.camera, s.p);
    if (s.binding < 0) {
        float error = std::atan2(dot(s.heading, cross(s.camera, s.p)), dot(s.camera, s.heading));
        float a = error * (1 - std::exp(-dt * 6));
        s.camera = normalized(s.camera * std::cos(a) + cross(s.camera, s.p) * std::sin(a));
    }
    // Ease towards the nest for a clear view of the whole loop, then pull
    // back behind the head when it leaves. Camera state never affects steering.
    float blend = 1 - std::exp(-dt * 6);
    s.framing += ((s.binding >= 0 ? 1.f : 0.f) - s.framing) * blend;
    s.focus = normalized(s.focus + ((s.binding >= 0 ? center : s.p) - s.focus) * blend);
    s.body[0] = s.p;
    for (int j = 1; j < int(s.body.size()); ++j) {
        auto prev = s.body[j - 1];
        Vec3 dir = tangent(s.body[j], prev);
        if (j <= 3) dir = tangent(dir - s.heading * (dt * (4 - j) * 1.4f), prev);
        s.body[j] = along(prev, dir, Step);
    }
    bool attract = s.pulse && !rally() && !circuit() && (world == 7 || world == 11 || book.friendId == 7);
    float reach = !rally() && book.friendId == 3 ? 3.f : 1.54f;
    for (auto& star : sparks) {
        if (star.respawn > 0) continue;
        float d = gap(s.p, star.p);
        if (d > reach) {
            if (attract && d < 9.f) star.p = along(star.p, tangent(s.p, star.p), dt * 24.f);
            continue;
        }
        star.respawn = 18;
        if (!rally() && book.friendId == 10) decay(s.cooldown, 1.f);
        if (s.powered && !rally()) s.hp = std::min(s.hp + 1, maxHp());
        s.powered = true;
        award(i, rally() ? 10 : book.friendId == 1 ? 2 : 1);
        events.push_back(OrbitEvent::Collect);
    }
    if (s.progress >= 1.f) close(i);
}

void Starcoil::close(int i)
{
    auto& s = snakes[i];
    int index = s.target;
    flash = sites[index];
    burst = 1;
    ++s.loops;
    if (rally()) {
        award(i, s.powered ? 150 : 100);
        s.powered = false;
        for (int k = 0; k < 32; ++k) {
            auto candidate = randomPoint();
            if (gap(candidate, sites[(index + 1) % 3]) > 10 && gap(candidate, sites[(index + 2) % 3]) > 10
                && gap(candidate, flash) > 11) {
                sites[index] = candidate;
                break;
            }
        }
        events.push_back(OrbitEvent::Rescue);
    } else {
        bool cut = boss();
        if (cut) {
            ++locks;
            events.push_back(OrbitEvent::Lock);
        } else {
            rescued |= 1u << index;
            events.push_back(OrbitEvent::Rescue);
        }
        if (mode == OrbitMode::Story) {
            book.rescued[world] = rescued;
            book.locks[world] = locks;
        }
        award(i, cut ? 4 : 3);
        for (int j = 0; j < players; ++j) {
            auto& mate = snakes[j];
            if (mate.down) continue;
            mate.hp = std::min(mate.hp + (book.friendId == 11 ? 2 : 1), maxHp());
            mate.invulnerable = 1.65f;
            mate.cooldown = 0;
            if (!cut)
                for (int k = 0; k < 4; ++k) {
                    auto& b = mate.body;
                    b.push_back(along(b.back(), -tangent(b[b.size() - 2], b.back()), Step));
                }
        }
        if (circuit() && rescued == 7) state = OrbitState::Cleared;
        if (boss() && !cut) {
            // The guardian arrives opposite the last nest.
            float scale = planetRadius(world) / GlobeRadius;
            sites[0] = along(flash, tangent(North, flash), 15 * scale);
            sites[1] = along(sites[0], tangent(East, sites[0]), 18 * scale);
            sites[2] = along(sites[1], tangent(-North, sites[1]), 21 * scale);
            spawn();
        }
        if (locks == 3) {
            state = OrbitState::Cleared;
            if (book.friendId < 0 && mode == OrbitMode::Story) book.friendId = world;
        }
    }
    for (int j = 0; j < players; ++j) {
        auto& other = snakes[j];
        if (other.target != index && !boss()) continue;
        other.binding = -1;
        other.progress = 0;
        choose(j);
    }
}

void Starcoil::hit(int i)
{
    auto& s = snakes[i];
    if (s.down || s.invulnerable || s.pulse) return;
    s.invulnerable = 1.7f;
    if (s.powered) {
        s.powered = false;
        events.push_back(OrbitEvent::Repel);
        return;
    }
    --s.hp;
    s.hurt = .5f;
    events.push_back(OrbitEvent::Hit);
    if (!s.hp) {
        s.down = 7;
        s.binding = -1;
        s.progress = 0;
        events.push_back(OrbitEvent::Down);
        if (players == 1 || snakes[1 - i].down) state = OrbitState::Lost;
    }
}

void Starcoil::defend(float dt)
{
    // Each sector starts with a forgiving introduction and builds to a three-shot volley.
    const int danger = world % SectorSize;
    for (auto& h : hunters) {
        decay(h.stun, dt);
        if (h.stun) continue;
        if (players == 2 && snakes[h.player].down) h.player = 1 - h.player;
        auto& s = snakes[h.player];
        float range = gap(h.p, s.p);
        auto angle = tangent(s.p, h.p);
        h.heading = angle;
        if (h.timer > 1.f) {
            float speed = range > 9.f ? 4.75f + .34f * danger : 3.8f;
            auto dir = range > 9.f ? angle : normalized(cross(h.p, angle));
            h.p = along(h.p, dir, speed * dt);
        }
        if (range > 17) continue;
        if (h.timer > 1.f && h.timer - dt <= 1.f) events.push_back(OrbitEvent::Warning);
        h.timer -= dt;
        if (h.timer <= 0) {
            meteors.push_back({ h.p, tangent(s.p, h.p), 1.88f });
            if (danger >= 3) {
                auto side = cross(h.p, angle);
                for (int sign : { -1, 1 })
                    meteors.push_back({ h.p, tangent(angle + side * (sign * .34f), h.p), 1.8f });
            }
            h.timer = 4.6f - danger * .3f;
            if (players == 2) h.player = 1 - h.player;
            events.push_back(OrbitEvent::Strike);
        }
    }
    for (auto& shot : meteors) {
        shot.p = along(shot.p, shot.heading, dt * (9.4f + danger * .45f));
        shot.heading = tangent(shot.heading, shot.p);
        shot.life -= dt;
        for (int i = 0; i < players; ++i) {
            auto& s = snakes[i];
            if (s.down || gap(s.p, shot.p) > (s.pulse ? 4.25f : 1.28f)) continue;
            shot.life = 0;
            if (s.pulse) {
                events.push_back(OrbitEvent::Repel);
                for (auto& h : hunters)
                    if (gap(h.p, s.p) < 12)
                        h.stun = std::max(h.stun, book.friendId == 8 ? 5.f : 2.5f);
            } else
                hit(i);
            break;
        }
    }
    std::erase_if(meteors, [](auto shot) { return shot.life <= 0; });
    if (!boss()) return;
    if (waveTimer > 1 && waveTimer - dt <= 1) events.push_back(OrbitEvent::Warning);
    waveTimer -= dt;
    if (waveTimer <= 0) {
        origin = sites[locks];
        wave = .01f;
        waveTimer = 5.f - .55f * locks;
        events.push_back(OrbitEvent::Strike);
    }
    if (wave > 0) {
        wave += dt * 8.f;
        for (int j = 0; j < players; ++j) {
            float arc = std::acos(std::clamp(dot(snakes[j].p, origin), -1.f, 1.f)) * planetRadius(world);
            if (std::abs(arc - wave) < .55f) hit(j);
        }
        if (wave > 24) wave = 0;
    }
}

void Starcoil::climate(float dt, const std::array<CoilKeys, 2>& keys)
{
    // Clockwork's nests ride counter-rotating gears. A pulse from either player
    // stops the mechanism for both, and a loop already underway always holds.
    bool gears = world == 8 && !snakes[0].pulse && !snakes[1].pulse;
    if ((world == 1 || world == 5 || gears) && !boss()) {
        for (int j = 0; j < 3; ++j) {
            if ((rescued & (1u << j)) || snakes[0].binding == j || snakes[1].binding == j) continue;
            auto p = sites[j];
            float speed = 1.7f + .3f * j;
            if (gears) speed = ((int(elapsed / 4.f) + j) % 2 ? -3.6f : 3.6f);
            sites[j] = along(p, tangent(cross(p, North), p), dt * speed);
        }
    }
    if (world == 3 || world == 5) {
        for (int i = 0; i < players; ++i) {
            auto& s = snakes[i];
            if (!s.down && !s.pulse && s.binding < 0) {
                s.p = along(s.p, tangent(East, s.p), dt * 1.9f * std::sin(elapsed * 1.2f));
                s.heading = tangent(s.heading, s.p);
                s.body[0] = s.p;
            }
        }
    }
    bool lightning = world == 10 || world == 11;
    if (world == 4 || world == 5 || lightning) {
        weather += dt;
        if (weather > 5 && weather - dt <= 5) events.push_back(OrbitEvent::Warning);
        if (weather >= 7) {
            weather -= 7;
            for (int i = 0; i < players; ++i)
                if (!lightning || !keys[i].brake) hit(i);
            events.push_back(OrbitEvent::Strike);
        }
    }
}

void Starcoil::tick(float dt, std::array<CoilKeys, 2> keys)
{
    elapsed += dt;
    decay(burst, dt);
    for (auto& star : sparks)
        decay(star.respawn, dt);
    for (int i = 0; i < players && state == OrbitState::Playing; ++i)
        steer(i, dt, keys[i]);
    if (state != OrbitState::Playing) return;
    if (!rally()) {
        if (!circuit()) climate(dt, keys);
        defend(dt);
    } else if (!remaining()) {
        state = OrbitState::Time;
        book.best = std::max({ book.best, snakes[0].score, snakes[1].score });
    }
}
void Starcoil::step(float seconds, std::array<CoilKeys, 2> keys)
{
    events.clear();
    if (state != OrbitState::Playing || !std::isfinite(seconds) || seconds <= 0) return;
    for (int i = 0; i < players; ++i) {
        auto k = keys[i];
        if (k.left || k.right || k.fast || k.brake || k.guide || k.coil || k.pulse) started = true;
    }
    if (!started) return;
    seconds = std::min(1.f, seconds);
    int n = int(std::ceil(seconds * 90));
    for (int j = 0; j < n && state == OrbitState::Playing; ++j) {
        tick(seconds / n, keys);
        keys[0].pulse = keys[1].pulse = false;
    }
}
} // namespace snakecraft::wild
