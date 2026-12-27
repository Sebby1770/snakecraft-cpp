#include "Island.hpp"
#include "Wildheart.hpp"
#include "FrontierScape.hpp"
#include "Bestiary.hpp"
#include "WildCamp.hpp"
#include "DragonSkies.hpp"
#include "Evolution.hpp"
#include "WildSkies.hpp"

namespace snakecraft::wild {
namespace {
Vec3 nearHeart(Vec3 at, Vec3 p)
{
    auto v = frontierDelta(p, at);
    return { p.x + v.x, at.y, p.z + v.z };
}
void circleOnLand(Raster& r, Vec3 p, float radius, Color c, float phase = 0)
{
    for (int k = 0; k < 28; ++k) {
        auto pt = [&](float a) {
            auto q = p + right(a * Pi / 14 + phase) * radius;
            q.y = frontierHeight(q.x, q.z) + .22f;
            return q;
        };
        r.pole(pt(k), pt(k + .8f), .054f, .042f, c, 4, .92f);
    }
}
void glowPath(Raster& r, Vec3 p, Vec3 target, float time)
{
    Vec3 path = frontierDelta(p, target);
    float d = length(path);
    auto dir = normalized(path);
    if (d < 1.5f) return;
    for (int i = 0; i < 13; ++i) {
        float u = 3 + i * 3.f + std::fmod(time * 4, 3.f);
        if (u > d - .75f) break;
        auto at = p + dir * u;
        at.y = frontierHeight(at.x, at.z) + .44f + .16f * std::sin(u + time * 3);
        r.sparkle(at, Gold, .36f, 191, true);
        if (i < 6) r.orb(at, { .072f, .13f, .072f }, Ivory, 5, 3, 1);
    }
    if (d < 105) {
        auto q = p + path;
        q.y = frontierHeight(q.x, q.z) + 3.5f + .3f * std::sin(time * 2);
        float size = .46f + d * .014f;
        for (int u : { 1, -1 })
            r.pole(q, q + (r.side * float(u) + Up) * size, .13f, .15f, Gold, 6, 1);
        r.sparkle(q, Gold, size * 1.4f, 193);
    }
}
void threat(Raster& r, const Beast& b, Vec3 q, float t)
{
    auto left = right(b.yaw);
    if (b.warning > 0) {
        auto dir = forward(b.yaw);
        float length = b.boss() ? 18 : 12;
        for (int sign : { -1, 1 }) {
            auto start = q + left * (sign * b.size() * .35f);
            for (int k = 0; k < 8; ++k) {
                auto a = start + dir * (length * k / 8);
                auto z = a + dir * (length * .1f);
                a.y = frontierHeight(a.x, a.z) + .24f;
                z.y = frontierHeight(z.x, z.z) + .24f;
                r.pole(a, z, .095f, .065f, 0xff4e36, 4, 1);
            }
        }
    }
    if (b.hp < b.life || b.warning > 0) {
        float h = b.kind == 6 ? .4f : b.kind == 8 ? .9f : 1.16f;
        auto a = q + Up * (b.size() * h + .6f);
        float w = b.boss() ? 2.5f : 1.23f;
        r.pole(a - r.side * w, a + r.side * w, .095f, .095f, Ink, 5, .34f);
        auto c = a - r.aim * .09f;
        r.pole(c - r.side * w, c + r.side * w * (2 * b.hp / b.life - 1), .075f, .075f,
            b.boss() ? Gold : Coral, 6, 1);
        if (b.warning > 0) r.sparkle(a + Up * .55f, 0xff4732, .72f + .13f * std::sin(12 * t), 215, true);
    }
}
}
void Island::heartCover(float t, std::size_t outfit)
{
    time_ = t;
    form_ = Form::Hatchling;
    ascended_ = false;
    preview_ = true;
    suit_ = Outfits.at(outfit);
    Vec3 p = frontierSurface(FrontierStart);
    auto eye = p + Vec3 { .45f * std::sin(t * .21f), 3.05f, 9.3f };
    auto look = p + Vec3 { 0, 2.32f, -4 };
    r.beginRange(eye, look, 48, .22f, .94f, t);
    wildSkies(r, eye, t, .22f, .94f, t != 0);
    drawFrontierLand(r, p, t);
    drawDen(r, p + Vec3 { -1.6f, 0, -3.5f }, 2, t, .92f);
    drawBeast(r, p + Vec3 { 10.4f, 0, -11.5f }, -2.66f, 8.7f, 9, t, .1f, 0);

    drawForage(r, p + Vec3 { 4, 0, 4 }, 0, t);

    auto nose = eye + r.aim * 4.98f + r.side * (1.07f + .08f * std::sin(t * 1.5f))
        - r.up * (.52f + .062f * std::sin(t * 1.7f));
    std::vector<Vec3> body;
    for (int j = 0; j < 66; ++j) {
        float u = .178f * j;
        auto q = nose
            + Vec3 { .8f * std::sin(u * .91f) + u * .36f, -.46f * u + .05f * std::sin(2 * u + t), -.85f * u };
        q.y = std::max(q.y, p.y + .48f);
        body.push_back(q);
    }
    snake(body, -2.56f + .1f * std::sin(t), false, false);
    for (int i = 0; i < 75; ++i) {
        auto at = p
            + Vec3 { 7 * std::sin(i * 12.14f + t * .09f), 1.2f + std::fmod(float(i * 13) + t * .38f, 6.5f),
                  6 - std::fmod(i * 4.49f, 19.f) };
        r.sparkle(at, i % 2 ? Gold : Lime, .074f + .044f * std::sin(t + i), 173, i % 5 == 1);
    }
    r.finish();
}
void Island::heartScene(const Wildheart& game, int i, float t, float zoom, std::size_t outfit, bool motion)
{
    time_ = t;
    preview_ = false;
    auto& self = game.snakes[i];
    auto p = self.p;
    auto f = forward(self.yaw);
    float night = game.night(),
          sunset
        = clamp01(1 - std::abs(game.hour() - 18) / 2.3f) + clamp01(1 - std::abs(game.hour() - 6) / 2.f);
    float lift = game.denNear(i, 16) >= 0 || game.marketNear(i) >= 0 ? 3.f : 0.f;
    auto eye = p - f * (10.f * zoom) + Up * (5.6f * zoom + lift);
    for (int k = 1; k <= 10; ++k) {
        auto at = p + (eye - p) * (k * .1f);
        eye.y += std::max(0.f, (frontierHeight(at.x, at.z) + .28f + k * .15f - at.y) * 10 / k);
    }
    auto look = p + f * 4.9f;
    look.y += .33f;
    r.beginRange(eye, look, (game.players == 2 ? 68.f : 59.f) + self.speed * .13f, night, sunset, t,
        game.players == 2);
    wildSkies(r, p, t, night, sunset, motion);
    auto weather = game.weather(i);
    if (weather == WeatherFront::Frost || weather == WeatherFront::Rain || weather == WeatherFront::Storm)
        dragonSkies(r, p, t, weather == WeatherFront::Frost ? 1 : 2,
            weather == WeatherFront::Rain ? .35f : .85f, motion);
    drawFrontierLand(r, p, t);
    int id = districtAt(p);
    auto center = nearHeart(frontierSurface(districtCenter(id)), p);
    if (length(p - center) < 339) {
        int type = districtSite(id);
        if (type == -1)
            drawOutpost(r, center, frontierBiome(p), t);
        else if (type >= 0)
            drawAltar(r, center, type, t, game.cleared[id]);
    }
    auto nest = nearHeart(frontierSurface(clutchAt(id)), p);
    int bio = frontierBiome(districtCenter(id));
    if (length(nest - p) < 160 && r.visible(nest, 5)) drawClutch(r, nest, bio, t, game.hatched & (1u << bio));
    for (auto& den : game.dens) {
        auto at = nearHeart(den.p, p);
        if (length(at - p) > 290 || !r.visible(at, 13)) continue;
        drawDen(r, at, den.level, t, den.fuel / 600.f);
        if (den.crop > 0) r.sparkle(at + Up * 5, Lime, 2, 198, true);
    }
    for (auto& item : forageAround(p, 165)) {
        if (!game.available(item.id)) continue;
        auto at = nearHeart(item.p, p);
        if (r.visible(at, 2.6f)) drawForage(r, at, item.item, t);
    }
    glowPath(r, p, game.destination(i).p, t);
    for (auto& b : game.animals) {
        auto at = nearHeart(b.p, p);
        if (b.hp <= 0 || !r.visible(at, b.size() * 1.25f)) continue;
        drawBeast(
            r, at, b.yaw, b.size(), b.kind, t, b.warning > 0 ? 1 - b.warning : .0f, clamp01(b.flash * 5));
        threat(r, b, at, t);
    }
    for (auto& shot : game.shots) {
        auto at = nearHeart(shot.p, p);
        auto tint = game.snakes[shot.owner].form == 1 ? 0xff7a33
            : game.snakes[shot.owner].form == 2       ? Aqua
                                                      : Lime;
        auto end = at - forward(shot.yaw) * 2.5f;
        r.pole(at, end, .24f, .02f, tint, 7, .9f);
        r.orb(at, { .32f, .32f, .32f }, Ivory, 8, 5, 1);
        r.sparkle(at, tint, .9f, 219, true);
    }
    for (int j = 0; j < game.players; ++j) {
        auto& s = game.snakes[j];
        auto at = nearHeart(s.p, p);
        if (length(at - p) > 146) continue;
        form_ = Form(s.form);
        ascended_ = game.crowned();
        suit_ = Outfits.at(j ? (outfit == 2 ? 1 : 2) : outfit);
        applyForm(suit_, form_, ascended_);
        auto path = s.body;
        for (int n = 0; n < int(path.size()); ++n) {
            auto& q = path[n];
            q += at - s.p;
            if (s.coiled) {
                float a = s.yaw + n * .27f + t * .64f;
                float rad = std::min(2.55f, .17f * n);
                q = at + right(a) * rad + Up * std::max(0.f, 1.25f - n * .088f);
                q.y = std::max(q.y, frontierHeight(q.x, q.z) + .44f);
            } else {
                float wave = .46f * std::sin(n * .44f + t * (1.7f + s.speed * .43f)) * clamp01(n * .18f);
                q += right(s.yaw) * wave;
                if (s.bite > .21f && n < 5)
                    q += forward(s.yaw) * ((1 - n / 5.f) * 1.45f * std::sin((.52f - s.bite) * Pi / .31f));
            }
            if (n % 2 == 0) {
                auto g = q;
                g.y = frontierHeight(g.x, g.z) + .06f;
                r.disc(g, .55f, .56f, Ink, n ? 74 : 135);
            }
        }
        if (s.coiled) circleOnLand(r, at, 3.2f, j ? 0xff8ed2 : Aqua, t);
        if (s.bite > .21f) {
            auto head = at + forward(s.yaw) * 2.9f;
            for (int k = -4; k <= 4; ++k) {
                auto a = head + forward(s.yaw + k * .21f) * 1.25f + Up * .38f;
                r.sparkle(a, Gold, .25f, 167);
            }
        }
        if (s.down) r.sparkle(at + Up * 2.8f, Coral, 1.7f, 231, true);
        if (game.companion[j] >= 0) {
            auto q = at + right(s.yaw) * (j ? -2.f : 2.f) - forward(s.yaw) * 1.24f;
            q.y = std::max(q.y, frontierHeight(q.x, q.z)) + .91f + .19f * std::sin(3 * t);
            drawHatchling(r, q, s.yaw, game.companion[j], t);
        }
        snake(path, s.yaw, s.coiled || s.grace > 0, s.hurt > .61f || s.down > 0);
    }
    r.finish(game.players == 1 ? 0 : i + 1);
}
} // namespace snakecraft::wild
