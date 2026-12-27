#include "Wildheart.hpp"

namespace snakecraft::wild {
namespace {
constexpr float sizes[] { 1.45f, 2.8f, 2.7f, 3.2f, 3.5f, 2.7f, 10.f, 8.f, 8.4f, 8.5f };
constexpr float hp[] { 13, 29, 23, 41, 54, 45, 155, 210, 245, 360 };
constexpr float jaws[] { 0, 0, 0, 13, 17, 15, 23, 25, 21, 32 };
float yawOf(Vec3 delta)
{
    return std::atan2(delta.x, -delta.z);
}
void fade(float& value, float dt)
{
    value = std::max(0.f, value - dt);
}
}
float Beast::size() const
{
    return sizes[kind];
}
void Wildheart::populate()
{
    std::erase_if(animals, [&](const Beast& b) {
        if (b.hp <= 0) return true;
        for (int i = 0; i < players; ++i)
            if (frontierDistance(b.p, snakes[i].p) < 138) return false;
        return true;
    });
    auto spawn = [&](int kind, Vec3 pos, float yaw, int site = -1) {
        Beast b;
        b.home = b.p = frontierSurface(pos);
        b.kind = kind;
        b.site = site;
        b.yaw = yaw;
        b.hp = b.life = hp[kind] * (b.boss() && players == 2 ? 1.38f : 1);
        b.rest = .7f;
        animals.push_back(b);
    };
    for (int i = 0; i < players; ++i) {
        auto& s = snakes[i];
        auto p = s.p;
        int area = districtAt(p), shrine = districtSite(area);
        bool boss = false;
        int prey = 0, threats = 0;
        for (auto& b : animals) {
            if (b.site == area) boss = true;
            if (frontierDistance(b.p, p) < 90) (b.hunter() ? threats : prey)++;
        }
        if (shrine >= 0 && !boss && !cleared[area] && frontierDistance(p, districtCenter(area)) < 68
            && (shrine < 3 || (sigils & 7) == 7)) {
            spawn(shrine + 6, districtCenter(area) + Vec3 { 0, 0, -10 }, Pi, area);
            report(HeartCue::Boss, i, std::string(BeastNames[6 + shrine]) + " awakens");
        }
        if (!age && i == 0) {
            spawn(0, p + Vec3 { -4, 0, -13 }, 2.22f);
            spawn(2, p + Vec3 { 7, 0, -21 }, -1.44f);
            spawn(1, p + Vec3 { -14, 0, -26 }, .32f);
            prey += 3;
        }
        int biome = frontierBiome(p);
        int limit = night() > .45f ? 4 : 2;
        for (int j = 0; j < 14 && animals.size() < 52 && (prey < 5 || threats < limit); ++j) {
            float angle = j * 2.39996f + age * .81f + i;
            auto q = frontierSurface(p + forward(angle) * (46 + 3.f * j));
            if (frontierWater(q)) continue;
            bool danger = prey >= 5;
            if (danger && (age < 22 || frontierDistance(q, FrontierStart) < 32)) continue;
            bool close = false;
            for (int k = 0; k < players; ++k)
                if (frontierDistance(q, snakes[k].p) < 38) close = true;
            for (auto& b : animals)
                if (frontierDistance(q, b.p) < 10) close = true;
            if (close) continue;
            int type = j % 3 ? animalFor(biome, danger) : ((j + int(age / 10)) % 3) + (danger ? 3 : 0);
            spawn(type, q, angle + Pi);
            if (danger)
                ++threats;
            else
                ++prey;
        }
    }
}
void Wildheart::hit(int i, Beast& b, float damage)
{
    auto& s = snakes[i];
    if (b.hp <= 0) return;
    b.flash = .22f;
    if (s.form == 1) damage *= 1.35f;
    if (s.form == 2) b.slow = 1.6f;
    b.hp -= damage;
    if (b.hp > 0) return;
    ++kills;
    if (b.boss()) {
        cleared.set(b.site);
        bool first = !crowned();
        sigils |= 1u << (b.kind - 6);
        add(6, 5);
        add(8, 6);
        gain(i, 85);
        for (int j = 0; j < players; ++j)
            if (!snakes[j].down) snakes[j].health = float(maxHP(j));
        if (first && crowned())
            report(HeartCue::Victory, i, "Crown of the wild");
        else
            report(HeartCue::Kill, i, std::string(BeastNames[b.kind]) + " defeated   +6 scales");
    } else {
        add(7, b.hunter() ? 2 : 1);
        if (b.hunter()) add(8, 1);
        gain(i, b.hunter() ? 15 : 7);
        report(HeartCue::Kill, i, b.hunter() ? "+2 meat   +1 scale" : "+1 meat");
    }
}
void Wildheart::attack(int i, const WildKeys& k)
{
    auto& s = snakes[i];
    if (s.down) return;
    if (k.bite && !s.bite) {
        s.bite = .52f;
        report(HeartCue::Strike, i);
        for (auto& b : animals) {
            auto v = frontierDelta(s.p, b.p);
            if (length(v) < 4.8f + b.size() * .4f
                && (length(v) < 3 || dot(forward(s.yaw), v) > length(v) * .15f))
                hit(i, b, 16.f + s.level() + gear[0] * 5);
        }
    }
    if (k.spit && !s.spit && s.venom >= 20) {
        s.venom -= 20;
        s.spit = .54f;
        float angle = s.yaw, best = 46;
        for (auto& b : animals) {
            auto v = frontierDelta(s.p, b.p);
            if (b.hp > 0 && length(v) < best && dot(v, forward(s.yaw)) > .8f * length(v)) {
                angle = yawOf(v);
                best = length(v);
            }
        }
        int n = s.form == 3 ? 1 : 0;
        for (int j = -n; j <= n; ++j)
            shots.push_back({ s.p, angle + .18f * j, .85f, i });
        report(HeartCue::Venom, i);
    }
    if (s.coiled && !s.squeeze) {
        for (auto& b : animals) {
            if (b.hp > 0 && frontierDistance(s.p, b.p) < 4 + b.size() * .4f) {
                hit(i, b, 10 + s.level() * .8f);
                b.slow = .9f;
            }
        }
        s.squeeze = .7f;
        report(HeartCue::Coil, i);
    }
}
void Wildheart::wildlife(float dt)
{
    for (auto& shot : shots) {
        shot.p = frontierSurface(shot.p + forward(shot.yaw) * 60 * dt, 1.1f);
        shot.time -= dt;
        for (auto& b : animals)
            if (b.hp > 0 && frontierDistance(shot.p, b.p) < 1.45f + b.size() * .29f) {
                hit(shot.owner, b, (aided(shot.owner, 3) ? 32 : 21) + snakes[shot.owner].level());
                b.slow = std::max(.65f, b.slow);
                shot.time = 0;
                break;
            }
    }
    std::erase_if(shots, [](auto& s) { return s.time <= 0; });
    for (auto& b : animals) {
        if (b.hp <= 0) continue;
        fade(b.flash, dt);
        fade(b.slow, dt);
        fade(b.rest, dt);
        bool angry = b.boss() && b.hp < b.life * .5f;
        auto sheltered = [&](int i) {
            if (b.boss() || !b.hunter()) return false;
            int den = denNear(i, 16);
            return marketNear(i) >= 0 || (den >= 0 && dens[den].fuel > 0);
        };
        int nearest = -1;
        float gap = b.boss() ? 85 : b.hunter() ? 33 + night() * 39 : 11;
        for (int i = 0; i < players; ++i) {
            const auto& s = snakes[i];
            if (s.down || s.grace) continue;
            if (sheltered(i)) continue;
            float d = frontierDistance(b.p, s.p);
            if (d < gap) {
                gap = d;
                nearest = i;
            }
        }
        float speed = 0;
        if (b.warning > 0) {
            fade(b.warning, dt);
            if (!b.warning) b.rush = b.boss() ? .61f : .5f;
        } else if (b.rush > 0) {
            speed = b.boss() ? 30 : 24;
            fade(b.rush, dt);
            for (int i = 0; i < players; ++i) {
                if (frontierDistance(b.p, snakes[i].p) > 1.5f + b.size() * .44f) continue;
                if (snakes[i].down || snakes[i].grace || sheltered(i)) continue;
                wound(i, jaws[b.kind]);
                if (snakes[i].coiled) hit(i, b, 12 + gear[0] * 4);
                b.rush = 0;
                break;
            }
            if (!b.rush) b.rest = angry ? .48f : 1.24f;
        } else {
            auto dest = b.home + forward(age * .19f + b.home.x) * 10;
            if (nearest >= 0) {
                auto v = frontierDelta(b.p, snakes[nearest].p);
                if (!b.hunter()) {
                    dest = b.p - v;
                    speed = b.kind == 2 ? 11 : 7;
                } else {
                    dest = b.p + v;
                    speed = (b.boss() ? 9.5f : 7.f) + (angry ? 3 : 0);
                    if (gap < (b.boss() ? 16 : 11) && !b.rest) {
                        b.warning = angry ? .5f : .81f;
                        b.target = nearest;
                        b.yaw = yawOf(v);
                        speed = 0;
                        report(HeartCue::Attack, nearest);
                    } else if (gap < b.size() * .46f + 2)
                        speed = 0;
                }
            } else
                speed = 2.1f;
            auto v = frontierDelta(b.p, dest);
            if (!b.warning && length(v) > .5f)
                b.yaw += std::clamp(std::remainder(yawOf(v) - b.yaw, 2 * Pi), -dt * 4, dt * 4);
        }
        if (b.slow > 0) speed *= .38f;
        b.p = frontierSurface(b.p + forward(b.yaw) * speed * dt);
    }
}
} // namespace snakecraft::wild
