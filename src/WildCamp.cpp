#include "WildCamp.hpp"
#include "FrontierLand.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };
constexpr Color Plum = 0x392441, Timber = 0x8f4930, Honey = 0xef9e49, Teal = 0x139791, Moss = 0x149465,
                Leaf = 0x80e342;
constexpr Color Flame = 0xff6930, Scarlet = 0xf0284f, Sunlight = 0xffdd67, Turquoise = 0x38fcf5,
                Oil = 0x25243c;
constexpr std::array<Color, 9> Loot { Scarlet, Turquoise, 0xe59247, 0x9baeda, 0x8ff447, 0xffeabb, 0xff9f18,
    0xf34747, Sunlight };

void quad(Raster& r, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float light = .22f)
{
    r.face(a, b, c, color, light);
    r.face(c, d, a, color, light);
}

// A folded leaf, feather or petal with a raised central vein.
void petal(Raster& r, Vec3 a, Vec3 b, Vec3 side, Color color, float light = .36f)
{
    auto middle = a + (b - a) * .56f;
    auto vein = middle + Up * (length(side) * .45f);
    for (float sign : { -1.f, 1.f }) {
        auto edge = middle + side * sign;
        r.tintedFace(a, vein, edge, mix(color, Teal, .37f), color, color, light);
        r.tintedFace(vein, b, edge, color, mix(color, Ivory, .36f), color, light);
    }
}
void jewel(Raster& r, Vec3 p, Vec3 span, float width, Color tint, int sides = 6)
{
    auto a = p + span * .58f;
    r.pole(p, a, width * .54f, width, tint, sides, .6f);
    r.pole(a, p + span, width, 0, mix(tint, Ivory, .28f), sides, .83f);
}

void log(Raster& r, Vec3 p, Vec3 end, float radius, bool near)
{
    auto axis = normalized(end - p);
    r.pole(p, end, radius, radius, Timber, near ? 8 : 5, .22f);
    for (int side : { -1, 1 }) {
        auto a = side > 0 ? end : p;
        auto d = axis * float(side);
        r.pole(a, a + d * .031f, radius * .8f, radius * .8f, Honey, near ? 8 : 5, .44f);
        if (near) r.pole(a + d * .029f, a + d * .049f, radius * .35f, radius * .35f, 0xb96232, 7, .3f);
    }
}

void ingredient(Raster& r, Vec3 p, int kind, float t, bool near)
{
    int n = near ? 9 : 5;
    switch (kind) {
    case 0: {
        r.orb(p + Up * .48f, { .92f, .7f, .89f }, Moss, n, 4, .33f);
        for (int i = 0; i < (near ? 7 : 4); i++) {
            auto axis = right(i * 2.4f);
            auto a = p + axis * .64f + Up * (.77f + .14f * std::sin(i * 4.1f));
            auto b = a + axis * .14f + Up * .18f;
            r.orb(b, { .29f, .33f, .29f }, Scarlet, n, 4, .6f);
            if (near) {
                petal(r, p + Up * .49f, a + axis * .59f, cross(Up, axis) * .29f, Leaf);
                petal(r, b + Up * .22f, b + Up * .38f + axis * .31f, cross(Up, axis) * .13f, Leaf);
                r.orb(b + Up * .16f + axis * .19f, { .064f, .067f, .06f }, Ivory, 5, 3, .91f);
            }
        }
        r.orb(p + Up * 1.2f, { .37f, .36f, .37f }, 0xfd4367, n, 4, .65f);
        break;
    }
    case 1:
    case 4: {
        bool dew = kind == 1;
        auto crown = p + Up * (dew ? .8f : .45f);
        r.pole(p, crown, .11f, .067f, Moss, 5);
        for (int i = 0; i < (near ? 10 : 6); ++i) {
            float angle = i * 2.4f;
            bool top = i % 2;
            auto a = crown - Up * (top ? 0 : .33f);
            auto v = right(angle);
            auto tip = a + v * (top ? .75f : 1.12f)
                + Up * ((top ? (dew ? .33f : 1.16f) : .55f) + .067f * std::sin(t * 1.6f + i));
            petal(r, a, tip, cross(v, Up) * (top ? .31f : .37f),
                dew ? (top ? 0x78f7ff : 0x2493fa) : (top ? Leaf : Moss), .51f);
        }
        if (dew) {
            auto orb = crown + Up * (.61f + .085f * std::sin(t * 2.2f));
            r.orb(orb, { .34f, .36f, .34f }, 0x13d9ff, n, 5, .78f);
            r.pole(orb, orb + Up * .64f, .327f, 0, Turquoise, n, .8f);
            if (near) r.orb(orb + Vec3 { -.146f, .12f, .251f }, { .09f, .112f, .09f }, Ivory, 5, 3, .96f);
        } else {
            r.pole(crown, p + Up * 1.8f, .062f, .042f, Moss, 5);
            for (int i = 0; i < (near ? 6 : 3); ++i) {
                auto fruit = right(2.4f * i) * .14f + p + Up * (1.22f + .12f * i);
                r.orb(fruit, { .166f, .176f, .158f }, i % 2 ? 0xf479ff : 0xba60ed, 6, 3, .59f);
            }
        }
        break;
    }
    case 2: {
        auto along = normalized(East * .57f + South) * .92f;
        for (int i = -1; i <= 1; i++) {
            auto c = p + cross(Up, along) * (.41f * i) + Up * (i ? .33f : .94f);
            log(r, c - along, c + along, .37f, near);
        }
        if (near)
            for (int sign : { -1, 1 }) {
                auto a = p + along * (sign * .63f);
                for (int side : { -1, 1 })
                    r.pole(a + cross(Up, along) * (.82f * side) + Up * .22f, a + Up * 1.32f, .065f, .065f,
                        Gold, 6, .43f);
            }
        break;
    }
    case 3:
        for (int i = 0; i < (near ? 6 : 3); i++) {
            float s = i ? .55f : 1;
            auto a = i ? p + right(i * 2.4f) * .72f : p;
            r.orb(a + Up * (.48f * s), { .73f * s, .95f * s, .72f * s }, i % 2 ? 0x666796 : 0x96a7ce, 6, 3,
                .3f, i * .53f);
        }
        break;
    case 5: {
        r.pole(p, p + Up * .49f, .62f, 1.04f, Timber, 9, .25f);
        for (int i = 0; i < (near ? 3 : 2); i++) {
            auto a = p + right(i * Pi * 2 / 3) * .43f + Up * (.88f + .076f * i);
            r.orb(a, { .39f, .61f, .39f }, Ivory, near ? 12 : 6, 6, .66f);
            if (near)
                for (int j = 0; j < 6; ++j) {
                    float y = j % 2 ? .29f : .14f;
                    auto spot = a + right(j * 2.4f + i) * (j % 2 ? .328f : .364f) + Up * y;
                    r.orb(spot, { .069f, .079f, .069f }, 0x4f9f98, 5, 3, .26f);
                }
        }
        if (near)
            for (int i = 0; i < 13; ++i) {
                auto a = p + right(i * .484f) * .99f + Up * .51f;
                auto twig = forward(i * .484f) * .45f;
                r.pole(a - twig, a + twig + Up * .16f, .055f, .077f, i % 3 ? Honey : Timber, 5, .21f);
            }
        break;
    }
    case 6:
        for (int i = 0; i < (near ? 6 : 3); ++i) {
            auto a = right(i * 2.4f);
            jewel(r, p + a * (i ? .38f : 0), i ? a * .57f + Up * (.87f + .08f * i) : Up * 2.17f,
                i ? .27f : .46f, i % 2 ? Flame : 0xffad18);
        }
        break;
    case 7: {
        auto cut = p + Up * .85f;
        auto bone = normalized(Vec3 { .7f, .66f, .24f });
        r.pole(cut - bone * .9f, cut + bone * 1.12f, .13f, .13f, Ivory, 7, .64f);
        for (int sign : { -1, 1 })
            r.orb(cut + bone * 1.19f + South * (sign * .126f), { .196f, .184f, .193f }, Ivory, 6, 4, .64f);
        r.pole(cut - bone * .52f, cut + bone * .39f, .57f, .67f, 0xff6949, n, .43f);
        for (float offset : { -.36f, .17f }) {
            auto at = cut + bone * offset;
            float radius = .667f + .1f * offset;
            r.pole(at, at + bone * .12f, radius, radius, 0xffd476, n, .59f);
        }
        break;
    }
    case 8: {
        auto a = p + Up * (1.17f + .097f * std::sin(2 * t));
        auto x = right(.91f * t);
        auto z = forward(.91f * t);
        for (int sign : { -1, 1 }) {
            // Ridged shield with a golden rim, visible even during an edge-on turn.
            auto d = z * float(sign);
            auto a0 = a + Up * .91f;
            auto b0 = a - Up * .94f;
            for (int side : { -1, 1 }) {
                auto edge = a + x * (side * .74f) + Up * .19f;
                auto rim = a + d * .24f + Up * .18f;
                auto tip = a + d * .29f - Up * .08f;
                r.face(rim, a0, edge, Sunlight, .92f);
                r.face(rim, tip, edge, 0xf18e0e, .78f);
                r.face(tip, b0, edge, Gold, .81f);
                if (near) {
                    if (sign > 0) {
                        r.pole(a0, edge, .046f, .056f, 0xffffad, 4, .98f);
                        r.pole(edge, b0, .058f, .044f, 0xeb750d, 4, .76f);
                    }
                }
            }
            if (near) jewel(r, a + d * .34f - Up * .19f, Up * .51f, .13f, Turquoise, 4);
        }
        if (near)
            for (int j = 0; j < 6; ++j) {
                float u = t + j * Pi / 3;
                r.sparkle(a + right(u) * 1.07f + Up * (.35f * std::sin(u)), Sunlight, .42f, 201, true);
            }
        break;
    }
    }
}
} // namespace
void drawForage(Raster& r, Vec3 feet, int kind, float t)
{
    if (kind < 0 || kind >= int(Loot.size()) || !r.visible(feet + Up, 1.8f)) return;
    float range = length(feet - r.eye);
    auto tint = Loot[kind];
    if (range < 58) {
        r.disc(feet + Up * .056f, .95f, .91f, Oil, 116);
        ingredient(r, feet, kind, t, range < 29);
    } else {
        // Preserve the colour and silhouette of a pickup as it dwindles to a handful of pixels.
        if (kind == 8 || kind == 6)
            jewel(r, feet, Up * 2.14f, .76f, tint, 4);
        else {
            r.orb(feet + Up * .7f, { .94f, .87f, .85f }, tint, 5, 3, .62f);
            if (kind == 0 || kind == 1 || kind == 4)
                r.pole(feet, feet + Up * .68f, .61f, 1.05f, Moss, 5, .28f);
        }
    }
    float y = 2.33f + .15f * std::sin(2.3f * t + kind);
    r.sparkle(feet + Up * y, tint, .61f + range * .005f, 197, true);
    if (range < 37) r.sparkle(feet + Up * y, Ivory, .22f, 209, true);
}

namespace {
struct Site {
    Raster& r;
    Vec3 base;
    float t;
    float range = length(base - r.eye);
    bool detail = range < 52;
    bool far = range > 112;

    void tier(Vec3 p, float y, float height, float low, float high, Color color, float light = .24f,
        int sides = 9) const
    {
        auto a = p + Up * y;
        r.pole(a, a + Up * height, low, high, color, far ? 5 : sides, light);
    }
    // A roof standing between pilot and camera would cover the player. Fold
    // it down near the camera axis, leaving floor, lamps and trim as markers.
    float clear(Vec3 p, float width, float height) const
    {
        auto offset = p - r.eye;
        float u = dot(offset, r.aim);
        if (u > 13 + width || u < -width || height < 1) return 1;
        float outside = std::max(std::abs(dot(offset, r.side)) - width, -offset.y + r.aim.y * u - height);
        return .085f
            + .915f
            * std::max({ clamp01((outside + .2f) / 1.65f), clamp01((u - 11) * .46f),
                clamp01((r.eye.y - base.y - 9) * .53f) });
    }
    void lamp(Vec3 p, float radius, Color color) const
    {
        if (!r.visible(p, radius * 3)) return;
        tier(p, -radius, 2 * radius, radius, radius, color, .97f, 6);
        if (detail) {
            tier(p, radius, radius * .61f, radius * 1.2f, .45f * radius, Plum, .24f, 6);
            tier(p, -radius * 1.56f, radius * .57f, .45f * radius, radius * 1.12f, Plum, .24f, 6);
            tier(p, -radius * 2.43f, radius * .95f, .17f * radius, .11f * radius, Scarlet, .55f, 5);
        }
        r.sparkle(p, color, 3.8f * radius, 161);
    }
    void festoon(Vec3 start, Vec3 end, Color paint) const
    {
        if (far) return;
        Vec3 step = (end - start) / 10;
        auto u = [&](float i) { return start + step * i - Up * (.069f * i * (10 - i)); };
        for (int i = 0; i < 10; ++i) {
            auto a = u(i), b = u(i + 1), mid = (a + b) * .5f;
            r.pole(a, b, .031f, .031f, Plum, 4);
            if (i % 3 == 1 && detail)
                lamp(mid - Up * .24f, .19f, Sunlight);
            else {
                auto tip = mid - Up * (.54f + .18f * (i % 2)) + South * (.17f * std::sin(t * 3 + i * .62f));
                r.face(a, b, tip, i % 2 ? paint : Gold, .52f);
            }
        }
    }
    void hut(Vec3 p, float size, Color color, float angle) const
    {
        if (!r.visible(p + Up * size * 2, size * 4)) return;
        float y = size * clear(p, 2.18f * size, 4.45f * size);
        auto band = [&](float h, float dh, float lo, float hi, Color c, float light = .26f) {
            tier(p, h * y, dh * y, lo * size, hi * size, c, light, 10);
        };
        auto out = forward(angle), side = right(angle);
        band(-.28f, .65f, 2.15f, 1.98f, Plum);
        band(.37f, 1.9f, 1.89f, 1.73f, 0xe49d5e);
        band(2.22f, 1.28f, 2.64f, 1.39f, color, .34f);
        band(3.23f, 1.02f, 1.75f, .16f, color, .36f);
        if (far) return;
        band(2.08f, .18f, 2.52f, 2.66f, Plum);
        band(2.24f, .12f, 2.67f, 2.58f, Ivory, .42f);
        band(3.2f, .15f, 1.81f, 1.64f, Sunlight, .47f);
        band(4.13f, .53f, .34f, 0, Gold, .66f);
        if (y < size * .32f) return;
        auto entry = p + out * (1.82f * size);
        auto door = entry + Up * y;
        r.orb(door, { .78f * size, 1.13f * y, .26f * size }, Timber, 8, 4, .26f, angle);
        r.orb(door + out * (size * .13f), { .62f * size, y, .24f * size }, Oil, 8, 4, .14f, angle);
        for (int sign : { -1, 1 }) {
            auto post = entry + side * (.93f * size * sign);
            tier(post, 0, 2.1f * y, .146f * size, .115f * size, Timber);
            auto window = p + side * (sign * 1.78f * size) + Up * (1.29f * y);
            r.orb(window, { .25f * size, .59f * y, .57f * size }, Plum, 8, 4, .35f, angle);
            r.orb(window + side * (.09f * size * sign), { .21f * size, .48f * y, .46f * size }, Sunlight, 8,
                4, .93f, angle);
            r.sparkle(window + side * (.27f * size * sign), Sunlight, .84f * size, 105);
            if (!detail) continue;
            lamp(post + Up * (1.76f * y) + out * (.28f * size), size * .23f, Gold);
            auto e = p + Up * (2.31f * y) + side * (size * .41f * sign) + out * (size * 2.42f);
            auto tip = e + Up * (.53f * y) + side * (size * .22f * sign);
            r.pole(e, tip, .12f * size, .013f * size, Ivory, 6, .49f);
        }
        if (!detail) return;
        for (int i = 0; i < 10; i++) {
            auto a = right(i * Pi * .2f) * size, b = right((i + 1) * Pi * .2f) * size;
            auto low = p + Up * (2.39f * y);
            r.face(low + a * 2.57f, low + b * 2.57f, low + (a + b) * .97f + Up * (.56f * y),
                i % 2 ? Gold : Ivory, .53f);
            auto top = p + Up * (4.17f * y);
            r.pole(top + a * .24f, p + a * 1.72f + Up * (3.34f * y), .031f * size, .046f * size,
                mix(color, Sunlight, .45f), 5, .46f);
        }
    }
    void fire(Vec3 p, float fuel) const
    {
        float f = clamp01(fuel);
        tier(p, -.15f, .31f, 1.38f, 1.15f, Oil, .16f, 12);
        if (!far)
            for (int i = 0; i < 11; ++i) {
                auto stone = p + right(i * Pi * 2 / 11) * 1.09f + Up * .18f;
                r.orb(stone, { .34f, .29f, .32f }, i % 2 ? 0x796576 : 0x564961, 6, 3, .21f);
            }
        if (detail)
            for (int i = 0; i < 3; i++) {
                auto v = right(i * Pi / 3);
                log(r, p - v * .83f + Up * .31f, p + v * .83f + Up * .53f, .17f, false);
            }
        if (f <= 0) return;
        auto heat = p + Up * .44f;
        r.sparkle(heat + Up * .35f, Flame, 3.6f, 125 + int(61 * f));
        if (range < 32) r.light(heat + Up * .36f);
        for (int i = 0; i < (detail ? 9 : 3); ++i) {
            auto a = heat + right(i * 2.4f) * (.47f * float(i > 0));
            float pulse = std::sin(5 * t + 2.41f * i);
            auto direction = Up * ((.53f + f) * ((i ? .82f : 1.17f) + .23f * pulse)) + East * (pulse * .11f);
            jewel(r, a, direction, i ? .29f : .41f, i % 2 ? Flame : Gold, 5);
        }
        if (!detail) return;
        for (int j = 0; j < 16; ++j) {
            float u = std::fmod(t * .62f + j * .188f, 1.f);
            auto pos = heat + Up * (.61f + 2.64f * u) + right(j * 2.4f + u * 2) * (.42f + .29f * u);
            r.sparkle(pos, Sunlight, .18f, int(211 * (1 - u)), j % 3 == 0);
        }
    }
    void tower(Vec3 p, Color color) const
    {
        float s = clear(p, 1.17f, 6.3f);
        auto peak = p + Up * (4.12f * s);
        tier(p, -.19f, 4.41f * s, .78f, .49f, Timber);
        tier(peak, -.21f, .32f, 1.14f, 1.24f, Plum);
        tier(peak, .11f, 1.47f * s, .53f, .48f, Sunlight, .91f, 6);
        tier(peak, 1.41f * s, s, 1.41f, .06f, color);
        if (far) return;
        tier(p, .75f * s, .33f * s, .91f, .84f, Honey);
        tier(p, 3.16f * s, .29f * s, .72f, .83f, Honey);
        r.sparkle(peak + Up * s, Gold, 2.4f, 141);
        if (!detail) return;
        for (int i = 0; i < 6; ++i) {
            auto d = right(i * Pi / 3);
            tier(peak + d * .76f, .11f, s * 1.39f, .09f, .08f, Plum, .21f, 5);
            auto a = p + d * .699f + Up * (2.14f * s);
            auto x = cross(d, Up) * .27f;
            quad(r, a - x, a + Up * (.62f * s), a + x, a - Up * (.62f * s), color, .67f);
        }
    }
};
} // namespace

void drawDen(Raster& r, Vec3 feet, int level, float t, float fuel)
{
    if (level <= 0 || !r.visible(feet + Up * 2, 8)) return;
    Site site { r, feet, t };
    // A den can be built on any dry patch, including a steep bank. Raise
    // each building on a separate footing and step the fence with the slope.
    const float origin = frontierHeight(feet.x, feet.z);
    auto foundation = [&](Vec3 offset, float width) {
        auto p = feet + offset;
        float hi = frontierHeight(p.x, p.z);
        float lo = hi;
        if (width > 0)
            for (auto direction : { East, South, -East, -South }) {
                Vec3 q = p + direction * width;
                auto bed = frontierHeight(q.x, q.z);
                lo = std::min(lo, bed);
                hi = std::max(hi, bed);
            }
        if (width > 0 && hi - lo > .08f)
            site.tier(p, lo - origin - .19f, hi - lo + .22f, width, width * .97f, 0x573544, .25f, 8);
        p.y += hi - origin;
        return p;
    };
    site.fire(foundation({ 2.29f, 0, .43f }, 1.31f), fuel);
    if (level < 2) return;
    auto lodge = foundation({ -2.86f, 0, -2.1f }, 2.41f);
    site.hut(lodge, 1.12f, Teal, Pi - .61f);
    if (level < 3) return;
    auto tower = foundation({ 2.42f, 0, -4.22f }, .86f);
    site.tower(tower, 0xe3483f);
    if (site.far) return;
    for (int sign : { -1, 1 }) {
        Vec3 previous;
        for (int i = 0; i < 7; ++i) {
            float u = .28f * (i - 3);
            auto p = foundation({ sign * std::cos(u) * 5.59f, 0, 5.59f * std::sin(u) }, 0);
            float h = i % 2 ? 1.52f : 1.14f;
            site.tier(p, -.15f, h, .25f, .22f, Timber, .24f, 6);
            site.tier(p, h - .15f, .51f, .22f, 0, Honey, .37f, 6);
            if (i) r.pole(p + Up * .79f, previous + Up * .79f, .1f, .1f, Timber, 5);
            previous = p;
        }
    }
    if (!site.detail) return;
    auto bed = foundation({ -2.91f, 0, 2.41f }, 1.71f);
    site.tier(bed, -.1f, .34f, 1.71f, 1.61f, Timber);
    site.tier(bed, .22f, .09f, 1.52f, 1.44f, 0x5b3444);
    for (int j = 0; j < 6; ++j) {
        auto a = bed + right(j * Pi / 3) * .91f + Up * .27f;
        for (int i = 0; i < 4; i++) {
            auto d = right(i * Pi * .5f + j);
            petal(r, a, a + d * .42f + Up * (.59f + .11f * std::sin(t + j)), cross(d, Up) * .19f,
                i % 2 ? Moss : Leaf);
        }
        r.orb(a + Up * .51f, { .23f, .22f, .24f }, j % 2 ? Scarlet : Gold, 6, 3, .39f);
    }
    site.festoon(lodge + Up * 4.86f, tower + Up * 5.6f, Teal);
}

namespace {
void trader(const Site& site, Vec3 feet, Color sash)
{
    auto& r = site.r;
    auto h = feet + Up * (2.11f + .07f * std::sin(site.t * 1.6f)) + South * .55f;
    auto neck = feet + Up * .39f;
    r.orb(neck, { 1.04f, .38f, .86f }, Moss, 11, 5, .34f);
    r.orb(neck + Up * .44f, { .87f, .37f, .74f }, Leaf, 11, 5, .41f);
    r.pole(neck, h, .53f, .46f, Moss, 9, .45f);
    r.pole(neck + South * .18f, h + South * .19f, .41f, .34f, 0xffe58b, 9, .38f);
    r.orb(h - Up * .58f, { .63f, .24f, .67f }, sash, 9, 4, .45f);
    r.orb(h, { .94f, .77f, .85f }, 0x56cf7d, 14, 7, .48f);
    r.orb(h + South * .56f - Up * .26f, { .81f, .36f, .58f }, 0xffdc83, 10, 5, .51f);
    r.orb(h + South * .63f - Up * .09f, { .88f, .35f, .62f }, Leaf, 12, 6, .5f);
    for (int sign : { -1, 1 }) {
        auto eye = h + South * .66f + Up * .162f + East * (.505f * sign);
        r.orb(eye, { .29f, .338f, .27f }, Ivory, 10, 5, .52f);
        r.orb(eye + South * .092f, { .251f, .302f, .233f }, 0x1d1836, 11, 5, .16f);
        r.orb(eye + South * .29f + Up * .127f - East * .074f, { .074f, .086f, .075f }, Ivory, 7, 4, 1);
        auto nostril = h + South * 1.198f + East * (.21f * sign);
        r.orb(nostril, { .056f, .064f, .065f }, Moss, 6, 3);
        r.orb(h + South * .628f - Up * .166f + East * (.815f * sign), { .072f, .076f, .103f }, 0xff9582, 7, 4,
            .69f);
    }
    // Wide woven hat, red headband and the courier's feather.
    site.tier(h, .48f, .12f, 1.08f, 1.13f, Timber);
    site.tier(h, .6f, .21f, 1.18f, .66f, Honey);
    site.tier(h, .81f, .17f, .66f, .57f, sash, .51f);
    site.tier(h, .98f, .43f, .57f, .055f, Sunlight);
    auto a = h + East * .53f + Up * .87f;
    petal(r, a, a + East * .56f + Up * .74f, South * .28f, Turquoise, .57f);
}

void market(const Site& site, Vec3 p, Color color)
{
    auto& r = site.r;
    if (!r.visible(p + Up * 2, 4.9f)) return;
    float lift = site.clear(p, 2.66f, 4.87f);
    auto roof = p + Up * (lift * 4.31f);
    if (lift > .63f && site.detail) trader(site, p + South * .06f, color);
    for (int sign : { -1, 1 }) {
        auto side = p + East * (2.04f * sign);
        for (int s : { -1, 1 }) {
            auto corner = side + South * (1.69f * s);
            site.tier(corner, -.16f, 4.47f * lift, .145f, .11f, Timber, .23f, 6);
            if (lift > .63f && s == 1) site.lamp(corner + Up * (3.58f * lift) + South * .26f, .32f, Sunlight);
        }
        if (!site.far)
            r.pole(roof + East * (sign * 2.07f) - South * 1.94f, roof + East * (sign * 2.07f) + South * 1.94f,
                .14f, .14f, Plum, 6);
    }
    for (int i = 0; i < 9; ++i) {
        auto front = roof + East * ((i - 4.5f) * .58f) + South * 2.23f;
        auto crest = front + Up * lift - South * 2.23f;
        auto back = front - South * 4.46f;
        auto x = East * .58f;
        Color cloth = i % 2 ? Ivory : color;
        quad(r, front, front + x, crest + x, crest, cloth, .47f);
        quad(r, back, back + x, crest + x, crest, cloth, .49f);
        if (!site.far) r.face(front, front + x, front + x * .5f - Up * .46f, cloth, .52f);
    }
    if (site.far || lift < .6f) return;
    auto counter = p + South * 1.71f;
    auto x = East * 1.92f;
    quad(r, counter - x, counter + x, counter + x + Up * .86f, counter - x + Up * .86f, Timber);
    auto board = counter + Up * .86f - South * .29f;
    r.pole(board - x, board + x, .38f, .38f, Honey, 4);
    if (!site.detail) return;
    for (int i = -3; i <= 3; ++i) {
        auto mat = counter + East * (i * .51f) + Up * .83f + South * .058f;
        r.face(mat - East * .23f, mat + East * .23f, mat - Up * .54f, i % 2 ? color : Sunlight, .42f);
        auto a = board + East * (i * .49f) + Up * .45f;
        if (i > 0)
            jewel(r, a, Up * (.45f + .11f * i), .2f, i == 2 ? Aqua : Gold);
        else if (i < 0)
            r.orb(a + Up * .138f, { .254f, .283f, .259f }, i % 2 ? Scarlet : Flame, 8, 4, .49f);
    }
}

void waystone(const Site& site, Vec3 p, Color color)
{
    auto& r = site.r;
    float s = site.clear(p, 1.45f, 11);
    auto high = p + Up * (s * 6.8f);
    site.tier(p, -.33f, .71f, 2.21f, 1.85f, Oil);
    site.tier(p, .38f, .32f, 1.86f, 1.46f, Honey);
    site.tier(p, .69f, 5.9f * s, 1.22f, .78f, Plum, .28f, 6);
    site.tier(high, -.26f, .4f, .99f, 1.26f, Gold, .68f);
    if (s < .21f) return;
    auto orb = high + Up * (1.32f + .12f * std::sin(site.t * 2));
    jewel(r, orb - Up * .91f, Up * 2.22f, .68f, Turquoise);
    r.sparkle(orb, Turquoise, 2.48f, 201, true);
    for (int sign : { -1, 1 }) {
        auto side = East * float(sign);
        auto elbow = high + Up * 1.39f + side * 1.73f;
        r.pole(high + side * .64f, elbow, .48f, .33f, Teal, 6, .34f);
        r.pole(elbow, high + side * .96f + Up * 3.72f, .33f, .02f, Sunlight, 6, .47f);
    }
    if (site.far) return;
    for (int i = 0; i < 6; ++i) {
        auto d = right(i * Pi / 3);
        auto a = p + d * 1.04f + Up * (1.41f * s);
        auto b = high + d * .75f - Up * .49f;
        r.pole(a, b, .12f, .082f, color, 5, .72f);
        if (!site.detail) continue;
        auto mid = p + d * .989f + Up * (s * 4.01f);
        auto x = cross(d, Up) * .39f;
        quad(r, mid - x, mid + Up * .68f, mid + x, mid - Up * .68f, Sunlight, .77f);
    }
    for (int j = 0; j < 14; ++j) {
        float u = std::fmod(.3f * site.t + j * .44f, 1.f);
        r.sparkle(
            orb + right(site.t + j * 3.66f) * 1.44f + Up * (5.7f * u - 1.43f), Turquoise, .32f, 193, true);
    }
}
} // namespace

void drawOutpost(Raster& r, Vec3 feet, int biome, float t)
{
    if (!r.visible(feet + Up * 4, 17)) return;
    constexpr std::array<Color, 12> tents { 0xf34351, 0x307de4, 0xed6642, 0x1ccbbe, 0x9841d6, 0x18a884,
        0xf4963f, 0xd43481, 0x5245c9, 0xfa4972, 0x0aa3e1, 0xb34ead };
    auto color = tents[std::clamp(biome, 0, 11)];
    Site site { r, feet, t };
    if (!site.far) {
        site.tier(feet, -.52f, .584f, 14.02f, 13.81f, 0xca8767, .28f, 18);
        site.tier(feet, .051f, .062f, 6.37f, 6.23f, 0x784450, .31f, 15);
        site.tier(feet, .112f, .054f, 5.82f, 5.82f, 0xe5b367, .28f, 15);
    }
    auto crystal = feet + Vec3 { -3.62f, 0, -2.9f };
    waystone(site, crystal, color);
    market(site, feet + Vec3 { 4.36f, 0, -3.21f }, color);
    for (int sign : { -1, 1 }) {
        float dir = float(sign);
        auto edge = East * dir;
        auto outer = feet + edge * 9.66f;
        auto rear = feet + edge * 4.61f - South * 9.24f;
        site.hut(outer + South * 2.17f, 1.31f, sign > 0 ? Teal : color, -dir * 1.46f);
        site.hut(rear, 1.47f, sign > 0 ? color : 0xe9833d, Pi - dir * .32f);
        auto watch = outer - South * 4.25f;
        site.tower(watch, mix(color, Gold, .26f));
        if (site.far) continue;
        auto gate = feet + edge * 4.58f + South * 8.86f;
        site.tier(gate, -.16f, 4.82f, .29f, .21f, Timber, .28f, 6);
        site.tier(gate, 3.54f, .16f, .36f, .36f, Gold, .58f, 6);
        site.lamp(gate + Up * 4.69f, .44f, Gold);
        if (site.detail) {
            auto path = feet + South * 10.44f;
            for (int i = 0; i < 5; ++i) {
                auto a = path + edge * (1.26f + i * .23f) - South * (i * 1.67f);
                r.orb(a, { .43f, .14f, .62f }, 0xf1c78c, 6, 3, .31f);
            }
        }
    }
    if (site.detail) {
        site.festoon(feet + Vec3 { -4.58f, 4.36f, 8.86f }, feet + Vec3 { 4.58f, 4.36f, 8.86f }, color);
        // Inlaid compass rose surrounding the trading circle.
        for (int i = 0; i < 12; ++i) {
            auto d = right(i * Pi / 6);
            auto mid = feet + Up * .186f + d * 2.13f;
            auto side = cross(d, Up) * .23f;
            quad(r, mid + side, mid + d * (i % 3 ? .45f : 1.12f), mid - side, mid - d * .44f,
                i % 3 ? Ivory : color, .36f);
        }
    }
}

namespace {
struct Shrine {
    Color stone, inlay, light;
};
constexpr std::array<Shrine, 4> Shrines { { { 0x2c5356, 0x4ad8a2, 0x63ffac },
    { 0x743349, 0xed8846, 0xff8740 }, { 0x463682, 0xa886f6, 0xd09aff }, { 0x413054, 0xf9d274, 0xffdb68 } } };

// Faceted masks matching the four beasts. Their eyes and crowns awaken
// with the altar. Only the surrounding ring is solid at ground level.
void mask(const Site& site, Vec3 center, int kind, Shrine paint, bool lit)
{
    auto& r = site.r;
    float s = site.clear(center - Up * 5.9f, 3.8f, 9.9f);
    if (s <= .1f) return;
    center -= Up * (1 - s) * 5;
    auto front = South * s;
    auto x = East * s;
    auto y = Up * s;
    auto flare = lit ? Sunlight : paint.light;
    auto iris = lit ? Turquoise : kind == 3 ? 0xff3f87 : paint.light;
    auto core = mix(paint.inlay, paint.stone, .49f);
    int sides = site.detail ? 10 : 6;
    r.orb(center, Vec3 { 2.13f, 1.86f, 1.35f } * s, core, sides, 5, .29f);
    for (int sign : { -1, 1 }) {
        auto side = x * float(sign);
        if (kind == 0) {
            for (int i = 0; i < 3; ++i) {
                auto jaw = center - front * .44f + side * (1.34f - i * .4f) + y * (.43f + .31f * i);
                r.pole(
                    jaw, jaw + side * .63f + y * (1.68f + .23f * i), .58f * s, .015f, paint.inlay, 5, .33f);
            }
        } else if (kind == 1) {
            auto ear = center + (side + y) * 1.44f;
            r.orb(ear, Vec3 { .79f, .96f, .47f } * s, paint.stone, 7, 4, .26f);
            r.orb(ear + front * .29f, Vec3 { .51f, .68f, .38f } * s, Flame, 7, 4, .6f);
            for (int i = 0; i < 4; ++i) {
                auto mane = center + side * 1.71f + y * (.66f - .5f * i);
                auto tip = mane + side * (1.44f - .19f * i) + y * (.42f - .49f * i);
                r.pole(mane, tip, .68f * s, .015f, i % 2 ? paint.stone : paint.inlay, 5, .36f);
            }
            for (int i = 0; i < 3; ++i) {
                auto a = center + front * .69f + side * (.37f * i) + y * 1.48f;
                r.pole(a, a + front * .54f - y * .71f, .17f * s, 0, Oil, 5);
            }
        } else if (kind == 2) {
            for (int n : { -1, 1 }) {
                auto shoulder = center + side * .57f;
                auto edge = shoulder + side * (n > 0 ? 4.35f : 3.21f) + y * (n > 0 ? 2.75f : -2.89f);
                auto line = (edge - shoulder);
                auto width = normalized(cross(line, South)) * 1.82f * s;
                petal(r, shoulder, edge, width, paint.inlay, .55f);
                r.pole(edge, edge + y * .48f, .18f * s, 0, Turquoise, 5, .62f);
                auto spot = shoulder + line * .61f + front * .32f;
                r.orb(spot, Vec3 { .54f, .62f, .17f } * s, paint.stone, 7, 4, .35f);
                r.orb(spot + front * .13f, Vec3 { .31f, .42f, .11f } * s, iris, 7, 4, .93f);
            }
            auto a = center + y * 1.14f + side * .68f;
            auto b = a + y * 1.56f + side * .63f;
            r.pole(a, b, .19f * s, .053f * s, paint.inlay, 6);
            r.orb(b, Vec3 { .26f, .28f, .22f } * s, flare, 6, 4, .91f);
        } else {
            for (int i = 0; i < 6; ++i) {
                auto a = center - side * .2f - y * (i * .44f) - front * .52f;
                auto edge = a + side * (3.51f - i * i * .059f) + y * (1.54f - i * .29f);
                r.pole(a, edge, .46f * s, .46f * s, i % 2 ? paint.inlay : Ivory, 6, .4f);
                r.orb(edge, Vec3 { .51f, .59f, .52f } * s, paint.stone, 6, 4, .38f);
            }
            auto crown = center + y * 1.24f + side * .91f;
            r.pole(crown, crown + side * .66f + y * 1.74f, .66f * s, .009f, Gold, 5, .56f);
        }
        auto eye = center + side * .94f + y * .26f + front * 1.14f;
        r.orb(eye, Vec3 { .706f, .71f, .37f } * s, Oil, sides, 5, .22f);
        r.orb(eye + front * .21f, Vec3 { .496f, .46f, .31f } * s, iris, sides, 5, .94f);
        r.sparkle(eye + front * .54f, iris, s * 1.27f, 149);
        if (!site.far) {
            r.orb(eye + front * .478f, Vec3 { .114f, .41f, .114f } * s, Oil, 7, 4, .11f);
            r.pole(eye - side * .72f + y * .21f + front * .25f, eye + side * .95f + y * .73f, .18f * s,
                .44f * s, paint.stone, 6, .34f);
        }
    }
    if (kind == 3) jewel(r, center + y * 1.11f, y * 2.34f, .62f * s, Gold);
    float muzzle = kind == 0 ? 1.43f : .48f;
    auto nose = center - y * .64f + front * (.93f + muzzle * .41f);
    r.orb(nose, Vec3 { 1.58f, .76f, .65f + muzzle } * s, paint.inlay, sides, 4, .38f);
    if (kind == 1) r.orb(nose + front, Vec3 { .51f, .24f, .31f } * s, Oil, 7, 3);
    for (int sign : { -1, 1 }) {
        auto a = nose + x * float(sign) + front * (.39f + muzzle * .34f) - y * .37f;
        if (kind != 2)
            r.pole(a, a - y * (kind == 3 ? 1.72f : .92f) + front * .25f, .31f * s, .037f, Ivory, 6, .55f);
        if (kind == 0)
            for (int j = 0; j < 3; ++j) {
                auto fang = nose + front * 1.86f - y * .24f + x * (sign * (.17f + j * .27f));
                r.pole(fang, fang - y * .63f, .165f * s, .013f, Ivory, 5, .49f);
            }
        if (kind == 0)
            r.orb(nose + x * (.47f * sign) + front * 1.46f + y * .43f, Vec3 { .23f, .17f, .38f } * s,
                paint.stone, 6, 3, .24f);
    }
}

void ornaments(const Site& site, Vec3 p, int kind, float height, Color tint)
{
    auto& r = site.r;
    auto top = p + Up * height;
    if (kind == 0) {
        for (int i = 0; i < 6; ++i) {
            auto v = right(i * Pi / 3);
            petal(r, top + v * .45f, top + v * 1.29f - Up * 1.25f, cross(v, Up) * .47f, i % 2 ? Moss : Leaf);
            if (i % 2 && height > 1.8f)
                r.pole(top + v * .97f, top + v * 1.07f - Up * 1.49f, .083f, .047f, Moss, 5);
        }
    } else if (kind == 1) {
        for (int i = 0; i < 5; ++i) {
            auto v = right(i * Pi * .4f);
            auto a = top + v * .42f;
            jewel(r, a, v * .65f + Up * (.77f + .31f * std::sin(site.t * 4 + i)), .17f, Flame, 5);
            float u = std::fmod(site.t * .68f + i * .59f, 1.f);
            r.sparkle(a + v * .49f + Up * (.53f + 2.21f * u), Gold, .26f, int((1 - u) * 225), true);
        }
    } else if (kind == 2) {
        // Crescent of opal lights around the altar flame.
        auto middle = top + Up * .95f;
        for (int i = 0; i < 9; ++i) {
            float a = i * Pi / 6 + site.t * .51f;
            auto q = middle + East * std::cos(a) + Up * std::sin(a);
            float radius = .056f + i * .014f;
            r.orb(q, { radius, radius, radius }, i % 2 ? Aqua : tint, 5, 3, .98f);
        }
    } else {
        for (int i = 0; i < 5; ++i) {
            auto d = right(i * .4f * Pi);
            r.pole(top + d * .66f - Up * .15f, top + d * 1.16f + Up * .74f, .33f, .014f, Gold, 5, .55f);
        }
    }
}

} // namespace
void drawAltar(Raster& r, Vec3 feet, int kind, float t, bool lit)
{
    if (!r.visible(feet + Up * 4, 11)) return;
    kind = std::clamp(kind, 0, 3);
    Site site { r, feet, t };
    auto paint = Shrines[kind];
    if (lit) paint.inlay = mix(paint.inlay, Gold, .49f);
    auto light = lit ? Gold : paint.light;
    auto back = feet - South * 5.53f;
    site.tier(feet, -.47f, .66f, 7.73f, 7.43f, Oil, .26f, 16);
    site.tier(feet, .19f, .066f, 7.27f, 7.23f, paint.stone, .37f, 16);
    site.tier(feet, .25f, .04f, 4.33f, 4.29f, light, .83f, 16);
    site.tier(feet, .29f, .033f, 4.14f, 4.1f, Oil, .39f, 16);
    float h = site.clear(back, 2.43f, 6.2f);
    site.tier(back, .18f, 4.88f * h, 2.51f, 1.94f, paint.stone, .24f, 7);
    site.tier(back, 2.88f * h, .56f * h, 2.31f, 2.39f, paint.inlay, .38f, 7);
    site.tier(back, 3.47f * h, .57f * h, 2.36f, 2.63f, Oil, .24f, 7);
    auto crown = back + Up * 5.9f;
    mask(site, crown, kind, paint, lit);
    for (int sign : { -1, 1 }) {
        for (int i = 0; i < 3; ++i) {
            auto p = feet + East * ((i == 1 ? 6.81f : 5.19f) * sign) + South * ((i - 1) * 4.f);
            float s = site.clear(p, 1.1f, 5.56f);
            float height = (i == 0 ? 4.43f : i == 1 ? 2.82f : 1.63f) * s;
            site.tier(p, .14f, height, 1.19f, .86f, paint.stone, .26f, 5);
            site.tier(p, height, .41f, .93f, 1.08f, paint.inlay, .33f, 5);
            auto flame = p + Up * (height + .41f);
            auto span = Up * (s * (1.61f + .26f * std::sin(t * 2 + i)));
            jewel(r, flame, span, .48f, light, 5);
            if (site.detail && s > .7f) ornaments(site, p, kind, height + .41f, light);
            r.sparkle(flame + span * .52f, light, 1.37f, lit ? 204 : 138, true);
        }
    }
    if (site.far) return;
    for (int i = 0; i < 12; ++i) {
        auto u = right(i * Pi / 6), v = cross(u, Up);
        auto center = feet + Up * .364f + u * 3.38f;
        quad(r, center - u * .53f, center + v * .27f, center + u * .53f, center - v * .27f,
            i % 3 ? paint.inlay : light, .77f);
        if (lit) {
            float angle = i * Pi / 6 + t * .48f;
            float rise = std::fmod(i * .317f + t * .32f, 1.f);
            r.sparkle(feet + right(angle) * 4.15f + Up * (.44f + rise * 5.67f), light, .51f,
                int(212 * (1 - rise)), true);
        }
    }
}

namespace {
// The crest and secondary colour are inherited by the egg and its hatchling.
constexpr std::array<Color, 12> markings { 0x138e6a, 0xfb704a, 0x4f90fb, 0x91365c, 0xff92ba, 0x6337b4,
    0x00a4bb, 0xb94341, 0xd43f84, 0x067889, 0x5145bd, 0xdd7532 };
int hatchRegion(int biome)
{
    return std::clamp(biome, 0, int(FrontierColors.size()) - 1);
}

void shell(const Site& site, Vec3 heart, int region, bool cracked)
{
    auto& r = site.r;
    auto tint = FrontierColors[region];
    auto band = markings[region];
    // The belly is broader than the crown. Alternating rim heights leave
    // the lower half standing in the nest after the egg has opened.
    int sides = site.detail ? 24 : 12;
    auto point = [&](int k, float v, float scale = 1.f) {
        float radius = .973f * (1 - .19f * v) * std::sqrt(std::max(0.f, 1 - v * v));
        return heart + Up * (1.27f * v) + right(k * 2 * Pi / sides) * (scale * radius);
    };
    for (int j = 0; j < sides; ++j) {
        auto rim = [&](int k, float scale = 1.f) { return point(k, k % 2 ? .032f : -.21f, scale); };
        auto a = point(j, -.52f), b = point(j + 1, -.52f);
        quad(r, point(j, -.963f), point(j + 1, -.963f), b, a, band, .52f);
        quad(r, a, b, point(j + 1, -.43f), point(j, -.43f), Sunlight, .76f);
        auto lower = point(j, -.43f), next = point(j + 1, -.43f);
        if (cracked) {
            quad(r, lower, next, rim(j + 1), rim(j), tint, .48f);
            quad(r, rim(j), rim(j + 1), rim(j + 1, .91f), rim(j, .91f), Ivory, .54f);
            quad(r, rim(j, .91f), rim(j + 1, .91f), point(j + 1, -.65f, .88f), point(j, -.65f, .88f),
                mix(band, Ivory, .5f), .28f);
            r.face(point(j, -.65f, .88f), point(j + 1, -.65f, .88f), heart - Up * 1.1f, band, .41f);
            continue;
        }
        auto upper = point(j, .31f), upperNext = point(j + 1, .31f);
        auto top = point(j, .76f), topNext = point(j + 1, .76f);
        auto pearl = mix(tint, Ivory, .76f);
        quad(r, lower, next, upperNext, upper, pearl, .49f);
        quad(r, upper, upperNext, point(j + 1, .39f), point(j, .39f), Sunlight, .76f);
        quad(r, point(j, .39f), point(j + 1, .39f), topNext, top, tint, .58f);
        quad(r, top, topNext, point(j + 1, .94f), point(j, .94f), pearl, .48f);
        r.face(point(j, .94f), point(j + 1, .94f), heart + Up * 1.27f, pearl, .47f);
        if (j % (sides / 8) == 0) {
            auto d = right(j * 2 * Pi / sides);
            auto center = heart + d * .996f - Up * .08f;
            auto x = cross(d, Up) * .26f;
            auto y = Up * .38f;
            quad(r, center + x, center + y, center - x, center - y, band, .69f);
            auto gem = center + d * .02f;
            quad(r, gem + x * .48f, gem + y * .61f, gem - x * .48f, gem - y * .61f, tint, .96f);
            if (site.detail) r.orb(point(j, .612f, 1.006f), { .116f, .134f, .114f }, Sunlight, 6, 3, .88f);
        }
    }
}

void crest(Raster& r, Vec3 head, Vec3 x, Vec3 nose, int region, float t)
{
    auto hue = FrontierColors[region], accent = markings[region];
    auto peak = head + Up * .31f - nose * .092f;
    switch (region) {
    case 0: // Twin jade leaves
    case 7: // Copperwood's autumn sprig
        for (int side : { -1, 1 }) {
            auto tip = peak + x * (.29f * side) - nose * .08f + Up * (side < 0 ? .21f : .3f);
            petal(r, peak, tip, nose * .114f + Up * .041f, side < 0 ? accent : hue, .52f);
        }
        break;
    case 1: // Sunburst
    case 11: // Liongrass
        for (int i = -2; i <= 2; ++i) {
            float angle = i * .57f;
            auto v = Up * std::cos(angle) + x * std::sin(angle);
            petal(r, head + v * .29f - nose * .13f, head + v * .53f - nose * .21f, cross(nose, v) * .109f,
                i % 2 ? accent : hue, .58f);
        }
        break;
    case 2:
    case 3:
    case 10: {
        // Forked frost crystals, curved cinders and a quartz crown.
        for (int sign : { -1, 1 }) {
            auto base = peak + x * (.21f * sign) - Up * .084f;
            auto d = x * (.08f * sign) + Up * .21f - nose * .072f;
            if (region == 3) {
                r.pole(base, base + d, .113f, .073f, accent, 7, .46f);
                r.pole(base + d, base + d + Up * .097f + nose * .048f, .073f, 0, Gold, 6, .75f);
            } else {
                jewel(r, base, d, .088f, hue);
                if (region == 2) jewel(r, base, d * .64f + x * (.13f * sign), .06f, accent);
            }
        }
        if (region == 10) jewel(r, peak, Up * .29f, .099f, accent);
        break;
    }
    case 4:
    case 8: {
        auto flower = peak + x * .19f + nose * .15f - Up * .035f;
        for (int i = 0; i < 6; ++i) {
            Vec3 axis = x * std::cos(i * Pi / 3) + (Up * .73f - nose * .68f) * std::sin(i * Pi / 3);
            petal(r, flower, flower + axis * .21f, cross(Up + nose, axis) * .054f, i % 2 ? Ivory : 0xff83ac,
                .72f);
        }
        r.orb(flower + (Up + nose) * .035f, { .068f, .065f, .065f }, Sunlight, 7, 4, .97f);
        break;
    }
    case 5:
        r.pole(peak, peak + Up * .13f, .085f, .07f, Ivory, 6);
        r.orb(peak + Up * .155f, { .225f, .121f, .225f }, accent, 9, 4, .66f);
        for (int j = 0; j < 5; j++)
            r.orb(
                peak + Up * .23f + right(j * 2 * Pi / 5) * .15f, { .039f, .035f, .039f }, Ivory, 5, 3, .92f);
        break;
    case 6:
    case 9:
        for (int sign : { -1, 1 }) {
            auto base = peak + x * (sign * .146f) - Up * .043f;
            auto tip = base + x * ((.17f + .044f * std::sin(t * 3)) * sign) - nose * .143f + Up * .192f;
            r.pole(base, tip, .033f, .024f, accent, 6, .56f);
            r.orb(tip, { .072f, .072f, .072f }, region == 9 ? Turquoise : 0xff94ad, 7, 4, .96f);
            r.sparkle(tip, hue, .18f, 143);
        }
    }
}
} // namespace

void drawClutch(Raster& r, Vec3 feet, int biome, float t, bool hatched)
{
    if (!r.visible(feet + Up * 1.86f, 2.92f)) return;
    Site site { r, feet, t };
    int region = hatchRegion(biome);
    auto tint = FrontierColors[region], stripe = markings[region];
    site.tier(feet, -.32f, .69f, 1.21f, 1.63f, Timber, .29f, 12);
    site.tier(feet, .3f, .16f, 1.61f, 1.36f, Honey, .36f, 12);
    if (!site.far)
        for (int i = 0; i < 12; ++i) {
            auto axis = right(i * Pi / 6);
            auto x = cross(Up, axis);
            auto root = feet + axis * .66f + Up * .15f;
            auto tip = root + axis * (i % 2 ? 1.17f : .83f) + Up * (i % 2 ? .67f : 1.01f);
            petal(r, root, tip, x * .5f, i % 2 ? stripe : tint, .46f);
            if (site.detail) {
                auto at = feet + axis * 1.13f + Up * .54f;
                r.pole(
                    at - x * .52f, at + x * .52f + Up * .18f, .072f, .097f, i % 2 ? Honey : Timber, 6, .34f);
            }
        }
    auto center = feet + Up * 1.58f;
    shell(site, center, region, hatched);
    if (hatched) {
        if (!site.far)
            for (int j = 0; j < 6; ++j) {
                auto axis = right(j * 2.36f);
                auto side = cross(axis, Up) * .31f;
                auto base = feet + axis * 1.57f + Up * .09f;
                r.face(base - side, base + side, base + axis * .49f + Up * .23f, j % 2 ? Ivory : tint, .47f);
            }
        return;
    }
    // A crown of orbiting pinlights distinguishes a clutch from edible eggs.
    auto halo = center + Up * (1.74f + .106f * std::sin(t * 2.8f));
    if (!site.far)
        for (int j = 0; j < 18; ++j) {
            auto start = halo + right(j * Pi / 9) * .63f;
            auto end = halo + right((j + 1) * Pi / 9) * .63f;
            r.pole(start, end, .034f, .034f, Sunlight, 4, .97f);
            if (j % 3 == 0) r.sparkle(start, Gold, .34f, 157, true);
        }
    r.sparkle(halo, tint, 1.31f, 151, true);
    int n = site.detail ? 17 : 6;
    for (int j = 0; j < n; j++) {
        float h = .5f + .5f * std::sin(t * 1.49f + j * 1.61f);
        auto axis = right(t * (.63f + .036f * j) + 2.4f * j);
        auto at = feet + axis * (1.51f + .27f * std::cos(j * 1.2f)) + Up * (.72f + 2.23f * h);
        r.sparkle(at, j % 2 ? tint : Gold, .31f, 126 + int(h * 107), true);
        if (site.detail) r.orb(at, { .048f, .052f, .048f }, Ivory, 5, 3, .99f);
    }
}

void drawHatchling(Raster& r, Vec3 head, float yaw, int biome, float t)
{
    if (!r.visible(head, 1.83f)) return;
    int region = hatchRegion(biome);
    auto hue = FrontierColors[region], accent = markings[region];
    float gap = distance(r.eye, head);
    bool close = gap < 26;
    auto nose = forward(yaw), x = right(yaw);
    int n = close ? 12 : 7;
    auto body = [&](float u) {
        return head - nose * (1.37f * u) + x * (.31f * u * std::sin(t * 3.71f - u * 6.4f))
            - Up * (.31f * std::sin(Pi * u) + .11f * u * std::sin(t * 4 - u * 4));
    };
    auto previous = head;
    int count = close ? 14 : 7;
    float radius = .197f;
    for (int i = 1; i <= count; i++) {
        float u = float(i) / count;
        auto p = body(u);
        float next = .19f * (1 - u * u) + .022f;
        r.pole(previous, p, radius, next, i % 4 == 0 ? accent : hue, close ? 8 : 5, .51f);
        if (close && i % 3 == 0)
            r.orb(p + Up * (next * .83f), { next * .44f, next * .23f, next * .36f }, Ivory, 6, 3, .58f, yaw);
        previous = p;
        radius = next;
    }
    r.sparkle(previous, hue, .23f, 175, true);
    for (float sign : { -1.f, 1.f }) {
        auto side = x * sign;
        auto shoulder = body(.33f) + side * .12f;
        float flap = .54f + .52f * std::sin(t * 10.6f);
        auto axis = side * std::cos(flap) + Up * std::sin(flap);
        auto wrist = shoulder + axis * .39f + Up * .14f;
        r.pole(shoulder, wrist, .092f, .065f, accent, 6, .51f);
        for (int i = 0; i < 4; ++i) {
            auto root = shoulder + (wrist - shoulder) * (.71f - i * .173f);
            auto tip = wrist + axis * (.49f - .087f * i) - nose * (.21f * i);
            auto spread = nose * .16f + axis * .037f * i;
            petal(r, root, tip, spread, i % 2 ? hue : Ivory, .82f);
            if (!i) r.sparkle(tip, hue, .23f, 159, true);
        }
    }
    r.orb(head, { .43f, .359f, .367f }, hue, n + 2, n / 2 + 1, .49f, yaw);
    auto muzzle = head + nose * .29f - Up * .106f;
    r.orb(muzzle - Up * .092f, { .338f, .12f, .248f }, Ivory, n, n / 2, .62f, yaw);
    r.orb(muzzle, { .377f, .149f, .265f }, hue, n, n / 2, .46f, yaw);
    if (!close) return;
    crest(r, head, x, nose, region, t);
    float blink = t == 0 ? 0 : clamp01((std::cos(t * 1.94f + region + .52f) - .984f) * 63);
    for (float sign : { -1.f, 1.f }) {
        auto side = x * sign;
        auto eye = head + side * .228f + nose * .239f + Up * .069f;
        auto lift = .194f - .174f * blink;
        auto forwardEye = normalized(nose + side * .31f);
        r.orb(eye, { .159f, lift, .153f }, Ivory, n, 6, .64f, yaw);
        r.orb(eye + forwardEye * .05f, { .147f, lift * .95f, .141f }, 0x18132d, n, 6, .19f, yaw);
        if (blink < .6f) {
            auto glint = eye + forwardEye * .17f + Up * .082f - x * .044f;
            r.orb(glint, { .042f, .042f, .042f }, Ivory, 8, 4, 1);
        }
        r.orb(muzzle + nose * .239f + side * .1f + Up * .048f, { .029f, .027f, .032f }, accent, 6, 3, .26f);
        r.orb(head + side * .364f + nose * .218f - Up * .07f, { .058f, .042f, .064f }, 0xff8c9b, 7, 4, .7f);
    }
}
} // namespace snakecraft::wild
