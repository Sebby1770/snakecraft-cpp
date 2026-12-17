#include "SkyBeasts.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Color Sunstone = 0xffb528, Honey = 0xffeb88, IvoryTip = 0xfff8d6;
constexpr Color Obsidian = 0x11112f, InkBlue = 0x211951;
constexpr Color Flame = 0xff3822, Mint = 0x65fff1;

// Emit geometry in creature coordinates. Local +Z is the direction of travel.
struct Rig {
    Raster& r;
    Vec3 origin;
    float yaw, size;
    Vec3 side = right(yaw), front = forward(yaw);
    bool close = distance(r.eye, origin) < 18 * size;
    bool far = distance(r.eye, origin) > 44 * size;

    Vec3 at(float across, float up, float ahead) const
    {
        return origin + size * (side * across + Up * up + front * ahead);
    }
    Vec3 at(Vec3 v) const { return at(v.x, v.y, v.z); }

    void ball(Vec3 pos, Vec3 radii, Color color, float glow = .38f, int detail = 12, float angle = 0) const
    {
        int n = close ? detail : std::min(detail, far ? 5 : 9);
        r.orb(pos, radii * size, color, n, std::max(n / 2, 3), glow, yaw + angle);
    }

    void rod(Vec3 a, Vec3 b, float lower, float upper, Color color, float glow = .47f, int sides = 7) const
    {
        r.pole(a, b, lower * size, upper * size, color, far ? 3 : close ? sides : std::min(5, sides), glow);
    }

    void glint(Vec3 pos, Color color, float radius, int alpha = 180, bool star = false) const
    {
        r.sparkle(pos, color, radius * size, alpha, star);
    }
};

struct Dragon {
    Rig rig;
    float t, fury;
    bool baby;
    float beat = t * (baby ? 5.67f : 3.13f);
    Color hide = baby ? 0xff9132 : 0x283568;
    Color plates = baby ? 0xd4572c : 0x202052;
    Color belly = baby ? 0xffea95 : 0xffca6e;
    Color horns = baby ? 0xffdf93 : Sunstone;
    Color fins = mix(baby ? 0x20e9e6 : 0x49eaff, Flame, fury);

    void wing(float s) const
    {
        auto& r = rig.r;
        float size = rig.size;
        Vec3 front = rig.front;
        bool close = rig.close, far = rig.far;
        // Two hinges drive the stroke. The finger bones flex after the
        // forearm and the membrane cups a little under air resistance.
        float fold = std::sin(beat - .55f);
        Vec3 wrist { 2.67f - .18f * fold, 2.1f + .97f * fold, .94f + .26f * fold };
        Vec3 elbow { 1.56f, 1.25f + .73f * std::sin(beat), -.22f };
        Vec3 shoulder { .46f, .32f, .46f };
        auto at = [&](Vec3 p) { return rig.at(s * p.x, p.y, p.z); };
        constexpr Vec3 tips[] { { 6.19f, 1.17f, -.68f }, { 5.3f, .02f, -1.97f }, { 4.13f, -.61f, -2.96f },
            { 2.78f, -.9f, -3.46f }, { 1.53f, -.67f, -3.34f }, { .32f, .12f, -1.82f } };
        auto rib = [&](int k, float u) {
            Vec3 tip = tips[k];
            float flex = std::sin(beat - 1.25f - k * .135f);
            float span = tip.x / 6;
            tip.x -= (.46f * flex * flex + .16f * flex) * span;
            tip.y += (1.89f * flex + .39f * fold) * span;
            tip.z -= .62f * flex * span;
            float bow = 4 * u * (1 - u);
            auto p = wrist * (1 - u) + tip * u;
            p.y += (.47f + .2f * std::cos(beat - 1.21f)) * span * bow;
            p.z += .32f * bow;
            return p;
        };
        int sections = close ? 11 : far ? 3 : 6;
        int across = close ? 7 : far ? 2 : 4;
        Color rim = mix(0x20eecf, 0xff6922, fury);
        Color sky = mix(0x1a8afb, 0xff2e65, fury);
        Color root = mix(0x432aa2, 0x930e70, fury);
        for (int k = 0; k < 5; ++k) {
            std::array<Vec3, 8> prev;
            prev.fill(at(wrist));
            for (int j = 1; j <= sections; ++j) {
                float u = float(j) / sections;
                Vec3 a = rib(k, u), b = rib(k + 1, u);
                Color tint = u < .56f ? mix(root, sky, u * 1.76f) : mix(sky, rim, 2.27f * (u - .56f));
                Vec3 last, old;
                for (int i = 0; i <= across; ++i) {
                    float v = float(i) / across;
                    float arch = 4 * v * (1 - v);
                    float cut = arch * .188f * u * u * u;
                    Vec3 pos = a * (1 - v) + b * v;
                    pos += (wrist - pos) * cut;
                    pos.z += .16f * u * arch * (1 - .38f * fold);
                    Vec3 world = at(pos);
                    if (i) {
                        Color col = mix(tint, Mint, .14f * arch * (1 - fury));
                        if (j == sections - 1 && close) col = mix(col, IvoryTip, .28f);
                        if (j == sections) col = mix(col, Honey, .61f);
                        r.face(old, world, last, col, .74f);
                        if (j > 1) r.face(old, world, prev[i], mix(col, InkBlue, .06f), .72f);
                        if (j == sections) rig.rod(last, world, .022f, .023f, Honey, .97f, 4);
                    }
                    if (!i || (i == across && k == 4)) {
                        float w = (k == 0 && !i ? .147f : .053f) * (1.1f - u);
                        rig.rod(prev[i], world, w + .008f, w, k == 0 && !i ? hide : InkBlue, .48f, 5);
                        if (j == sections) {
                            rig.glint(world, Honey, .49f, 184, true);
                            rig.rod(world, world + normalized(world - prev[i]) * (.19f * size), .045f, 0,
                                Sunstone, .93f, 5);
                        }
                    }
                    if (close && i == 3 && (j == 4 || j == 8)) {
                        Vec3 star = world + front * (.035f * size);
                        rig.ball(star, { .039f, .039f, .039f }, IvoryTip, 1, 6);
                        rig.glint(star, fins, .29f, 130, true);
                    }
                    last = world;
                    old = prev[i];
                    prev[i] = world;
                }
            }
        }
        auto rootJoint = at(shoulder), hinge = at(elbow), palm = at(wrist);
        auto hip = at(rib(5, 1));
        r.face(rootJoint, hinge, hip, root, .66f);
        r.face(hinge, palm, hip, sky, .55f);
        rig.rod(rootJoint, hinge, .27f, .18f, hide);
        rig.rod(hinge, palm, .189f, .113f, hide);
        rig.ball(hinge, { .192f, .19f, .201f }, plates);
        rig.ball(palm, { .228f, .19f, .218f }, horns, .61f);
        rig.ball(palm + front * (.158f * size), { .134f, .137f, .11f }, fins, .94f);
        auto hook = at(wrist + Vec3 { -.04f, .36f, .14f });
        rig.rod(palm, hook, .148f, .076f, horns, .68f);
        rig.rod(hook, at(wrist + Vec3 { .12f, .66f, .23f }), .081f, 0, IvoryTip, .78f);
        if (!far) rig.glint(palm + front * (.25f * size), fins, .58f, 126, true);
    }

    Vec3 skull() const
    {
        return rig.at(.11f * std::sin(1.6f * t), 1.03f + .12f * std::cos(beat - .66f) + .21f * fury, 2.05f);
    }

    void spine() const
    {
        const auto& g = rig;
        // A single tapered skin flows from the throat to the tail tip.
        // Turning each hoop with the tangent keeps the cross section round.
        struct Joint {
            float z, y, width;
        };
        constexpr Joint joints[] { { 2.13f, 1.1f, .39f }, { 1.85f, .91f, .48f }, { 1.62f, .63f, .46f },
            { 1.39f, .29f, .5f }, { 1.05f, .06f, .63f }, { .62f, -.01f, .77f }, { .07f, -.04f, .82f },
            { -.46f, 0, .76f }, { -.91f, .07f, .65f }, { -1.34f, .15f, .54f }, { -1.74f, .22f, .47f },
            { -2.15f, .25f, .384f }, { -2.55f, .22f, .33f }, { -2.94f, .13f, .29f }, { -3.33f, .05f, .26f },
            { -3.72f, -.09f, .223f }, { -4.11f, -.22f, .19f }, { -4.50f, -.29f, .168f },
            { -4.89f, -.26f, .144f }, { -5.28f, -.03f, .131f }, { -5.65f, .31f, .101f },
            { -5.94f, .64f, .08f }, { -6.21f, .95f, .02f } };
        constexpr int count = int(std::size(joints));
        std::array<Vec3, count> centers;
        for (int j = 0; j < count; ++j) {
            auto [z, y, width] = joints[j];
            float u = clamp01(-z / 6);
            float sway = 1.51f * u * std::sin(1.92f * t - 4.75f * u);
            y += .82f * u * std::cos(beat * .79f - 5.12f * u);
            centers[j] = g.at(sway, y, z) + (skull() - g.at(0, 1.03f, 2.05f)) * clamp01((z - .59f) * .71f);
        }
        std::array<Vec3, 16> prev, lastNormals;
        int sides = g.close ? 16 : 8;
        Vec3 prevTop, prevSide;
        for (int i = 0; i < count; ++i) {
            Vec3 p = centers[i];
            auto dir = normalized(centers[std::max(0, i - 1)] - centers[std::min(count - 1, i + 1)]);
            Vec3 x = normalized(cross(dir, Up)), up = cross(x, dir);
            float radius = g.size * joints[i].width;
            Color scale = i % 2 ? hide : mix(hide, plates, .48f);
            Vec3 old, oldN, first, firstN;
            for (int j = 0; j <= sides; ++j) {
                float a = j * 2 * Pi / sides;
                Vec3 n = up * std::cos(a) + x * std::sin(a);
                Vec3 v = p + n * radius;
                auto index = j % sides;
                if (i && j) {
                    int arc = std::min(j - 1, sides - j);
                    Color col = arc >= sides * 3 / 8 ? (i % 2 ? belly : mix(belly, Sunstone, .33f)) : scale;
                    Color hi = arc == sides / 8 && i % 3 == 0 ? fins : col;
                    g.r.smoothFace(old, prev[index], v, oldN, lastNormals[index], n, hi, .4f);
                    g.r.smoothFace(old, v, first, oldN, n, firstN, col, .4f);
                }
                old = prev[index];
                oldN = lastNormals[index];
                first = v;
                firstN = n;
                if (j != 0) {
                    prev[index] = v;
                    lastNormals[index] = n;
                }
            }
            Vec3 cap = p + up * radius;
            if (i > 1 && i % 2 == 1) {
                auto crest = cap + (up - dir * .87f) * g.size * (.18f + .43f * joints[i].width);
                g.rod(cap - up * radius * .19f, crest, .24f * joints[i].width, .01f, mix(fins, horns, .28f),
                    .76f, 5);
                if (!g.far) g.glint(crest, fins, .19f, 92);
            }
            if (i >= 18) {
                float spread = (i == 20 ? .64f : i == 21 ? .32f : .1f) * g.size;
                if (i > 18) {
                    for (float sign : { -1.f, 1.f }) {
                        auto end = cap + x * (sign * spread);
                        auto start = prevTop + prevSide * sign;
                        g.r.face(cap, end, prevTop, fins, .87f);
                        g.r.face(prevTop, end, start, hide, .76f);
                        g.rod(start, end, .033f, .026f, Sunstone, .92f, 4);
                    }
                }
                prevTop = cap;
                prevSide = x * spread;
            }
        }
        g.glint(centers.back(), fins, .58f, 179, true);
    }

    void paws(float sign) const
    {
        const auto& g = rig;
        for (int rear = 0; rear <= 1; ++rear) {
            float step = .19f * std::sin(beat + .68f * sign + rear * Pi);
            Vec3 root = g.at(.45f * sign, -.14f, rear ? -.93f : .73f);
            Vec3 knee = g.at(.81f * sign, -.53f + step, rear ? -1.45f : .34f);
            Vec3 ankle = g.at(.74f * sign, -.94f + step, rear ? -1.66f : .78f);
            g.ball(root, { .29f, .288f, .34f }, hide, .39f);
            g.rod(root, knee, .27f, .21f, hide);
            g.ball(knee, { .24f, .23f, .24f }, hide);
            if (g.close) {
                auto scale = knee + (g.side * sign * .215f + g.front * .05f) * g.size;
                g.ball(scale, { .044f, .138f, .121f }, horns, .72f);
                g.ball(scale + g.side * (.039f * sign * g.size), { .04f, .092f, .083f }, fins, .94f, 7);
            }
            g.rod(knee, ankle, .228f, .157f, plates);
            g.rod(ankle + (knee - ankle) * .21f, ankle, .184f, .178f, horns, .68f);
            g.ball(ankle - Up * (g.size * .104f), { .23f, .18f, .244f }, hide);
            if (g.far) continue;
            for (int j = -1; j <= 1; ++j) {
                Vec3 base = ankle + g.size * (g.side * (j * .132f) - Up * .18f + g.front * .102f);
                auto tip = base
                    + g.size * (g.front * (rear ? .13f : .208f) - Up * ((j == 0 ? .24f : .17f) - step * .4f));
                g.rod(base, tip, .089f, 0, IvoryTip, .68f, 6);
            }
        }
    }

    void hornsAndEars(const Rig& h, float s) const
    {
        constexpr Vec3 curve[] { { .39f, .49f, -.23f }, { .55f, .76f, -.36f }, { .66f, 1.02f, -.48f },
            { .71f, 1.23f, -.64f }, { .69f, 1.41f, -.85f }, { .63f, 1.58f, -1.12f }, { .59f, 1.76f, -1.26f },
            { .58f, 1.97f, -1.27f } };
        auto joint = [&](int k) {
            Vec3 point = curve[k];
            if (baby) point = curve[0] + (point - curve[0]) * .51f;
            return h.at(s * point.x, point.y, point.z);
        };
        auto radius = [](int k) { return .248f * (1 - k / 7.f); };
        for (int i = 0; i < 7; ++i) {
            auto p = joint(i), q = joint(i + 1);
            Color color = mix(0xf47b17, IvoryTip, .17f * i);
            h.rod(p, q, radius(i), radius(i + 1), color, .72f, 10);
            if (i > 0 && h.close) h.ball(p, Vec3 { 1, 1, 1 } * radius(i), color, .72f, 8);
            if (i < 4)
                h.rod(p, p + (q - p) * .214f, radius(i) * 1.09f, radius(i) * 1.07f, i % 2 ? Sunstone : plates,
                    .72f, 9);
        }
        h.glint(joint(7), Honey, .43f, 205, true);
        for (int j = 0; j < 3; ++j) {
            auto root = h.at(.52f * s, .13f - .155f * j, -.14f);
            auto tip = h.at(s * (1.4f - j * .125f), .54f - .38f * j + .086f * std::sin(beat - j), -.65f);
            h.rod(root, tip, .179f, .014f, j % 2 ? hide : plates, .62f);
            if (!h.far) {
                auto ridge = root + Up * (.11f * h.size) + h.front * (.136f * h.size);
                h.rod(ridge, tip, .071f, .012f, j % 2 ? horns : fins, .79f, 6);
            }
        }
    }

    void eyes(const Rig& h, float s) const
    {
        float a = (baby ? .163f : .295f) * s;
        Vec3 dir = forward(h.yaw + a);
        Vec3 center = h.at(.526f * s, .28f, .403f);
        float blink = std::abs(std::fmod(t + .31f, 5.24f) - 4.12f);
        float opening = .07f + .93f * clamp01(blink * 14 + fury);
        float iris = baby ? .257f : .227f;
        auto eye = [&](float depth, Vec3 size, Color color, float e, int sides) {
            size.y *= opening;
            h.ball(center + dir * (h.size * depth), size, color, e, sides, a);
        };
        eye(0, { .328f, .345f, .271f }, Obsidian, .55f, 18);
        eye(.049f, { .307f, .31f, .242f }, IvoryTip, .68f, 24);
        auto eyeColor = mix(baby ? 0x11cbc2 : Sunstone, Flame, fury);
        eye(.171f, { iris, iris * 1.065f, .164f }, eyeColor, .93f, 24);
        if (!h.far) {
            auto pupil = (baby ? .193f : .141f) - .023f * fury;
            eye(.249f, { pupil, iris * .83f, .117f }, 0x090d25, .75f, 24);
            if (opening > .6f) {
                auto glint = center + h.size * (dir * .351f + Up * .084f - h.side * .038f);
                h.ball(glint, { .062f, .068f, .042f }, 0xffffff, 1, 8);
                h.ball(glint - h.size * (Up * .18f - h.side * .12f), { .031f, .035f, .03f }, IvoryTip, 1, 6);
            }
        }
        if (fury > .01f) h.glint(center + dir * (h.size * .374f), Flame, .81f, int(fury * 188));
        float tilt = baby ? -.047f : .107f + .214f * fury;
        auto brow = h.at(.229f * s, .574f - tilt, .63f);
        auto corner = h.at(.68f * s, .603f, .51f);
        h.rod(brow, corner, .093f, .144f, hide, .44f, 10);
        h.ball(brow, { .095f, .095f, .093f }, hide, .44f);
        h.ball(corner, { .154f, .148f, .143f }, hide, .44f);
        if (!baby)
            h.rod(brow + Up * .07f * h.size, corner + Up * .135f * h.size, .019f, .036f, horns, .88f, 6);
        h.rod(corner, h.at(s * 1.13f, .763f, -.172f), .16f, .012f, plates, .52f, 9);
        h.rod(corner + Up * .116f * h.size, h.at(s * 1.13f, .763f, -.172f), .087f, .009f, horns, .77f, 7);
    }

    void muzzle(const Rig& h) const
    {
        // Each section contains an upper lip and a jaw hinged at the
        // cheek. Tooth roots stay attached even at the widest roar.
        struct Section {
            float z, width, top, seam, chin;
        };
        constexpr Section ribs[] { { .12f, .66f, .24f, -.127f, -.51f }, { .42f, .69f, .18f, -.21f, -.533f },
            { .63f, .597f, .15f, -.245f, -.538f }, { .81f, .557f, .137f, -.259f, -.5f },
            { 1.06f, .54f, .19f, -.25f, -.441f }, { 1.2f, .429f, .153f, -.237f, -.398f },
            { 1.278f, .256f, .101f, -.222f, -.33f }, { 1.31f, 0, .054f, -.219f, -.282f } };
        float gape =
            (baby ? .067f : .108f) + .019f * std::sin(t * 2) + fury * (.6f + .07f * std::sin(beat * 3));
        for (float s : { -1.f, 1.f }) {
            std::array<Vec3, 10> last;
            for (int i = 0; i < int(std::size(ribs)); ++i) {
                auto [z, w, top, seam, chin] = ribs[i];
                float opening = clamp01((z - .305f) / .992f);
                float dz = z - opening * (.053f + gape * .34f);
                float drop = opening * gape;
                auto upper = [&](float x, float u) { return h.at(w * s * x, seam + u * (top - seam), z); };
                auto lower = [&](float x, float u) {
                    return h.at(.963f * w * s * x, seam + u * (chin - seam) - drop, dz);
                };
                std::array<Vec3, 10> rib { upper(0, 1), upper(.558f, .933f), upper(.897f, .74f),
                    upper(1, .33f), upper(.962f, 0), lower(.963f, 0), lower(1, .28f), lower(.914f, .68f),
                    lower(.55f, .93f), lower(0, 1) };
                if (i) {
                    for (int j = 0; j < 9; ++j) {
                        auto col = j < 3 ? hide
                            : j == 3     ? plates
                            : j == 4     ? mix(0x280e31, 0xeb354b, fury)
                                         : belly;
                        float e = j == 4 ? .93f : .47f;
                        h.r.face(rib[j], rib[j + 1], last[j], col, e);
                        h.r.face(last[j], last[j + 1], rib[j + 1], col, e);
                    }
                    if (i >= 3 && i <= 6 && !h.far) {
                        Vec3 base = rib[4] + h.side * (.012f * s * h.size);
                        float tooth = (i == 4 ? .199f : .093f) * (baby ? .68f : 1.f);
                        h.rod(base, base - (Up + h.front * .32f) * (tooth * h.size), .072f, 0, IvoryTip, .86f,
                            7);
                    }
                    if (fury > .15f && i >= 4 && i <= 6) {
                        Vec3 base = rib[5] + h.side * (.017f * s * h.size);
                        h.rod(
                            base, base + (Up + h.front * .15f) * (.146f * h.size), .069f, 0, IvoryTip, .86f);
                    }
                }
                last = rib;
            }
            h.ball(h.at(.26f * s, .13f, 1.129f), { .11f, .068f, .12f }, plates, .52f);
            h.ball(h.at(.26f * s, .158f, 1.162f), { .065f, .044f, .083f }, Obsidian, .85f);
            if (!h.far) {
                for (int i = 0; i < 3; ++i)
                    h.ball(h.at(s * (.603f - .041f * i), -.051f + .048f * (i % 2), .6f + .117f * i),
                        { .048f, .048f, .051f }, i == 1 ? horns : fins, .86f, 7);
            }
        }
        if (fury > .06f) {
            Vec3 fire = h.at(0, -.21f - .455f * gape, 1.39f);
            float power = fury * (.311f + .034f * std::sin(beat * 5));
            h.ball(fire, Vec3 { 1, .92f, 1 } * power, 0xffb71d, .98f);
            h.glint(fire + h.front * (power * h.size), Flame, 1.56f, int(218 * fury));
            h.glint(fire + h.front * (power * h.size), IvoryTip, .81f, int(244 * fury), true);
        }
    }

    void face() const
    {
        Rig h { rig.r, skull(), rig.yaw + .063f * std::sin(t * 1.68f), rig.size * (baby ? 1.21f : 1.f) };
        h.ball(h.origin, { .815f, .719f, .786f }, hide, .39f, 22);
        h.ball(h.at(0, -.223f, .04f), { .673f, .37f, .499f }, belly, .43f, 18);
        muzzle(h);
        for (float sign : { -1.f, 1.f }) {
            hornsAndEars(h, sign);
            eyes(h, sign);
        }
        auto peak = h.at(0, .931f, .197f), gem = h.at(0, .573f, .657f);
        auto bottom = h.at(0, .247f, .696f);
        for (float s : { -1.f, 1.f }) {
            auto edge = h.at(s * .192f, .521f, .582f);
            h.r.face(peak, edge, gem, horns, .81f);
            h.r.face(gem, edge, bottom, Sunstone, .69f);
        }
        h.ball(gem, { .094f, .142f, .08f }, fins, .97f);
        h.glint(gem + h.front * .093f * h.size, fins, .36f, 142, true);
    }
};

struct RaiderModel {
    Rig g;
    float time, fury;
    int kind;
    Color paint = kind == 0 ? 0xff6335 : kind == 1 ? 0x2c8fc4 : 0x9e4bcf;
    Color glass = mix(kind == 0 ? Honey : Mint, 0xff2128, fury);
    Color iron = 0x364269;
    void motor(float s) const
    {
        auto& r = g.r;
        Vec3 socket = g.at(.369f * s, .024f, 0);
        float motion = std::sin(time * 5 + .89f * kind);
        float y = (kind == 1 ? .12f : .247f) + .086f * motion;
        Vec3 center = g.at(.892f * s, y, -.071f);
        auto offset = [&](float x, float height, float z) {
            return center + (g.side * x * s + Up * height + g.front * z) * g.size;
        };
        g.rod(socket, center, .12f, .081f, iron);
        if (kind == 0) {
            // Fabric glider fins and a spinning brass propeller.
            Vec3 tip = offset(.446f, y * .53f, -.34f);
            Vec3 back = offset(.082f, -.12f, -.597f);
            r.face(socket, center, back, paint, .71f);
            r.face(center, tip, back, Honey, .76f);
            g.rod(center, tip, .067f, .017f, paint);
            auto nose = offset(0, 0, .275f);
            g.rod(offset(0, 0, -.191f), nose, .165f, .113f, Sunstone);
            auto u = Up * std::cos(time * 31) + g.side * std::sin(time * 31);
            g.rod(nose - u * (.376f * g.size), nose + u * (.376f * g.size), .041f, .041f, Obsidian);
            g.ball(nose, { .086f, .086f, .081f }, iron);
        } else if (kind == 1) {
            // The gunner retracts both barrels as the capacitors charge.
            auto port = offset(0, 0, .579f - .12f * fury);
            g.rod(offset(0, 0, -.441f), center, .18f, .246f, paint);
            g.rod(center, port, .26f, .184f, iron);
            g.rod(center, offset(0, 0, .092f), .268f, .262f, Sunstone);
            g.rod(port, port - g.front * .114f * g.size, .221f, .219f, paint);
            g.rod(port, port + g.front * .026f * g.size, .138f, .144f, Obsidian);
            g.ball(port + g.front * .038f * g.size, { .091f, .091f, .023f }, glass, 1);
            g.glint(port + g.front * .068f * g.size, glass, .46f, int(108 + 126 * fury));
        } else {
            Vec3 arm = offset(.14f, -.47f, .24f);
            g.rod(center, arm, .112f, .069f, iron);
            g.ball(arm, { .157f, .138f, .166f }, Sunstone, .7f);
            // Paired cutlasses angle forward for a lunge.
            Vec3 blade = Up * std::cos(fury) + g.front * std::sin(fury);
            Vec3 tip = arm + (blade + g.side * (.48f * s)) * g.size;
            Vec3 guard = arm + (blade * .56f + g.side * (.091f * s)) * g.size;
            r.face(arm, tip, guard, Mint, .86f);
            g.rod(arm, tip, .073f, .01f, IvoryTip, .92f, 5);
            g.glint(tip, glass, .217f, 132, true);
        }
        auto rear = offset(0, 0, -.429f);
        g.rod(center, rear, .128f, .09f, iron);
        g.rod(rear, offset(0, 0, -.72f - .148f * motion), .086f, 0, glass, .99f, 5);
        g.glint(rear, glass, .48f, 162);
    }

    void face() const
    {
        g.ball(g.origin, { .571f, .524f, .533f }, paint, .57f, 14);
        g.ball(g.at(0, -.045f, .218f), { .524f, .402f, .405f }, Obsidian, .41f, 14);
        float brim = kind == 2 ? .63f : .39f;
        g.rod(g.at(0, .241f, 0), g.at(0, .341f, 0), brim, brim, kind == 2 ? Sunstone : iron, .58f, 12);
        if (kind == 2) {
            g.rod(g.at(0, .34f, 0), g.at(0, .67f, 0), .52f, .447f, Obsidian, .43f, 10);
            g.rod(g.at(0, .57f, 0), g.at(0, .65f, 0), .486f, .522f, Sunstone, .72f, 10);
            g.ball(g.at(0, .51f, .486f), { .113f, .137f, .078f }, IvoryTip, .87f);
        } else {
            g.rod(g.at(0, .324f, 0), g.at(0, .393f, 0), .437f, .4f, 0xd61942, .62f, 10);
        }
        for (float s : { -1.f, 1.f }) {
            auto eye = g.at(.221f * s, .051f, .568f);
            g.rod(eye - g.side * (s * .137f * g.size),
                eye + (Up * .092f + g.side * s * .089f - g.front * .065f) * g.size, .076f, .089f, glass, .98f,
                7);
            g.glint(eye + g.front * .085f * g.size, glass, .441f, int(79 + 168 * fury));
            if (kind == 2) {
                auto tip = g.at(.826f * s, .71f, .23f);
                g.r.face(g.at(0, .342f, .6f), tip, g.at(.52f * s, .316f, 0), Obsidian, .65f);
                g.rod(g.at(0, .342f, .6f), tip, .037f, .025f, Sunstone, .82f);
                g.ball(g.at(.043f * s, .528f, .555f), { .029f, .042f, .026f }, Obsidian, .88f, 6);
            }
            if (!g.far) {
                g.rod(g.at(0, -.219f, .582f), g.at(.237f * s, -.142f, .55f), .036f, .017f, IvoryTip, .76f);
                g.rod(
                    g.at(.168f * s, -.153f, .567f), g.at(.162f * s, -.267f, .556f), .041f, 0, IvoryTip, .86f);
                Vec3 start = g.at(.066f * s, .295f, -.431f);
                Vec3 tip = g.at(.49f * s, .43f + .146f * std::sin(time * 7 + 2 * s), -1.18f);
                g.r.face(start, tip, start + Up * .228f * g.size, 0xf82446, .67f);
            }
            motor(s);
        }
    }
};
} // namespace

void skyDragon(Raster& r, Vec3 p, float yaw, float size, float time, float fury, bool friendly)
{
    if (size <= 0 || !r.visible(p, size * 7.2f)) return;
    Dragon d { { r, p, yaw, size }, time, clamp01(fury), friendly };
    d.spine();
    for (float sign : { -1.f, 1.f }) {
        d.wing(sign);
        d.paws(sign);
    }
    d.face();
}

void skyRaider(Raster& r, Vec3 p, float yaw, float size, float time, float fury, int kind)
{
    if (size <= 0 || !r.visible(p, size * 1.68f)) return;
    RaiderModel { { r, p, yaw, size }, time, clamp01(fury), std::clamp(kind, 0, 2) }.face();
}

} // namespace snakecraft::wild
