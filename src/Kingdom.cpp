#include "Survival.hpp"

#include <istream>
#include <ostream>

namespace snakecraft::wild {
namespace {
Vec3 flat(Vec3 p)
{
    return { p.x, 0, p.z };
}
float range(Vec3 a, Vec3 b)
{
    return length(flat(a - b));
}
float heading(Vec3 v)
{
    return std::atan2(v.x, -v.z);
}
float wrap(float a)
{
    return std::remainder(a, 2 * Pi);
}
bool openField(Vec3 p, float gap)
{
    for (const auto& town : Towns)
        if (range(p, { town.x, 0, town.z }) < TownRadius + gap) return false;
    return true;
}
bool spawnPoint(const Survival& g, Vec3 p, bool king)
{
    if (length(p) > Radius - 2 || !openField(p, 2) || range(g.head(), p) < 12) return false;
    if (!king && std::abs(p.x) < 9 && p.z > -11 && p.z < 20) return false;
    for (auto pos : g.body)
        if (range(pos, p) < 3) return false;
    for (auto pos : g.stars)
        if (range(pos, p) < 3) return false;
    for (auto& n : g.nodes)
        if (range(n.pos, p) < n.radius + (king ? 1.7f : 1.f)) return false;
    for (auto& foe : g.realm.enemies)
        if (range(foe.pos, p) < 4) return false;
    for (auto& wolf : g.wolves)
        if (range(wolf.pos, p) < 3) return false;
    for (auto& fire : g.fires)
        if (range(fire.pos, p) < FireRadius + 1) return false;
    return true;
}
bool spawnEnemy(Survival& g, EnemyKind kind)
{
    const bool king = kind == EnemyKind::King;
    for (int i = 0; i < (king ? 900 : 240); ++i) {
        // Search outwards from the southern arena for the king. Other
        // creatures use the rest of the island, including the outer beach.
        float angle = 2.399963f * i;
        Vec3 p = king ? Vec3 { 0, 0, 28 } + forward(angle) * (1.25f * std::sqrt(float(i)))
                      : forward(angle + float(g.seed % 360) * Pi / 180.f + float(g.realm.enemies.size()))
                * (13.f + float(i * 11 % 23));
        if (!spawnPoint(g, p, king)) continue;
        Enemy e;
        e.kind = kind;
        e.hp = enemyHealth(kind);
        e.pos = { p.x, ground(p.x, p.z), p.z };
        e.yaw = heading(-p);
        g.realm.enemies.push_back(e);
        return true;
    }
    return false;
}
} // namespace

void Survival::populate()
{
    for (auto kind : { EnemyKind::Beetle, EnemyKind::Viper }) {
        int count = std::count_if(
            realm.enemies.begin(), realm.enemies.end(), [&](auto& e) { return e.kind == kind; });
        int target = (kind == EnemyKind::Beetle ? 5 : 3) + std::min(day() - 1, 2);
        for (; count < target; ++count) {
            if (!spawnEnemy(*this, kind)) break;
        }
    }
}

void Survival::castPulse()
{
    if (realm.cooldown > 0) return;
    realm.cooldown = realm.recharge();
    realm.wave = .45f;
    realm.origin = head();
    events.push_back(Event::Pulse);
    int defeated = 0;
    bool crown = false;
    for (auto& e : realm.enemies) {
        if (range(e.pos, head()) > realm.reach()) continue;
        e.hp -= realm.power();
        e.stun = realm.form == Form::Glacier ? 1.45f : .55f;
        e.windup = e.charge = 0;
        if (e.hp > 0) continue;
        ++defeated;
        if (e.kind == EnemyKind::King) crown = true;
    }
    std::erase_if(realm.enemies, [](const Enemy& e) { return e.hp <= 0; });
    defeated += std::erase_if(wolves, [&](const Wolf& w) { return range(w.pos, head()) <= realm.reach(); });
    if (!defeated) return;
    realm.victories += defeated;
    realm.coins += 6 * defeated;
    realm.xp += 18 * defeated;
    score += 60 * defeated;
    if (crown) {
        realm.kingDefeated = true;
        realm.coins += 20;
        realm.xp += 60;
        score += 500;
        announce(Event::Defeat, "King Cobra defeated!  +20 bonus coins");
    } else
        announce(Event::Defeat, defeated > 1 ? "Combo!  +6 coins each" : "Victory!  +6 coins");
}

void Survival::updateRealm(float dt, bool pulse)
{
    realm.cooldown = std::max(0.f, realm.cooldown - dt);
    realm.wave = std::max(0.f, realm.wave - dt);
    if (pulse) castPulse();
    const int town = townAt(head());
    if (town >= 0 && !(realm.visited & (1u << town))) {
        realm.visited |= 1u << town;
        realm.coins += 4;
        realm.xp += 15;
        announce(Event::Visit, Towns[town].name);
        message += "    +4 coins   +15 XP";
        if (realm.visited == 7 && spawnEnemy(*this, EnemyKind::King))
            announce(Event::Boss, "King Cobra awaits on the southern shore!");
    }
    // A resting player in the opening meadow can learn the controls before
    // venturing out. Fire and town boundaries also stop active charges.
    const Vec3 target = flat(head());
    const bool resting = speed < .1f && std::abs(target.x) < 5 && target.z > -6 && target.z < 17;
    const bool safe = town >= 0 || protectedByFire();
    for (auto& e : realm.enemies) {
        e.stun = std::max(0.f, e.stun - dt);
        e.cooldown = std::max(0.f, e.cooldown - dt);
        if (e.stun > 0) continue;
        const bool king = e.kind == EnemyKind::King;
        const bool viper = e.kind == EnemyKind::Viper;
        Vec3 p = flat(e.pos);
        const float dist = length(target - p);
        const bool hunting = !safe
            && dist < (king    ? 19.f
                       : viper ? 12.f
                               : 9.f)
            && (!resting || dist < 5 || e.charge > 0 || e.windup > 0);
        float pace = king ? 1.35f : 1.05f;
        if (!hunting) {
            e.charge = e.windup = 0;
            // Circle in the field until a player enters pursuit range.
            e.yaw = wrap(e.yaw + dt * (king ? .9f : .48f));
        } else if (e.windup > 0) {
            e.windup = std::max(0.f, e.windup - dt);
            if (e.windup == 0) e.charge = king ? .85f : .63f;
            continue;
        } else if (e.charge > 0) {
            pace = king ? 15.f : 11.f;
            e.charge = std::max(0.f, e.charge - dt);
            if (e.charge == 0) e.cooldown = 2.2f;
        } else {
            Vec3 aim = target - p;
            if (viper) aim += forward(yaw) * std::min(dist * .32f, speed * .5f);
            e.yaw = heading(aim);
            if (!viper && e.cooldown <= 0 && dist < (king ? 12 : 7)) {
                e.windup = king ? 1.12f : .82f;
                events.push_back(Event::Warning);
                continue;
            }
            // Pull back between lunges so the next aiming line is visible.
            pace = viper ? 5.1f : dist < 5.f ? -3.8f : dist < 5.4f ? 0.f : king ? 3.6f : 2.4f;
        }
        Vec3 dir = forward(e.yaw);
        p += dir * (pace * dt);
        // Slide around trunks and along protected boundaries. Enemies
        // never teleport through town or silently charge through a fire.
        auto repel = [&](Vec3 center, float radius) {
            Vec3 delta = p - flat(center);
            if (dot(delta, delta) >= radius * radius) return;
            Vec3 out = length(delta) > .001f ? normalized(delta) : -dir;
            Vec3 tangent { -out.z, 0, out.x };
            if (dot(tangent, dir) < 0) tangent = -tangent;
            p = flat(center) + out * radius + tangent * (dt * std::abs(pace) * .65f);
            if (!hunting) e.yaw = heading(out);
        };
        for (const auto& n : nodes)
            if (n.kind != Kind::Apple && n.kind != Kind::Golden)
                repel(n.pos, n.radius + (king ? .85f : .46f));
        for (const auto& other : realm.enemies)
            if (&other != &e) repel(other.pos, king || other.kind == EnemyKind::King ? 1.65f : 1.f);
        if (!hunting && !king) repel({ 0, 0, std::clamp(p.z, -4.f, 12.f) }, 8);
        for (const auto& f : fires)
            repel(f.pos, FireRadius + .5f);
        for (const auto& city : Towns)
            repel({ city.x, 0, city.z }, TownRadius + .8f);
        if (length(p) > Radius - 1) {
            p = normalized(p) * (Radius - 1);
            e.yaw = heading(-p);
        }
        e.pos = { p.x, ground(p.x, p.z), p.z };
        if (hunting && (viper || e.charge > 0) && range(p, target) < (king ? 1.9f : 1.27f)) {
            e.charge = 0;
            e.cooldown = 2.2f;
            e.stun = 1.f;
            if (lift_ < (king ? 1.6f : 1.f))
                damage(king     ? 28
                        : viper ? 14
                                : 17,
                    king        ? "King Cobra! Dodge the charge"
                        : viper ? "Viper! Pulse with K"
                                : "Thorn beetle! Jump or pulse");
        }
    }
}

void Survival::writeRealm(std::ostream& out) const
{
    const auto& r = realm;
    out << r.coins << ' ' << r.xp << ' ' << r.victories << ' ' << r.visited << ' ' << r.quests << '\n';
    for (auto level : r.ranks)
        out << level << ' ';
    out << int(r.form) << ' ' << r.ascended << ' ' << r.kingDefeated << '\n'
        << r.cooldown << ' ' << r.wave << ' ' << r.origin.x << ' ' << r.origin.y << ' ' << r.origin.z << '\n'
        << r.enemies.size() << '\n';
    for (auto& e : r.enemies)
        out << int(e.kind) << ' ' << e.pos.x << ' ' << e.pos.z << ' ' << e.yaw << ' ' << e.stun << ' '
            << e.windup << ' ' << e.charge << ' ' << e.cooldown << ' ' << e.hp << '\n';
}

bool Survival::readRealm(std::istream& in)
{
    auto& r = realm;
    auto valid = [](double x, double limit) { return x >= 0 && x <= limit; };
    if (!(in >> r.coins >> r.xp >> r.victories >> r.visited >> r.quests) || !valid(r.coins, 100000000)
        || !valid(r.xp, 100000000) || !valid(r.victories, 10000000) || r.visited > 7
        || (r.quests & ~r.visited))
        return false;
    for (int& level : r.ranks)
        if (!(in >> level) || !valid(level, MaxRank)) return false;
    int form, count;
    if (!(in >> form >> r.ascended >> r.kingDefeated >> r.cooldown >> r.wave >> r.origin.x >> r.origin.y
            >> r.origin.z >> count)
        || !valid(form, int(Form::Tempest)) || !valid(r.cooldown, 2.1f) || !valid(r.wave, .45f)
        || !valid(length(flat(r.origin)), Radius) || !valid(std::abs(r.origin.y), 8) || !valid(count, 13)
        || (r.ascended && (!form || r.visited != 7 || r.xp < AscendXP)) || (r.kingDefeated && r.visited != 7))
        return false;
    r.form = Form(form);
    r.enemies.resize(count);
    int kings = 0;
    for (auto& e : r.enemies) {
        int kind;
        if (!(in >> kind >> e.pos.x >> e.pos.z >> e.yaw >> e.stun >> e.windup >> e.charge >> e.cooldown
                >> e.hp)
            || !valid(kind, int(EnemyKind::King)) || !valid(length(flat(e.pos)), Radius)
            || !valid(std::abs(e.yaw), Pi) || !valid(e.stun, 2) || !valid(e.windup, 1.2f)
            || !valid(e.charge, 1) || !valid(e.cooldown, 3) || (e.windup > 0 && e.charge > 0) || e.hp <= 0
            || e.hp > enemyHealth(EnemyKind(kind)))
            return false;
        e.kind = EnemyKind(kind);
        e.pos.y = ground(e.pos.x, e.pos.z);
        if (e.kind == EnemyKind::King) ++kings;
    }
    return kings == int(r.visited == 7 && !r.kingDefeated);
}

void Survival::migrateRealm()
{
    realm = Realm { };
    // Preserve saved collectibles, inventory and progress. Only displaced
    // scenery and fruit are replanted outside the new village boundaries.
    std::vector<Kind> displaced;
    std::erase_if(nodes, [&](const Node& n) {
        if (openField(n.pos, n.radius + 1)) return false;
        displaced.push_back(n.kind);
        return true;
    });
    if (std::any_of(stars.begin(), stars.end(), [](Vec3 p) { return !openField(p, 2); })) placeStars();
    for (auto kind : displaced)
        spawn(kind);
    // Older runs count total fruit only, so credit the regular apple rate.
    realm.coins = 2 * eaten + 4 * starCount() + 8 * (day() - 1);
    realm.xp = 6 * eaten + 12 * starCount() + 20 * (day() - 1);
    populate();
}
} // namespace snakecraft::wild
