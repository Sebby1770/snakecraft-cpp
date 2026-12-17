#include "SkyTown.hpp"
#include "SkyMap.hpp"

namespace snakecraft::wild {
namespace {
constexpr Vec3 East { 1, 0, 0 }, South { 0, 0, 1 };
constexpr Color Timber = 0x723649, Marble = 0xffecbb, SlateBlue = 0x32365d, Copper = 0xd66832,
                HarborBlue = 0x2467ac;
constexpr Vec3 Sites[] = { { -8, 0, -6 }, { -11, 0, 1 }, { -7, 0, 8 }, { 8, 0, -6 }, { 11, 0, 1 },
    { 7, 0, 8 } };
constexpr Color Flags[] { 0xf5374d, 0xff9e14, 0xe43a95, 0x39e2ee, 0x954ade, 0xfcbd38 };

struct Village {
    Raster& r;
    float time;
    Vec3 player;
    bool near;

    float clearance(Vec3 p, float radius, float h) const
    {
        Vec3 d = player - r.eye;
        Vec3 flat { d.x, 0, d.z };
        float t = clamp01(dot(flat, p - r.eye) / std::max(.01f, dot(flat, flat)));
        auto v = r.eye + d * t - p;
        float gap = std::max(std::hypot(v.x, v.z) - radius, std::max(v.y - h, -v.y));
        float u = clamp01((gap - .27f) * .53f);
        return .04f + .96f * u * u * (3 - 2 * u);
    }

    // Turned walls and layered, gold-edged eaves share a common vertical axis.
    void drum(Vec3 p, float width, float height, Color c, int sides = 10, float emission = .13f) const
    {
        r.pole(p, p + Up * height, width, width, c, sides, emission);
    }
    void pennant(Vec3 p, float k, Color c) const
    {
        r.pole(p, p + Up * k, .042f * k, .032f * k, Timber, 4);
        r.orb(p + Up * k, Vec3 { .082f, .082f, .082f } * k, Gold, 6, 3, .79f);
        auto a = p + Up * (k * .94f), b = a - Up * .51f * k;
        auto m = a + (East * .52f + South * (.151f * std::sin(time * 2.75f + p.z))) * k;
        auto n = m - Up * .33f * k;
        auto tip = a + (East * .97f + South * (.13f * std::cos(time * 3 + p.z)) - Up * .29f) * k;
        r.face(a, b, m, c, .42f);
        r.face(m, b, n, c, .27f);
        r.face(m, n, tip, c, .36f);
    }
    void roof(Vec3 p, float width, float h, Color c) const
    {
        auto high = p + Up * h;
        auto mid = p + Up * (h * .34f);
        drum(p - Up * (width * .086f), width, width * .086f, Timber);
        drum(p, width, width * .041f, Gold, 10, .48f);
        r.pole(p + Up * .041f * width, mid, width, width * .56f, c, 10, .17f);
        r.pole(mid, high, width * .615f, .05f * width, mix(c, 0xffecdd, .1f), 10, .14f);
        r.orb(high, Vec3 { .094f, .117f, .094f } * width, Gold, 7, 4, .56f);
    }
    void windows(Vec3 p, float width, float h, int count = 8) const
    {
        if (!near) return;
        for (int i = 0; i < count; ++i) {
            float a = 2 * Pi * i / count;
            auto at = p + forward(a) * width;
            if (dot(forward(a), r.eye - p) < 0) continue;
            r.orb(at, Vec3 { .31f, .48f, .115f } * h, Timber, 7, 4, .14f, a);
            r.orb(at + forward(a) * h * .068f, Vec3 { .224f, .381f, .096f } * h, 0xffcf52, 7, 4, .9f, a);
            r.pole(at - right(a) * h * .33f + forward(a) * h * .17f,
                at + right(a) * h * .33f + forward(a) * h * .17f, .038f * h, .038f * h, Timber, 4);
            if (r.darkness > .28f) r.sparkle(at + forward(a) * .19f, Gold, h * .79f, 133);
        }
    }
    void headquarters(Vec3 p, float k) const
    {
        if (!r.visible(p + Up * 6, 8)) return;
        for (int sign : { -1, 1 }) {
            auto base = p + East * (sign * 2.15f * k);
            drum(base, 1.34f * k, 3.29f * k, 0xffd48a);
            drum(base, 1.4f * k, .43f * k, SlateBlue);
            windows(base + Up * (1.97f * k), 1.32f * k, .98f * k);
            roof(base + Up * (3.28f * k), 1.75f * k, 2.19f * k, 0xe83744);
            pennant(base + Up * (5.4f * k), 1.25f * k, 0x35dfdb);
        }
        drum(p, 2.29f * k, .41f * k, SlateBlue);
        drum(p + Up * .4f * k, 2.f * k, 3.42f * k, Marble);
        drum(p + Up * 2.54f * k, 2.1f * k, .14f * k, Timber);
        roof(p + Up * 3.6f * k, 2.62f * k, 2.7f * k, 0x0944a9);
        auto tower = p + Up * 4.37f * k;
        drum(tower, 1.39f * k, 2.94f * k, Marble);
        drum(tower + Up * .96f * k, 1.56f * k, .17f * k, Gold);
        roof(tower + Up * 2.93f * k, 1.84f * k, 3.36f * k, 0xdf194c);
        pennant(tower + Up * 6.36f * k, 1.66f * k, 0xffc21b);
        if (!near) return;
        // Working clock and a sealed envelope above the arch identify the post office.
        auto clock = tower + (Up * 1.79f + South * 1.4f) * k;
        r.pole(clock - South * .13f * k, clock, .99f * k, .9f * k, Timber, 16);
        r.pole(clock, clock + South * .109f * k, .907f * k, .79f * k, Gold, 16, .54f);
        clock += South * .124f * k;
        r.pole(clock - South * .023f * k, clock, .73f * k, .73f * k, Ivory, 16, .7f);
        for (int i = 0; i < 12; ++i) {
            float a = i * Pi / 6;
            auto notch = clock + (East * std::sin(a) + Up * std::cos(a)) * .606f * k;
            r.orb(notch, Vec3 { .047f, .052f, .045f } * k, SlateBlue, 5, 3);
        }
        for (int i : { 0, 1 }) {
            float a = i ? time * .38f : time * .03166f + 1.5f;
            auto d = Up * std::cos(a) + East * std::sin(a);
            r.pole(clock, clock + d * k * (i ? .55f : .37f), .066f * k, .04f * k, 0x161539, 6);
        }
        auto gate = p + (South * 1.91f + Up * .96f) * k;
        r.orb(gate, { k, 1.37f * k, .24f * k }, Timber, 9, 5);
        r.orb(gate + South * .128f * k, { .83f * k, 1.19f * k, .25f * k }, HarborBlue, 9, 5);
        auto mail = gate + (South * .22f + Up * 2.14f) * k;
        auto w = East * .71f * k, h = Up * .38f * k;
        r.face(mail - w - h, mail + w - h, mail + w + h, Ivory, .68f);
        r.face(mail - w - h, mail + w + h, mail - w + h, Marble, .68f);
        for (int s : { -1, 1 })
            r.pole(mail + w * s + h, mail, .04f * k, .04f * k, Copper, 5);
        r.orb(mail, { .136f * k, .136f * k, .1f * k }, 0xe61131, 7, 4, .49f);
        for (int i = 0; i < 5; ++i)
            r.pole(p + South * (2.3f + .26f * i) * k - East * 1.33f * k,
                p + South * (2.3f + .26f * i) * k + East * 1.33f * k, (.33f - .036f * i) * k,
                (.33f - .036f * i) * k, 0xad92a1, 5);
    }

    void forge(Vec3 p, float k, bool grand) const
    {
        drum(p, 2.03f * k, 2.65f * k, 0xbd4535);
        roof(p + Up * (2.59f * k), 2.42f * k, 1.46f * k, SlateBlue);
        auto mouth = p + (South * 1.89f + Up * .85f) * k;
        r.orb(mouth, Vec3 { 1.15f, 1.53f, .29f } * k, SlateBlue, 10, 5);
        r.orb(mouth + South * .19f * k, Vec3 { .93f, 1.3f, .26f } * k, Ink, 9, 5);
        for (int i = -2; i <= 2; ++i) {
            auto a = mouth + (East * (.31f * i) + South * .41f - Up * .39f) * k;
            r.pole(a, a + Up * k * (.9f + .33f * std::sin(5 * time + i)), k * .24f, 0,
                i % 2 ? Gold : 0xfe5313, 5, .99f);
        }
        r.sparkle(mouth + South * .46f * k, 0xff7629, k * 1.83f, 185);
        for (int i = 0; i < 1 + int(grand); ++i) {
            auto chimney = p + (East * (i ? 1.22f : -1.22f) - South * .61f) * k;
            float h = i ? 4.36f : 5.68f;
            r.pole(chimney, chimney + Up * k * h, .83f * k, .56f * k, 0x954546, 6);
            auto end = chimney + Up * k * h;
            drum(end - Up * .46f * k, .7f * k, .46f * k, SlateBlue, 7);
            drum(end - Up * .21f * k, .73f * k, .085f * k, Gold, 7, .6f);
            if (near)
                for (int j = 0; j < 5; ++j) {
                    float f = std::fmod(j * .2f + time * .46f + i * .5f, 1.f);
                    auto smoke = end + (Up * f * 3 + East * (f * f * 1.6f)) * k;
                    float w = k * .47f * (1 - f);
                    r.orb(smoke, { w, w, w }, mix(0xceabb0, Ivory, f), 6, 3);
                }
        }
    }

    void mill(Vec3 p, float k, bool grand) const
    {
        r.pole(p, p + Up * 4.36f * k, 1.84f * k, 1.08f * k, Marble, 9);
        windows(p + Up * 1.45f * k, 1.59f * k, .93f * k);
        roof(p + Up * 4.36f * k, 1.61f * k, 2.12f * k, grand ? 0x006ab7 : 0xd43239);
        auto forwardDir = forward(2.28f), x = right(2.28f);
        auto hub = p + (Up * 3.88f + forwardDir * 1.95f) * k;
        r.pole(hub - forwardDir * 1.42f * k, hub, .21f * k, .25f * k, Timber, 6);
        for (int i = 0; i < 4; ++i) {
            float a = i * Pi * .5f + time * (grand ? 1.22f : .86f);
            auto axis = (Up * std::cos(a) + x * std::sin(a)) * k;
            auto side = (Up * std::sin(a) - x * std::cos(a)) * k;
            auto tip = hub + axis * 3.49f;
            r.pole(hub, tip, .11f * k, .068f * k, Timber, 5);
            auto cloth = [&](float u, float v, Color c) {
                auto lo = hub + axis * u, hi = hub + axis * v;
                auto a = lo + side * (.38f + .15f * u), b = hi + side * (.38f + .15f * v);
                r.face(lo, a, b, c, .46f);
                r.face(lo, b, hi, c, .42f);
            };
            cloth(.75f, 2.68f, 0xfffae0);
            cloth(2.68f, 3.21f, grand ? 0xfd3c56 : 0xf38b27);
            cloth(3.21f, 3.48f, Ivory);
        }
        r.orb(hub, Vec3 { .41f, .41f, .41f } * k, Gold, 9, 5, .56f);
    }

    void orchard(Vec3 p, float k, bool grand) const
    {
        for (int i = 0; i < (grand ? 5 : 3); ++i) {
            float a = i * 2 * Pi / (grand ? 5 : 3);
            auto base = p + forward(a) * 1.59f * k;
            auto top = base + Up * (i % 2 ? 2.48f : 2.94f) * k;
            r.pole(base, top, .29f * k, .17f * k, Timber, 6);
            r.orb(top, Vec3 { 1.43f, 1.58f, 1.33f } * k, i % 2 ? 0x329d49 : 0x70c32c, 8, 5, .17f);
            if (near)
                for (int j = 0; j < 8; ++j) {
                    auto pos = top + (forward(j * Pi / 4) * 1.24f + Up * .57f * std::sin(j * 5.f)) * k;
                    r.orb(pos, Vec3 { .25f, .28f, .26f } * k, grand ? Gold : 0xff202c, 7, 4, .46f);
                }
        }
    }

    void observatory(Vec3 p, float k, bool grand) const
    {
        drum(p, k * 1.94f, k * 2.92f, Marble);
        windows(p + Up * 1.81f * k, 1.94f * k, k);
        auto dome = p + Up * (2.92f * k);
        r.orb(dome, Vec3 { 2.1f, 2.36f, 2.1f } * k, grand ? 0x6533ca : 0x1064b2, 12, 8, .19f);
        drum(dome, 2.18f * k, .31f * k, Gold, 12, .39f);
        auto dir = normalized(forward(2.39f + std::sin(.36f * time) * .49f) + Up * 1.33f);
        auto tip = dome + dir * 4.02f * k;
        r.pole(dome, tip, .48f * k, .75f * k, 0xcd663c, 9);
        for (int j = 0; j < 3; ++j) {
            auto p = tip - dir * (j * .73f + .21f) * k;
            r.pole(p, p + dir * .22f * k, .85f * k, .85f * k, Gold, 9, .4f);
        }
        r.pole(tip, tip + dir * .038f * k, .68f * k, .68f * k, 0x15ffff, 9, .78f);
        r.sparkle(tip, Aqua, k * 1.62f, 135, true);
        if (grand)
            for (int i = 0; i < 7; ++i) {
                float a = i * .898f + time * .7f;
                auto q = dome + forward(a) * 2.45f * k + Up * (1 + .64f * std::sin(a)) * k;
                r.orb(q, { .18f * k, .18f * k, .18f * k }, i % 2 ? Aqua : Gold, 6, 3, .88f);
            }
    }

    void roost(Vec3 p, float k, bool grand) const
    {
        r.pole(p, p + Up * 2.33f * k, 1.49f * k, 1.21f * k, 0x733c7f, 8);
        auto nest = p + Up * 2.26f * k;
        for (int i = 0; i < 3; ++i) {
            auto pos = nest + Up * i * .26f * k;
            r.pole(pos, pos + Up * .27f * k, (1.39f + .28f * i) * k, (1.68f + .28f * i) * k,
                i % 2 ? Copper : Gold, 10);
        }
        for (int j = 0; j < (grand ? 3 : 1); ++j) {
            auto eye = nest + forward(j * 2.09f) * k * (grand ? .86f : 0.f) + Up * 1.35f * k;
            r.orb(eye, Vec3 { .76f, 1.18f, .76f } * k, j ? 0xff9d72 : 0x48fff1, 10, 6, .38f);
            if (near)
                for (int i = 0; i < 9; ++i) {
                    auto spot = eye + (forward(i * 2.4f) * .68f + Up * std::sin(i) * .38f) * k;
                    r.orb(spot, { .135f * k, .156f * k, .135f * k }, 0x7736ac, 5, 3, .58f);
                }
        }
    }

    void lighthouse(Vec3 p, float k, bool grand) const
    {
        for (int i = 0; i < 5; ++i) {
            auto a = p + Up * 1.18f * i * k;
            r.pole(a, a + Up * 1.18f * k, (1.46f - .134f * i) * k, (1.46f - .134f * (i + 1)) * k,
                i % 2 ? 0xeb253d : Ivory, 9);
        }
        auto lantern = p + Up * (5.9f * k);
        drum(lantern, k * 1.28f, .27f * k, SlateBlue);
        drum(lantern + Up * .28f * k, .77f * k, 1.18f * k, 0xffff9d, 8, .97f);
        roof(lantern + Up * 1.53f * k, k * 1.18f, 1.05f * k, 0x285b9d);
        auto beam = lantern + Up * .83f * k;
        r.sparkle(beam, Gold, 2.1f * k, 171, true);
        for (int sign : { -1, 1 }) {
            if (sign < 0 && !grand) continue;
            auto d = forward(time * .87f) * sign;
            for (int j = 0; j < 16; ++j)
                r.sparkle(beam + d * ((1 + j * .61f) * k), 0xffeca5, (.62f + .065f * j) * k, 132 - 8 * j);
        }
    }

    void dock(Vec3 port) const
    {
        Vec3 p = port + Vec3 { -23.4f, 3.8f + .28f * std::sin(1.21f * time), 1 };
        if (!r.visible(p + Up * 4, 11)) return;
        float k = clearance(p, 4.6f, 12);
        if (k < .11f) return;
        for (int j = 0; j < 9; ++j) {
            auto a = port + Vec3 { -17.8f - j * .52f, .08f, 1 };
            r.pole(a - South * 1.43f, a + South * 1.43f, .35f, .35f, j % 2 ? 0x955044 : 0xb47346, 4);
        }
        Vec3 balloon = p + Up * 6.9f * k;
        r.orb(p, Vec3 { 1.88f, 1.16f, 3.72f } * k, Timber, 10, 6);
        r.orb(p + Up * .42f * k, Vec3 { 1.94f, .65f, 3.77f } * k, Gold, 10, 4, .38f);
        r.orb(p + Up * .79f * k, Vec3 { 1.87f, .54f, 3.75f } * k, 0x3760a9, 10, 5);
        if (near) {
            auto cabin = p + Up * 1.03f * k;
            drum(cabin, 1.2f * k, 1.08f * k, HarborBlue, 8);
            windows(cabin + Up * .57f * k, 1.18f * k, .84f * k);
            roof(cabin + Up * 1.05f * k, 1.46f * k, .81f * k, 0xf13831);
            for (int j = -2; j <= 2; ++j)
                for (int sign : { -1, 1 }) {
                    auto port = p + South * j * 1.1f * k + East * (1.84f - .14f * j * j) * sign * k;
                    r.orb(port, { .11f * k, .18f * k, .18f * k }, 0xffc65b, 6, 3, .76f);
                }
        }
        for (int s : { -1, 1 })
            for (int d : { -1, 1 }) {
                auto foot = p + (East * 1.35f * s + South * 1.98f * d) * k;
                r.pole(foot, balloon + (East * 2.6f * s + South * 2.43f * d) * k, .062f * k, .062f * k,
                    Timber, 4);
            }
        constexpr int n = 16;
        for (int j = 0; j < n; ++j) {
            auto at = [&](int i, float h) {
                float a = i * (2 * Pi / n);
                float wide = std::sqrt(std::max(0.f, 1 - h * h));
                return balloon
                    + Vec3 { 3.46f * wide * std::cos(a), 3.51f * h, 5.22f * wide * std::sin(a) } * k;
            };
            auto stripe = [&](float lo, float hi, Color c) {
                auto a = at(j, lo), b = at(j + 1, lo), d = at(j, hi), e = at(j + 1, hi);
                r.face(a, b, d, c, .24f);
                r.face(d, b, e, c, .23f);
            };
            for (int d : { 1, -1 }) {
                stripe(.1f * d, .51f * d, j % 2 ? 0xf7333c : 0xffc840);
                stripe(.51f * d, .78f * d, j % 2 ? 0xe3354d : 0xffde72);
                stripe(.78f * d, .95f * d, 0xeb3a49);
                stripe(.95f * d, 1.f * d, Gold);
                stripe(0, .1f * d, 0x21519f);
            }
        }
        pennant(balloon + Up * 3.5f * k, k * 1.8f, 0xe82c49);
        auto shaft = p + South * k * 3.7f;
        for (int j = 0; j < 3; ++j) {
            float a = time * 4 + j * 2 * Pi / 3;
            r.pole(shaft, shaft + (East * std::cos(a) + Up * std::sin(a)) * 1.66f * k, .16f * k, .28f * k,
                0xc06724, 6);
        }
    }

    void street(Vec3 home) const
    {
        if (!near || r.eye.y < home.y) return;
        if (distance(r.eye, home) < 50) {
            // Six short paths and a compass rose give the plaza a sense of scale.
            for (auto site : Sites) {
                auto d = normalized(site);
                auto v = normalized(cross(d, Up));
                for (float z = 7.12f; z < length(site) - 2.42f; z += .51f) {
                    auto m = home + d * z + Up * .034f;
                    auto a = m - v * .68f, b = m + v * .68f;
                    r.face(a, b, a + d * .45f, 0xf2c176, .12f);
                    r.face(a + d * .45f, b, b + d * .45f, 0xe4ac67, .12f);
                }
            }
            auto hub = home + Up * .037f;
            for (int j = 0; j < 16; ++j) {
                float a = j * Pi / 8;
                auto tip = hub + forward(a) * (j % 4 == 0 ? 4.f : j % 2 == 0 ? 2.92f : 1.45f);
                auto left = hub + forward(a - Pi / 16) * 1.29f;
                auto right = hub + forward(a + Pi / 16) * 1.29f;
                r.face(hub, tip, left, 0xf4dd8c, .12f);
                r.face(hub, tip, right, 0xdca463, .12f);
            }
            drum(hub, .81f, .032f, 0x517464, 16);
            drum(hub + Up * .032f, .54f, .015f, 0x91d6d4, 16);
        }
        for (int i = 0; i < 44; ++i) {
            auto a = forward(i * Pi / 22), b = forward((i + 1) * Pi / 22);
            auto mid = home + Up * .046f;
            for (int j = 0; j < 2; ++j) {
                auto v = mid + a * (5.52f + j * .91f), w = mid + b * (5.52f + j * .91f);
                auto x = v + a * .91f, y = w + b * .91f;
                auto c = (i + j) % 2 ? 0xf5c378 : 0xe7ac68;
                r.face(v, w, x, c);
                r.face(x, w, y, c);
            }
        }
    }

    void district(int index, int level, Vec3 p) const
    {
        if (!r.visible(p + Up * 4, 7)) return;
        if (near) {
            r.disc(p + Up * .075f, 3.1f, 2.71f, 0x162439, 105);
            drum(p, 2.85f, .11f, 0x8e6251);
            drum(p + Up * .11f, 2.68f, .073f, 0xe7b16c);
        }
        float k = clearance(p, 2.72f, 9);
        if (!level) {
            if (near)
                for (int i = 0; i < 4; ++i) {
                    auto at = p + forward(.785f + i * Pi / 2) * 2.58f;
                    drum(at, .145f, k * .76f, Timber, 5);
                    drum(at + Up * .76f * k, .163f, .13f * k, Flags[index], 5, .34f);
                }
            return;
        }
        bool grand = level == 2;
        if (!grand) k *= .81f;
        if (k < .08f) return;
        switch (index) {
        case 0:
            forge(p, k, grand);
            break;
        case 1:
            mill(p, k, grand);
            break;
        case 2:
            orchard(p, k, grand);
            break;
        case 3:
            observatory(p, k, grand);
            break;
        case 4:
            roost(p, k, grand);
            break;
        case 5:
            lighthouse(p, k, grand);
            break;
        }
        if (grand) pennant(p + East * 2.43f, k * 2.39f, Flags[index]);
    }

    void festival(Vec3 center, int i) const
    {
        float angle = i * Pi * .25f;
        auto p = center + forward(angle) * 14.62f;
        float k = clearance(p, 2.6f, 4.8f);
        auto dir = right(angle);
        Vec3 h = Up * 4.15f * k;
        auto side = dir * 2.36f;
        for (int j : { -1, 1 }) {
            auto foot = p + side * j;
            r.pole(foot, foot + h, .095f, .065f, Timber, 4);
            r.orb(foot + h, { .21f, .24f, .21f }, Gold, 6, 4, .73f);
        }
        for (int j = 0; j < 7; ++j) {
            auto at = [&](int n) {
                float u = (n - 3.5f) / 3.5f;
                return p + side * u + h - Up * (.73f * (1 - u * u) * k);
            };
            auto a = at(j), b = at(j + 1);
            r.pole(a, b, .041f, .041f, Timber, 4);
            r.face(a, b, (a + b) * .5f - Up * .81f * k + South * (.29f * std::sin(j + time * 3)),
                Flags[(i + j) % 6], .52f);
        }
    }
};
}

void drawTown(Raster& r, float time, Vec3 player, const std::array<int, 6>& levels, unsigned freed)
{
    Vec3 home = Isles.front().pos;
    if (!r.visible(home, 31)) return;
    Village town { r, time, player, distance(r.eye, home) < 65 };
    auto hall = home - South * 8.5f;
    town.street(home);
    town.headquarters(hall, town.clearance(hall, 3.65f, 11));
    town.dock(home);
    for (int i = 0; i < 6; ++i)
        town.district(i, levels[i], home + Sites[i]);
    if (town.near)
        for (int i = 1; i <= 8; ++i)
            if (freed & (1u << i)) town.festival(home, i);
}
}
