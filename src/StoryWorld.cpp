#include "Island.hpp"
#include "Settlements.hpp"
#include "Skywhale.hpp"
#include "Whalesong.hpp"

namespace snakecraft::wild {
namespace {

void lantern(Raster& r, Vec3 p, float size, float time)
{
    if (!r.visible(p, size)) return;
    auto top = p + Up * (size * .58f), bottom = p - Up * (size * .58f);
    bool near = distance(r.eye, p) < size * 19;
    int n = near ? 10 : 6;
    r.orb(p, { size * .47f, size * .62f, size * .47f }, 0xff8434, n, 6, .82f);
    r.pole(p - Up * (size * .19f), p + Up * (size * .19f), size * .476f, size * .476f, 0xffea86, n, .99f);
    for (int side : { -1, 1 }) {
        Vec3 end = side == 1 ? top : bottom;
        r.pole(end - Up * (.068f * size), end + Up * (.068f * size), .26f * size, .26f * size, 0xb43934, n,
            .53f);
    }
    if (near) {
        for (int i = 0; i < n; i += 2) {
            auto point = forward(2 * Pi * i / n) * size;
            Vec3 a = p + point * .49f;
            r.pole(top + point * .18f, a, .014f * size, .021f * size, 0xffb339, 4, .8f);
            r.pole(a, bottom + point * .18f, .021f * size, .015f * size, 0xc75021, 4, .8f);
        }
        auto tip = bottom + Vec3 { .12f * std::sin(time * 2 + p.z), -.36f, 0 } * size;
        r.pole(bottom, tip, .033f * size, .077f * size, 0xdd2946, 6, .45f);
        r.orb(tip, Vec3 { .08f, .07f, .08f } * size, Gold, 6, 4, .7f);
    }
    r.sparkle(p - r.aim * size * .51f, 0xffac38, size * 2.28f, 159);
}

void festival(Raster& r, float t, int count = 36)
{
    for (int i = 0; i < count; ++i) {
        float d = 9.f + float((i * 13) % 27);
        float y = std::fmod((t * .033f + float(i) * .521f), 1.f);
        Vec3 p = r.eye
            + (r.aim + r.side * (.82f * std::sin(i * 17.f) + .05f * std::cos(t * .28f + i))
                  + r.up * (y * .81f - .32f))
                * d;
        lantern(r, p, .23f + .12f * (i % 4), t);
    }
}

void ripple(Raster& r, Vec3 c, float radius, Color color, float height = 0)
{
    if (radius < .07f) return;
    int steps = std::clamp(int(radius * 12), 30, 96);
    auto point = [&](int i) {
        Vec3 p = c + forward(i * (Pi * 2 / steps)) * radius;
        p.y = ground(p.x, p.z) + .15f + height;
        return p;
    };
    Vec3 prev = point(0);
    for (int i = 1; i <= steps; ++i) {
        auto next = point(i);
        r.pole(prev, next, .055f, .055f, color, 4, 1);
        if (!(i % 4)) r.sparkle(next, color, .49f, 118);
        prev = next;
    }
}

void cyclone(Raster& r, Vec3 eye, float time, float size)
{
    float spin = time * 1.3f;
    for (int arm = 0; arm < 3; ++arm) {
        for (int i = 0; i < 15; ++i) {
            float f = i / 14.f;
            float angle = arm * 2 * Pi / 3 + spin + f * 5;
            auto p = eye + (forward(angle) * (.69f + f * f * 1.55f) + Up * (f * 3.35f - .85f)) * size;
            float radius = (.24f + .34f * f) * size;
            r.orb(p, { radius, radius * .85f, radius }, mix(0x5c2677, 0x302552, f), 7, 4, .29f);
            if (!(i % 4)) r.sparkle(p, 0xff3682, .62f * size, 196, true);
        }
    }
    r.orb(eye, Vec3 { .76f, .67f, .78f } * size, 0x240e50, 16, 8, .48f);
    Vec3 center = eye - r.aim * .68f * size;
    r.orb(center, Vec3 { .41f, .26f, .4f } * size, 0xff3968, 16, 8, .89f);
    r.orb(center - r.aim * .31f * size, Vec3 { .124f, .27f, .124f } * size, 0xffecaa, 9, 6, 1.f);
    r.sparkle(center - r.aim * .42f * size, 0xff2258, 1.45f * size, 212);
}

void bell(Raster& r, Vec3 p, float t, bool frozen)
{
    float swing = std::sin(2.8f * t + p.x);
    auto base = p - Up * .32f;
    auto top = p + Up * .65f + r.side * (swing * .1f);
    if (frozen) {
        for (int i = 0; i < 7; ++i) {
            Vec3 v = forward(i * 2 * Pi / 7);
            Vec3 q = p + v * .76f - Up * 1.2f;
            r.pole(q, q + Up * (1.9f + .51f * std::sin(i)) + v * .49f, .41f, .019f,
                i % 2 ? 0x35a6ef : 0x99faff, 5, .51f);
        }
        r.sparkle(top, 0x35f7ff, 3.f, 135);
    }
    r.pole(base, top, .59f, .27f, 0xffae28, 14, .48f);
    r.pole(base - Up * .161f, base, .75f, .61f, 0xffda54, 16, .83f);
    r.orb(top, { .32f, .25f, .32f }, 0xffc257, 12, 6, .55f);
    r.orb(base - Up * .31f - r.side * (swing * .12f), { .21f, .24f, .21f }, 0xd16323, 10, 6, .52f);
    starGem(r, p - r.aim * .54f, .23f, t);
}
}

void Island::journey(const Survival& g, const Whalesong& s)
{
    float t = time_;
    bool air = s.flying();
    Vec3 target = s.destination();
    float lift = air ? (s.highRoute ? 12.f : 8.5f) : 0;
    if (air) {
        Vec3 mom = g.head() + forward(g.yaw) * 15 + right(g.yaw) * (8.9f + std::sin(t))
            + Up * (2.5f + .72f * std::sin(t * .8f));
        skywhale(r, mom, g.yaw - .33f, 2.25f, t, false, .78f);
        if (!s.highRoute) festival(r, t, 20);
    }
    if (s.chapter == 3) ripple(r, target, s.waveRadius(), 0xff275c);
    if (s.pulse > 0) ripple(r, s.origin, 5.7f * (1 - s.pulse / .48f), 0x5cffff, .28f);
    for (int i = s.goal; i < std::min(int(s.path.size()), s.goal + 3); ++i) {
        Vec3 p = s.path[i] + Up * (lift + 1.52f + .16f * std::sin(2.5f * t + i));
        if (!r.visible(p, 6)) continue;
        if (i != s.goal) {
            r.sparkle(p, 0x63edff, 1.4f, 210, true);
            r.orb(p, { .21f, .22f, .21f }, 0x93f5ff, 6, 4, 1);
            continue;
        }
        if (!air) ripple(r, target, s.challenge() ? 5.7f : 2.3f, s.chapter == 3 ? 0xe68aff : 0xffdb52);
        if (s.chapter == 3)
            cyclone(r, p, t, 1.f);
        else if (s.chapter == 1)
            lantern(r, p, 1.32f, t);
        else if (s.chapter == 2 || (s.chapter == 0 && i == int(s.path.size()) - 1))
            bell(r, p, t, s.challenge());
        else
            starGem(r, p, air ? 1.2f : .82f, t);
        for (int k = 0; k < 11; ++k) {
            auto q = p + forward(k * 2.4f + t) * 1.17f + Up * (std::sin(t + k) * .71f);
            r.sparkle(q, Gold, .22f, 187, true);
        }
    }
    Vec3 start = g.head();
    Vec3 toward = target - start;
    toward.y = 0;
    float d = length(toward);
    for (float along = 1 + std::fmod(t * 2.65f, 1.05f); along < d - .65f; along += 1.05f) {
        Vec3 p = start + toward * (along / d);
        p.y = ground(p.x, p.z) + .48f + lift + .07f * std::sin(along * 1.85f + t * 2);
        r.orb(p, { .09f, .085f, .09f }, 0xfff6a3, 6, 3, 1);
        r.sparkle(p, 0xffb02d, .55f, 141);
    }
}

void Island::storyView(const Survival& g, const Whalesong& s, float time, std::size_t outfit, bool cover)
{
    using enum Shot;
    bool music = s.scene == Scene::Listen || s.scene == Scene::Echo;
    auto shot = cover                                          ? Calf
        : music                                                ? Calf
        : s.scene == Scene::Choice || s.scene == Scene::Finale ? Pod
                                                               : s.speech().shot;
    if (!cover && (shot == Capital || shot == Village || shot == Citadel)) {
        int town = int(shot) - int(Capital);
        auto base = Towns[town].at(Lots[9].x, Lots[9].z);
        float hour = town == 0 ? 18.f : town == 1 ? 38.f : 46.f;
        time_ = time;
        preview_ = false;
        auto eye = base + Vec3 { 1.25f + .12f * std::sin(time * .5f), 1.99f, 3.88f };
        r.begin(eye, base + Vec3 { 0, 1.17f, .34f }, 49, nightLevel(hour), town == 1 ? .82f : 0);
        r.light(eye);
        sky();
        landscape();
        drawSettlement(r, town, time, eye, false, true);
        r.finish();
        return;
    }
    time_ = time;
    preview_ = true;
    form_ = Form::Hatchling;
    ascended_ = false;
    suit_ = Outfits.at(outfit);
    float sway = std::sin(time * .76f);
    float age = time == 0 ? 0.f : clamp01(s.age * .43f);
    float drift = age * (2 - age) * .24f;
    float dark = cover ? .8f : music ? .87f : std::max(.17f, nightLevel(g.phase()));
    float sunset = cover ? .6f : s.chapter == 1 ? .99f : .37f;
    if (!cover && s.scene == Scene::Finale && s.chapter < 3) {
        preview_ = false;
        auto center = Towns[s.chapter].at();
        Vec3 eye = center + Vec3 { 6.8f + sway, 7.7f, 15.5f };
        r.begin(eye, center + Up * 1.25f, 55, .49f + .17f * s.chapter, .83f);
        sky();
        landscape();
        drawSettlement(r, s.chapter, time, eye, false, true);
        festival(r, time, 33);
        r.finish();
        return;
    }
    if (shot == Pod || shot == Flight) {
        preview_ = false;
        float x = 2 * sway;
        r.begin({ x, 18.f + .36f * sway, 29.f - drift }, { 0, 15.f, 4 }, 50, .81f, .75f);
        sky();
        landscape();
        for (int i = 0; i < 3; i++)
            drawSettlement(r, i, time, g.head(), false, true);
        for (auto& n : g.nodes)
            if (n.kind == Kind::Tree) tree(n.pos, n.size, int(std::abs(n.pos.x * 5 + n.pos.z)));
        if (shot == Pod) {
            skywhale(r, { -4.25f + .45f * sway, 17.73f + .35f * sway, 8 }, 2.13f, 2.73f, time, false, .84f);
            skywhale(r, { 4.4f, 16.96f - .42f * sway, 13 }, -1.98f, 1.02f, time, true, .89f);
        } else {
            skywhale(r, { 3.5f, 17.75f + .39f * sway, 13 }, -2.24f, 1.66f, time, true, .89f);
            std::vector<Vec3> body;
            for (int i = 0; i < 16; ++i)
                body.push_back(
                    { -2.55f - .36f * i, 16.64f + .4f * std::cos(i * .56f + time), 19.f - i * .43f });
            wings(r, body[1], 2.39f, time, 0x62eced);
            snake(body, 2.39f, false, false);
        }
        if (!s.highRoute) festival(r, time, 23);
        r.finish();
        return;
    }
    float distance = shot == Calf && !cover ? 5.95f : 6.55f;
    r.begin({ .11f * sway, 3.42f, 10.4f + distance - drift }, { 0, music ? 2.48f : 2.65f, 10.4f }, 46, dark,
        sunset);
    r.light({ 1.45f, 5.1f, 15 });
    sky();
    landscape();
    foliage();
    drawSettlement(r, 0, time, { 0, 0, 4 }, true);
    for (auto& n : g.nodes)
        if (n.kind == Kind::Tree && n.pos.z < 6 && std::abs(n.pos.x) > 2) tree(n.pos, n.size, 3);
    if (shot == Friends) {
        std::vector<Vec3> body { { 1.39f + .04f * sway, 3.22f + .04f * sway, 11.67f },
            { 1.57f, 2.77f, 11.41f }, { 1.67f, 2.27f, 11.15f }, { 1.51f, 1.99f, 10.88f } };
        for (int i = 0; i < 28; ++i) {
            float a = i * .32f;
            float radius = 1.f + .025f * i;
            body.push_back({ 1.28f - std::sin(a) * radius, 1.56f + .24f * clamp01(1 - i * .06f),
                11.63f - std::cos(a) * radius * .76f });
        }
        snake(body, -2.33f + .05f * sway, false, false);
        skywhale(r, { -1.81f, 3.15f + .12f * sway, 10.68f }, 2.55f, .72f, time, true, .3f);
    } else if (shot == Storm) {
        cyclone(r, { 0, 2.72f, 10 }, time, 1.07f);
    } else {
        float song = music ? s.flash * 1.84f : .45f;
        auto pos = Vec3 { cover ? 1.36f : 0.f, 3.27f + .097f * sway, 10.34f };
        skywhale(r, pos, (cover ? -2.45f : 2.38f) + .12f * sway,
            cover       ? 1.13f
                : music ? .8f
                        : .91f,
            time, true, song);
        if (music && s.flash > 0) {
            for (int k = 0; k < 14; k++) {
                float a = k * Pi / 7 + time;
                auto p = pos + (r.side * std::sin(a) + Up * std::cos(a)) * (2.35f - 2 * s.flash);
                r.sparkle(p, 0xffe288, .34f, int(310 * s.flash), true);
            }
        }
    }
    festival(r, time, 22);
    r.finish();
}
}
