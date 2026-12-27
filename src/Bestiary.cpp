#include "Bestiary.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Vec3 Across { 1, 0, 0 }, Nose { 0, 0, 1 };
constexpr Color Obsidian = 0x18142b, IvoryFur = 0xffefc6, Pearl = 0xfffef4, Ember = 0xff4827,
                Citrus = 0xffca39;

enum Species { Hare, Boar, Stag, Wolf, Scorpion, Toad, Gator, Tiger, Moth, Cobra };

struct Coat {
    Color hide, dark, mane, belly, eye;
};
constexpr Coat coats[] { { 0xffaf2a, 0x81311f, 0xffff88, 0xffefa4, 0x45e8cc },
    { 0xa44a36, 0x481f32, 0xff8843, 0xfda76f, 0xffd940 },
    { 0xea7940, 0x79303a, 0xffdb76, 0xfff6c3, 0x24daca },
    { 0x48669c, 0x211c47, 0x7fd5f7, 0xe5feff, 0xff5833 },
    { 0x6c2883, 0x241444, 0xec3788, 0xefa3fb, 0xafff35 },
    { 0x49bf58, 0x065c59, 0xf6c648, 0xffed96, 0xff4d37 },
    { 0x226c64, 0x142941, 0x64dc99, 0xe3c269, 0xff6021 },
    { 0xff6825, 0x421632, 0xffc232, 0xfff8cc, 0x69ffef },
    { 0x653ab1, 0x211453, 0x6ee7ff, 0xfff9d6, 0xffe452 },
    { 0xe6d5b9, 0x231333, 0xfaad37, 0xfff1cf, 0xff284a } };

// Local pose coordinates use +Z along the creature's nose, with ten units
// to a body length. The same points drive the skeleton and surface markings.
struct WildModel {
    Raster& r;
    Vec3 feet;
    float yaw, unit;
    Species kind;
    float t, alert, hurt;
    Coat c = coats[kind];
    Vec3 x = right(yaw), z = forward(yaw);
    float dist = distance(feet, r.eye) / unit;
    bool close = dist < 59, far = dist > 147;
    Color signal = mix(c.eye, 0xff203b, alert);
    Vec3 world(Vec3 p) const { return feet + (x * p.x + Up * p.y + z * p.z) * unit; }
    Color shade(Color col) const { return hurt > 0 ? mix(col, 0xfff3df, .79f * hurt) : col; }
    void bead(Vec3 p, Vec3 span, Color col, float emit = .32f, float turn = 0, int quality = 12) const
    {
        int n = far ? 5 : close ? quality : std::min(8, quality);
        r.orb(world(p), span * unit, shade(col), n, std::max(3, n / 2), emit, yaw + turn);
    }
    void ball(Vec3 p, float radius, Color col, float emit = .33f) const
    {
        bead(p, { radius, radius, radius }, col, emit, 0, 10);
    }
    void bone(Vec3 a, Vec3 b, float start, float end, Color col, float emit = .36f) const
    {
        r.pole(world(a), world(b), start * unit, end * unit, shade(col), close ? 7 : far ? 4 : 5, emit);
    }
    void glow(Vec3 p, float size, Color col, int brightness = 143, bool star = false) const
    {
        if (!far) r.sparkle(world(p), col, size * unit, brightness, star);
    }
    void facet(Vec3 a, Vec3 b, Vec3 d, Color ca, Color cb, Color cd, float emit = .45f) const
    {
        r.tintedFace(world(a), world(b), world(d), shade(ca), shade(cb), shade(cd), emit);
    }
    // A folded kite with an accent ridge. The reverse is also visible.
    void leaf(Vec3 base, Vec3 tip, Vec3 spread, Vec3 raised, Color low, Color high, float emit = .45f) const
    {
        Vec3 p = base + (tip - base) * .39f, ridge = p + raised;
        Color middle = mix(low, high, .56f);
        for (float s : { -1.f, 1.f }) {
            Vec3 edge = p + spread * s;
            Color rim = mix(low, high, s > 0 ? .33f : .15f);
            facet(base, edge, ridge, low, rim, middle, emit);
            facet(tip, edge, ridge, high, rim, middle, emit);
            if (!far) facet(tip, edge, base, high, rim, low, emit);
        }
    }
    void eye(Vec3 p, float h, float s, float angle, bool angry) const
    {
        Vec3 out { std::sin(angle) * s, 0, std::cos(angle) };
        Vec3 side { std::cos(angle) * s, 0, -std::sin(angle) };
        auto lens = [&](float at, float width, float height, float depth, Color col, float light) {
            bead(p + out * (at * h), Vec3 { width, height, depth } * h, col, light, angle * s, 14);
        };
        lens(0, .91f, 1.06f, .52f, Obsidian, .29f);
        lens(.23f, .8f, .94f, .49f, signal, .86f);
        if (!far) {
            lens(.49f, angry ? .39f : .61f, .79f, .37f, Obsidian, .12f);
            ball(p + (out * .79f + Up * .42f - side * .19f) * h, h * .225f, Pearl, 1);
            if (close) ball(p + (out * .78f - Up * .36f + side * .23f) * h, h * .096f, Pearl, 1);
        }
        if (angry) {
            auto brow = p + (Up * .72f + out * .39f) * h;
            bone(brow - (side * .72f + Up * .34f) * h, brow + (side * 1.09f + Up * .32f) * h, .28f * h,
                .14f * h, c.dark);
            if (alert > .05f) glow(p + out * h, 1.95f * h, signal, int(231 * alert), alert > .89f);
        }
    }
    void fire(Vec3 root, float height, float seed) const
    {
        float beat = t * 8 + seed;
        Vec3 tip = root
            + Vec3 {
                  .13f * std::cos(beat), .85f + .18f * std::sin(beat), -.44f - .24f * std::cos(.65f * beat)
              } * height;
        leaf(root, tip, Across * .22f * height, Nose * .19f * height, 0xff2024, 0xffcb25, .93f);
        leaf(root, tip, Nose * .19f * height, Across * .16f * height, 0xff5026, 0xff9a15, .94f);
        if (!far) {
            leaf(root + Nose * .09f * height, root + (tip - root) * .69f + Nose * (.19f * height),
                Across * .126f * height, Nose * .15f * height, Citrus, 0xfff3a0, 1);
            glow(root + (tip - root) * .5f, .8f * height, Ember, 152);
        }
    }
    void ear(Vec3 root, float s, float length, float spread, float lean) const
    {
        auto tip = root + Vec3 { s * spread, length, lean };
        Vec3 width = Vec3 { 1, 0, -s * .22f } * (kind == Hare ? .68f : .63f);
        leaf(root, tip, width, Nose * .38f, c.hide, c.dark);
        if (!far) {
            Vec3 mark = root + Nose * .31f;
            leaf(mark, mark + (tip - root) * .77f, width * .62f, Nose * .19f, 0xb44754, 0xffac87, .56f);
        }
    }
    void antler(Vec3 root, float s) const
    {
        Vec3 a = root + Vec3 { .58f * s, 1.19f, -.59f }, b = a + Vec3 { .98f * s, .78f, -.38f },
             d = b + Vec3 { .36f * s, .97f, .19f };
        bone(root, a, .18f, .15f, c.dark);
        bone(a, b, .17f, .13f, c.mane);
        bone(b, d, .14f, .012f, IvoryFur);
        bone(a, a + Vec3 { -.16f * s, 1.18f, .26f }, .13f, 0, c.mane);
        bone(b, b + Vec3 { .67f * s, .56f, -.75f }, .12f, 0, c.mane);
        glow(d, .38f, 0xffed7d, 187, true);
        if (!far) leaf(b, b + Vec3 { .62f * s, .05f, .77f }, Up * .24f, Nose * .18f, 0x319347, 0xc2ff65);
    }
    void leg(float s, float end, float step, float lift, float hipY) const
    {
        bool front = end > 0, small = kind == Hare, slim = kind == Stag;
        float width = (slim ? .31f : kind == Tiger ? .56f : .45f) * (small && !front ? 1.37f : 1);
        float spread = small ? 1.09f : slim ? .69f : 1;
        Vec3 hip { s * spread, hipY, front ? 1.27f : -1.63f };
        Vec3 foot { s * (spread + .085f), width * .56f + lift, hip.z + step + (small ? .67f : .19f) };
        Vec3 knee = hip + (foot - hip) * .48f + Nose * (front ? -.43f : small ? .73f : .59f);
        Vec3 heel = hip + (foot - hip) * .78f - Nose * (front ? .1f : .43f);
        bone(hip, knee, width * 1.39f, width * .79f, c.hide);
        bone(knee, heel, width * .8f, width * .6f, c.hide);
        if (!far) {
            ball(knee, width * .82f, c.hide);
            ball(heel, width * .6f, c.dark);
        }
        bone(heel, foot, width * .62f, width * .55f, c.dark);
        bool hoof = kind == Boar || slim;
        bead(foot, { width, width * .63f, width * (small ? 1.74f : 1.18f) }, hoof ? Obsidian : c.belly);
        if (close && !hoof && !small)
            for (float j : { -.5f, .5f }) {
                auto toe = foot + Vec3 { j, -.17f, .6f } * width;
                bone(toe, toe + Nose * (width * .79f), width * .23f, 0, kind == Tiger ? Citrus : Obsidian);
            }
    }
    void quadruped() const
    {
        bool hare = kind == Hare, deer = kind == Stag, boar = kind == Boar, cat = kind == Tiger;
        float beat = t * (hare ? 8.4f : boar ? 6.3f : cat ? 4.8f : 7.2f);
        float leap = hare ? 1.21f * std::max(0.f, std::sin(beat)) : 0;
        float hipY = (deer ? 4.f
                             : hare ? 1.81f
                             : boar ? 2.29f
                                    : 2.85f)
            + .13f * std::cos(beat * 2) + leap - .54f * alert;
        Vec3 core = Up * hipY;
        float girth = hare ? 1.7f : deer ? 1.16f : boar ? 1.79f : cat ? 1.4f : 1.25f;
        float depth = hare ? 2.55f : boar ? 3.18f : 2.79f;
        float height = deer ? 1.34f : boar ? 1.89f : 1.47f;
        bead(core - Nose * .25f, { girth, height, depth }, c.hide, .27f, 0, 18);
        bead(core - Up * (height * .31f), { girth * .86f, height * .77f, depth * .86f }, c.belly);
        if (!far) bead(core - Nose * 1.6f, { girth * .89f, height * .95f, 1.55f }, c.hide);
        for (float s : { -1.f, 1.f }) {
            for (float end : { -1.f, 1.f }) {
                float step = hare ? .74f * std::cos(beat) * end : .86f * std::sin(beat) * s * end;
                float lift = leap + (hare ? .2f : .48f * std::max(0.f, -std::cos(beat) * s * end));
                leg(s, end, step, lift, hipY);
            }
            if (deer || hare) {
                if (!far)
                    for (int j = 0; j < 6; ++j) {
                        float phase = 1.3f + j * .22f;
                        float h = j % 2 ? .34f : .58f;
                        float x = std::sin(phase) * std::sqrt(1 - h * h);
                        float z = std::cos(phase) * std::sqrt(1 - h * h);
                        ball(core + Vec3 { girth * x * s, h * height, depth * z - .25f },
                            j % 2 ? .123f : .17f, c.belly, .53f);
                    }
            } else if (!boar) {
                for (int j = 0; j < 4; ++j) {
                    float z = -1.62f + .83f * j;
                    float x = girth * std::sqrt(1 - (z + .25f) * (z + .25f) / (depth * depth));
                    Vec3 a = core + Vec3 { x * .4f * s, 1.42f, z - .49f },
                         b = core + Vec3 { x * .93f * s, .69f, z };
                    Vec3 tip = core + Vec3 { x * 1.04f * s, -.26f, z - .17f };
                    if (cat) {
                        bone(a, b, .23f, .16f, c.dark);
                        bone(b, tip, .19f, 0, c.dark);
                    } else if (!far)
                        leaf(b, tip - Nose * .65f, Nose * .31f, Across * (.16f * s), c.hide, c.mane);
                }
            }
        }
        Vec3 rear = core - Nose * (depth - .2f) + Up * .49f;
        if (hare)
            ball(rear - Nose * .63f, .9f, Pearl);
        else if (deer)
            leaf(rear, rear - Up * 1.25f - Nose * .85f, Across * .39f, -Nose * .23f, c.hide, Pearl);
        else if (boar) {
            auto prev = rear;
            for (int j = 1; j <= 8; ++j) {
                float a = j * .89f;
                auto p = rear + Vec3 { .34f * (1 - std::cos(a)), .34f * std::sin(a), -.15f * j };
                bone(prev, p, .11f, .093f, 0xf89678);
                prev = p;
            }
        } else {
            Vec3 prev = rear;
            for (int j = 1; j <= 8; ++j) {
                float u = .125f * j;
                auto p = rear
                    + Vec3 { 1.46f * u * std::sin(beat * .7f - u * 3),
                          1.28f * std::sin(4 * u) * .57f + (cat ? 1.57f : -1.05f) * u, -2.68f * u };
                float w = cat ? .22f : .36f + .36f * std::sin(Pi * u);
                bone(prev, p, w, j == 8 && !cat ? 0 : w,
                    cat ? (j % 2 ? c.dark : c.hide)
                        : j > 5 ? c.belly
                                : c.hide);
                prev = p;
            }
            if (cat) fire(prev, 1.88f + alert, .81f);
        }

        Vec3 neck = core + Nose * (hare ? 1.3f : 1.63f) + Up * .34f;
        Vec3 skull = core
            + Vec3 { .072f * std::sin(beat),
                  deer       ? 2.68f
                      : hare ? 1.62f
                      : boar ? .16f
                             : 1.12f,
                  hare       ? 1.94f
                      : boar ? 2.74f
                             : 2.59f };
        skull += Up * (.12f * std::cos(beat) - .34f * alert) + Nose * (.24f * alert);
        bone(neck, skull, boar ? 1.72f : deer ? 1.12f : 1.33f, deer ? .81f : 1.15f, c.hide);
        if (deer) bone(neck + Nose * .55f, skull + Nose * .28f, .66f, .56f, c.belly);
        if (boar || cat)
            for (int j = 0; j < 7; ++j) {
                auto p = core + Vec3 { 0, 1.29f - std::abs(j - 3) * .09f, 2.29f - .63f * j };
                if (cat)
                    fire(p, 1.99f + .39f * std::sin(j * 1.55f) + alert, j * .91f);
                else
                    leaf(p, p + Vec3 { 0, 1.82f, -.92f }, Across * .48f, Nose * .65f, c.dark, c.mane);
            }
        float w = deer ? 1.18f : hare ? 1.94f : boar ? 1.81f : 1.64f;
        bead(skull, { w, w * .88f, w * .9f }, c.hide, .32f, 0, 20);
        Vec3 muzzle = skull + Vec3 { 0, -.38f, w * .82f };
        if (boar) {
            bead(muzzle, { 1.1f, .86f, .72f }, 0xf48175);
            for (float s : { -1.f, 1.f }) {
                bead(muzzle + Vec3 { s * .38f, .035f, .63f }, { .21f, .31f, .09f }, c.dark);
                auto jaw = muzzle + Vec3 { .76f * s, -.49f, -.07f }, tip = jaw + Vec3 { .9f * s, .49f, .12f };
                bone(jaw, tip, .31f, .17f, IvoryFur);
                bone(tip, tip + Vec3 { -.1f * s, .72f, .15f }, .19f, 0, Pearl);
            }
        } else {
            float length = hare ? .27f : cat ? .62f : deer ? .81f : .68f;
            bead(muzzle + Nose * .17f, { deer ? .61f : .89f, .66f, length }, c.belly);
            if (!far)
                for (float s : { -1.f, 1.f })
                    bead(muzzle + Vec3 { s * (hare ? .49f : .39f), -.11f, length * .59f },
                        { hare ? .64f : .43f, .43f, .4f }, c.belly);
            bead(muzzle + Vec3 { 0, .22f, length + .18f }, { hare ? .27f : .44f, hare ? .19f : .29f, .28f },
                hare ? 0xe85168 : Obsidian);
            if (!deer && !hare) {
                Vec3 jaw = muzzle + Nose * .12f - Up * (.47f + .23f * alert);
                bead(jaw, { .76f, .31f, length * .96f }, 0x4e1931);
                bead(jaw - Up * .18f, { .69f, .23f, length * .83f }, c.belly);
                for (float s : { -1.f, 1.f }) {
                    auto tooth = jaw + Vec3 { .64f * s, .45f, length * .56f };
                    bone(tooth, tooth - Up * (cat ? 1.05f : .57f), cat ? .19f : .12f, 0, Pearl, .54f);
                }
            }
        }
        for (float s : { -1.f, 1.f }) {
            auto root = skull + Vec3 { w * .49f * s, w * .44f, -.36f };
            if (cat) {
                ball(root + Vec3 { .38f * s, .52f, 0 }, .61f, c.dark);
                ball(root + Vec3 { .38f * s, .52f, .18f }, .43f, 0xff9261);
            } else if (hare)
                ear(root, s, 3.95f + .28f * std::sin(beat + .7f * s), .86f + .32f * std::cos(beat + s),
                    -.71f - .63f * std::cos(beat));
            else if (deer) {
                ear(root, s, 1.05f, 1.54f, -.29f);
                antler(root + Up * .2f, s);
            } else
                ear(root, s, boar ? 1.41f : 2.14f, boar ? 1.06f : .64f, boar ? -1.13f : -.19f);

            if (!boar && !deer && !hare) {
                for (int j = 0; j < 3; ++j) {
                    auto cheek = skull + Vec3 { 1.12f * s, .73f - .6f * j, .03f };
                    auto tip = cheek + Vec3 { 1.04f * s, -.55f - j * .26f, -.81f };
                    leaf(cheek, tip, Up * .52f, Nose * .69f, c.hide, cat ? c.mane : c.belly);
                    if (cat) fire(tip, 1.4f + alert, s * j * .72f);
                }
                if (cat) {
                    Vec3 a = skull + Vec3 { .84f * s, 1.2f, .26f };
                    bone(a, a + Vec3 { -.42f * s, -.57f, .95f }, .24f, .04f, c.dark);
                    bone(skull + Vec3 { 1.54f * s, -.15f, .31f }, skull + Vec3 { s, -.41f, 1.08f }, .16f, 0,
                        c.dark);
                }
            }
            eye(skull + Vec3 { w * .615f * s, w * .079f, w * .637f }, w * (hare ? .372f : .315f), s, .68f,
                !deer && !hare);
        }
    }
    void scorpion() const
    {
        float beat = t * 6;
        Vec3 centre = Up * (1.43f + .11f * std::sin(beat));
        bead(centre - Nose * .58f, { 1.64f, 1.01f, 2.85f }, c.dark);
        for (int i = 0; i < 5; ++i) {
            float u = i * .25f;
            Vec3 shell = centre + Vec3 { 0, .18f, -2.56f + 3.49f * u };
            float radius = 1.26f + .48f * std::sin(u * Pi);
            bead(shell, { radius, .93f, .79f }, c.hide);
            if (!far) bone(shell + Up * .93f, shell + Up * 1.16f - Nose * .49f, .23f, .03f, c.mane);
        }
        Vec3 head = centre + Nose * 1.7f;
        bead(head, { 1.44f, 1.05f, 1.36f }, c.hide);
        for (float s : { -1.f, 1.f }) {
            eye(head + Vec3 { s * .73f, .3f, 1.02f }, .49f, s, .55f, true);
            for (int j = 0; j < 4; ++j) {
                Vec3 p = centre + Vec3 { s, .11f, .78f - j * .86f };
                float stride = std::sin(beat + Pi * j) * s;
                Vec3 joint = p + Vec3 { 1.48f * s, .83f, .46f - .33f * j };
                Vec3 tap = joint + Vec3 { 1.14f * s, 0, .46f - .32f * j + stride * .63f };
                tap.y = .36f * std::max(0.f, std::cos(beat + Pi * j) * s);
                bone(p, joint, .33f, .24f, c.dark);
                bone(joint, tap, .28f, .015f, c.hide);
                if (!far) ball(joint, .31f, c.mane);
            }
            Vec3 shoulder = head + Vec3 { 1.04f * s, -.12f, .39f };
            Vec3 elbow = shoulder + Vec3 { 1.55f * s, -.41f, .31f };
            Vec3 claw = elbow + Vec3 { .31f * s, .91f + .33f * std::cos(beat + s) + 1.51f * alert, 1.45f };
            bone(shoulder, elbow, .51f, .36f, c.dark);
            bone(elbow, claw, .39f, .58f, c.mane);
            bead(claw, { .97f, .74f, 1.03f }, c.hide);
            for (float side : { -1.f, 1.f }) {
                float width = .84f + .23f * std::cos(beat + s * 2) + alert * .35f;
                auto bend = claw + Vec3 { width * side, .09f, 1.09f };
                auto tip = claw + Vec3 { .12f * side + alert * .68f * side, .33f, 2.02f };
                bone(claw + Across * (.46f * side), bend, .52f, .33f, c.mane);
                bone(bend, tip, .36f, .02f, c.belly);
            }
            bone(head + Vec3 { s * .39f, -.24f, .82f }, head + Vec3 { s * .26f, -.74f, 1.52f }, .25f, .01f,
                c.mane);
        }
        Vec3 tail = centre - Nose * 2.54f;
        for (int j = 1; j <= 8; ++j) {
            float u = j * .125f;
            float a = (3.86f + .31f * alert) * u;
            Vec3 next = centre
                + Vec3 { u * 1.35f * std::sin(beat * .56f - 1.82f * u),
                      2.67f * (1 - std::cos(a)) + .94f * alert * u,
                      -2.54f - 2.64f * std::sin(a) + 2.24f * alert * u * u };
            bone(tail, next, .51f, .6f, c.dark);
            ball(tail + (next - tail) * .48f, .66f, c.hide);
            if (!far) bone(next - (next - tail) * .12f, next, .62f, .61f, c.mane);
            tail = next;
        }
        ball(tail, .79f, c.mane);
        auto tip = tail + Vec3 { 0, -1.63f, .74f };
        bone(tail, tip, .58f, 0, signal, .85f);
        glow(tip, 1.f + alert, signal, 204, true);
    }
    // The toad's back legs tuck against the belly during the airborne phase.
    void toad() const
    {
        float beat = t * 4.1f;
        float jump = std::max(0.f, std::sin(beat)) * (1 - alert);
        float breath = .54f + .34f * std::sin(beat * 1.5f) + .86f * alert;
        Vec3 core = Up * (2.19f + jump * 2.33f - .78f * alert);
        bead(core, { 3.02f, 1.99f, 3.46f }, c.hide, .31f, 0, 16);
        Vec3 jaw = core + Nose * 1.57f;
        bead(jaw - Up * .86f, { 2.59f, .76f, 2.29f }, c.belly);
        bead(jaw - Up * .47f, { 2.81f, .56f, 2.39f }, c.dark);
        bead(jaw + Up * .36f, { 2.98f, 1.46f, 2.48f }, c.hide, .34f, 0, 18);
        bead(jaw + Up * (-1.05f + breath * .18f) + Nose * 1.75f,
            { 1.22f + .62f * breath, .56f + .37f * breath, .54f + .39f * breath }, c.mane, .66f);
        for (float s : { -1.f, 1.f }) {
            Vec3 brow = jaw + Vec3 { 1.68f * s, 1.16f, .58f };
            ball(brow, 1.36f, c.hide);
            eye(brow + Vec3 { .32f * s, .13f, .99f }, .97f, s, .3f, true);
            leaf(brow + Up * .77f, brow + Vec3 { .74f * s, 2.57f, -.49f }, Across * .77f, Nose * .56f, c.hide,
                Citrus);
            Vec3 nostril = jaw + Vec3 { s * .67f, .84f, 2.19f };
            ball(nostril, .17f, c.dark);
            for (int j = 0; j < 3; ++j) {
                Vec3 tip = core + Vec3 { (.64f + .58f * j) * s, 1.83f - j * .25f, -1.31f - .22f * j };
                ball(tip, .28f, c.mane);
            }
            Vec3 hip = core + Vec3 { 2.36f * s, -.34f, -1.79f };
            Vec3 knee = hip + Vec3 { 1.17f * s, -.33f, 1.72f };
            Vec3 heel = hip + Vec3 { 1.39f * s, -1.07f, -1.89f };
            bead(hip, { 1.46f, 1.4f, 2.25f }, c.dark, .3f, .39f * s);
            bone(knee, heel, .74f, .52f, c.hide);
            for (int j = 0; j < 2; ++j) {
                Vec3 base = j ? heel : core + Vec3 { 2.49f * s, -.11f, .7f };
                Vec3 foot = base + Vec3 { .57f * s, .34f, j ? .69f : 1.43f };
                foot.y = .26f + 1.19f * jump;
                bone(base, foot, .67f, .34f, c.hide);
                for (int toe = -1; toe <= 1; ++toe) {
                    Vec3 end = foot + Vec3 { .68f * toe, -.066f, 1.39f - .35f * std::abs(toe) };
                    bone(foot, end, .19f, .117f, c.belly);
                    ball(end, .217f, c.mane);
                }
            }
        }
        if (alert > .04f) {
            auto start = jaw + Vec3 { 0, -.49f, 2.f };
            auto tip = start + Vec3 { .51f * std::sin(beat), .16f, 3.47f * alert };
            bone(start, tip, .32f, .18f, 0xff4274);
            ball(tip, .33f, 0xffadb7);
            glow(tip, 1.27f, Ember, int(219 * alert), true);
        }
    }
    void gator() const
    {
        float beat = 3.37f * t;
        Vec3 middle = Up * (1.13f + .09f * std::sin(beat));
        bead(middle - Nose * .28f, { 1.72f, 1.07f, 2.76f }, c.hide, .31f, 0, 16);
        bead(middle - Nose * .24f - Up * .31f, { 1.61f, .88f, 2.62f }, c.belly);
        auto prev = middle - Nose * 1.91f;
        for (int j = 1; j <= 8; ++j) {
            float u = j * .125f, w = 1.02f * (1 - u);
            auto next = middle + Vec3 { 1.93f * u * std::sin(beat - u * 2), -.38f * u, -1.91f - u * 3.87f };
            bone(prev, next, w + .196f, w + .04f, c.hide);
            bone(next + Up * (w * .86f), next - Nose * .32f + Up * (w * 1.5f + .31f), .23f, 0, c.mane);
            prev = next;
        }
        Vec3 head = middle + Nose * 1.94f + Up * (.19f + .61f * alert);
        bead(head, { 1.53f, 1.06f, 1.49f }, c.hide);
        float gape = .25f + alert * .83f + .088f * std::cos(beat);
        Vec3 jaw = head + Vec3 { 0, -.42f - gape * .69f, 1.28f };
        bead(jaw, { 1.13f, .36f, 1.82f }, c.belly);
        bead(jaw + Up * .13f, { 1.08f, .29f, 1.78f }, 0x732343);
        Vec3 snout = head + Nose * 1.36f + Up * .21f;
        bead(snout, { 1.23f, .61f, 1.85f }, c.hide);
        for (float s : { -1.f, 1.f }) {
            auto brow = head + Vec3 { .98f * s, .56f, .56f };
            ball(brow, .69f, c.hide);
            eye(brow + Vec3 { .33f * s, .16f, .39f }, .41f, s, .72f, true);
            bone(brow + Up * .37f, brow + Vec3 { .44f * s, 1.18f, -.82f }, .4f, 0, c.mane);
            auto nose = snout + Vec3 { .47f * s, .31f, 1.36f };
            ball(nose, .25f, c.dark);
            for (int j = 0; j < 7; ++j) {
                float a = .18f + j * .28f;
                auto point = snout + Vec3 { 1.11f * s * std::sin(a), -.12f, 1.75f * std::cos(a) };
                bone(point, point - Up * (j % 2 ? .47f : .7f), .14f, 0, Pearl, .56f);
                if (!far) {
                    auto p = point - Up * (.56f + .69f * gape) + Nose * .13f;
                    bone(p, p + Up * .46f, .102f, 0, IvoryFur);
                }
            }
            for (float dir : { -1.f, 1.f }) {
                float step = std::sin(beat * 2) * s * dir;
                Vec3 hip = middle + Vec3 { 1.08f * s, 0, 1.25f * dir - .23f };
                Vec3 joint = hip + Vec3 { .93f * s, -.19f, -.52f * dir };
                Vec3 foot = hip + Vec3 { 1.13f * s, 0, .34f * step };
                foot.y = .21f + .21f * std::max(0.f, std::cos(beat * 2) * s * dir);
                bone(hip, joint, .61f, .52f, c.hide);
                bone(joint, foot, .49f, .32f, c.dark);
                bead(foot, { .48f, .26f, .57f }, c.hide);
                if (!far)
                    for (int k = -1; k <= 1; ++k) {
                        auto toe = foot + Across * (.21f * k);
                        bone(toe, toe + Vec3 { .11f * k, -.06f, .78f }, .13f, 0, c.belly);
                    }
            }
            for (int j = 0; j < 6; ++j) {
                float a = j * Pi / 7 + .42f;
                auto base = middle + Vec3 { .67f * s, .83f * std::sin(a), 2.51f * std::cos(a) - .32f };
                auto tip = base + Vec3 { .39f * s, .87f + .72f * std::sin(a), -.63f };
                leaf(base, tip, Nose * .49f, Across * (s * .46f), c.mane, Citrus, .59f);
                if (!far) ball(base, .35f, c.dark);
            }
        }
    }
    // Each pair of wing lobes pivots at the thorax. Veins, jewel spots,
    // edge scallops and trailing streamers share the wing's local frame.
    void mothWing(Vec3 p, float s, float beat, bool hind) const
    {
        float flap = .33f + .49f * std::sin(beat - (hind ? .81f : 0.f)) + .48f * alert;
        Vec3 span { std::cos(flap) * s, std::sin(flap) * .27f, -std::sin(flap) };
        Vec3 vertical { 0, .965f, .263f };
        auto normal = normalized(cross(span, vertical)) * s;
        auto wing = [&](float u, float v) {
            return p + span * u + vertical * v + normal * (.08f * std::sin(beat + u) + .051f * u);
        };
        auto outline = [&](float a) {
            float radial = 1 + .07f * std::sin(5 * Pi * a);
            if (hind)
                return wing(.7f + 2.75f * std::sin(2.34f * a), .42f - 3.38f * std::cos(1.47f * a) * radial);
            float crown = std::sin(2.08f * a);
            return wing(4.81f * (1 - .91f * a * a) * radial, 2.97f * crown - .42f + .71f * std::sin(a * Pi));
        };
        int count = far ? 6 : 18;
        Vec3 core = wing(.21f, 0);
        for (int j = 0; j < count; ++j) {
            Vec3 a = outline(float(j) / count), b = outline(float(j + 1) / count);
            auto innerA = core + (a - core) * .86f, innerB = core + (b - core) * .86f;
            auto glowColor = hind ? 0xdc7cf8 : c.mane;
            Color pigment = j % 3 == 2 ? mix(c.hide, glowColor, .61f) : glowColor;
            facet(core, innerA, innerB, c.dark, pigment, glowColor, .74f);
            facet(a, b, innerB, c.dark, c.dark, c.hide, .64f);
            facet(a, innerB, innerA, c.dark, c.hide, c.hide, .64f);
            if (!far) {
                bone(a, b, .04f, .04f, c.mane, .93f);
                if (!(j % 3)) {
                    bone(core + normal * .045f, innerA, .044f, .014f, c.dark);
                    ball(a, .092f, IvoryFur, .9f);
                    glow(a, .34f, c.mane, 165, true);
                }
            }
        }
        // A pair of eclipsed golden discs on both sides of each upper wing.
        Vec3 focus = hind ? wing(1.96f, -1.37f) : wing(2.61f, 1.36f);
        auto spot = [&](Vec3 center, float radius, Color col) {
            int n = far ? 7 : 18;
            Vec3 prev = center + span * radius;
            for (int j = 1; j <= n; ++j) {
                auto a = j * 2 * Pi / n;
                Vec3 next = center + (span * std::cos(a) + vertical * std::sin(a)) * radius;
                facet(center, prev, next, col, col, col, .85f);
                prev = next;
            }
        };
        for (float dir : { -1.f, 1.f }) {
            auto v = normal * dir;
            float scale = hind ? .68f : 1;
            spot(focus + v * .21f, .86f * scale, c.dark);
            spot(focus + v * .24f, .67f * scale, Citrus);
            spot(focus + v * .27f + (span + vertical) * (.068f * scale), .54f * scale, c.dark);
            if (!far) spot(focus + v * .3f + (span + vertical) * (.17f * scale), .19f * scale, Pearl);
        }
        if (hind) {
            Vec3 prev = outline(.34f);
            auto anchor = prev;
            for (int j = 1; j <= 9; ++j) {
                float u = float(j) / 9;
                Vec3 next = anchor + Vec3 { .49f * s * std::sin(beat - u * 4), -2.04f, -1.73f } * u;
                bone(prev, next, .152f - .097f * u, .15f - .097f * u, c.mane, .77f);
                prev = next;
            }
            ball(prev, .144f, c.eye, .95f);
            glow(prev, .52f, Citrus, 183, true);
        }
    }
    void moth() const
    {
        float beat = t * 4.37f;
        Vec3 core = Up * (5.48f + .49f * std::sin(beat) - .96f * alert);
        for (int j = 0; j < 5; ++j) {
            float u = float(j) / 4;
            bead(core - Up * (u * 2.34f) - Nose * (u * 1.41f), { .71f - .34f * u, .67f, .84f - .36f * u },
                j % 2 ? c.belly : c.hide);
        }
        Vec3 head = core + Up * .66f + Nose * .73f;
        ball(core + Nose * .16f, 1.03f, c.belly);
        ball(head, 1.19f, c.hide);
        for (float s : { -1.f, 1.f }) {
            mothWing(core, s, beat, true);
            mothWing(core, s, beat, false);
            eye(head + Vec3 { .56f * s, .09f, .86f }, .57f, s, .44f, false);
            Vec3 prev = head + Vec3 { .36f * s, .88f, 0 };
            for (int j = 0; j < 5; ++j) {
                auto u = .2f * (j + 1);
                Vec3 next = head
                    + Vec3 { (.36f + u * (1.11f + .17f * std::cos(beat))) * s,
                          .88f + 1.7f * std::sin(u * 1.67f), .08f + .19f * u };
                bone(prev, next, .08f, .069f, c.dark);
                if (!far) bone(prev, prev + Vec3 { -.39f * s, .52f, 0 }, .071f, .009f, c.mane, .73f);
                prev = next;
            }
            ball(prev, .19f, Citrus, .89f);
            glow(prev, .67f, Citrus, 179, true);
            for (int j = 0; j < 3; ++j) {
                auto root = core + Vec3 { .59f * s, -.41f * j, .56f };
                auto elbow = root + Vec3 { .44f * s, -.36f, .53f };
                bone(root, elbow, .109f, .084f, c.dark);
                bone(elbow, elbow + Vec3 { -.11f * s, -.52f, .21f }, .096f, .048f, c.belly);
            }
        }
        auto gem = head + Vec3 { 0, .46f, 1.06f };
        ball(gem, .224f, signal, .96f);
        glow(gem, .66f + alert, signal, 188, true);
    }

    // A broad tapering spiral supports a swaying raised neck. Position the
    // hood ribs, markings, skull, fangs and crown relative to the last joint.
    void cobra() const
    {
        float beat = t * 1.73f;
        float sway = .86f * std::sin(beat);
        Vec3 head { sway, 7.84f + .29f * std::cos(beat) - 1.4f * alert, 1.3f - 1.56f * alert };
        int count = far ? 22 : close ? 54 : 33;
        int rings = far ? 6 : close ? 14 : 9;
        int neck = far ? 7 : 13;
        auto spine = [&](float step) {
            if (step <= count) {
                float u = step / count;
                float a = (u * 3.21f - .21f) * Pi;
                float radius = 4.53f - 2.92f * u;
                return Vec3 { std::sin(a) * radius, .11f + 1.11f * clamp01(u * 2.5f) + .86f * u * u,
                    std::cos(a) * radius };
            }
            // Tangent-continuous cubic arc carries the last coil upward.
            float v = (step - count) / neck, u = 1 - v;
            Vec3 base { 0, 2.08f, -1.61f }, a { -2.17f, 2.36f, -1.38f };
            auto b = head + Vec3 { -.75f, -2.64f, -2.47f };
            return base * (u * u * u) + a * (3 * u * u * v) + b * (3 * u * v * v) + head * (v * v * v);
        };
        std::array<Vec3, 14> prev;
        Vec3 axis = Up;
        for (int j = 0; j <= count + neck; ++j) {
            Vec3 at = spine(j);
            Vec3 tangent = normalized(spine(j + .09f) - spine(j - .09f));
            Vec3 side = normalized(cross(tangent, axis));
            axis = normalized(cross(side, tangent));
            float u = float(j) / count;
            float w = .059f + 1.02f * clamp01(u * 2.3f) - .25f * clamp01((u - .84f) * 3.4f);
            std::array<Vec3, 14> ring;
            for (int k = 0; k < rings; ++k) {
                float a = k * 2 * Pi / rings;
                ring[k] = at + (axis * std::cos(a) + side * std::sin(a)) * w;
            }
            if (j) {
                for (int k = 0; k < rings; ++k) {
                    int b = (k + 1) % rings;
                    float side = float(std::min(k, rings - 1 - k)) / rings;
                    Color under = j % 2 ? c.mane : c.belly;
                    bool belly = side > .29f;
                    Color dark = side < .12f ? 0x581840 : c.dark;
                    Color low = belly ? under : j % 4 == 1 ? c.mane : j % 4 == 2 ? c.hide : dark;
                    Color high = belly ? c.hide : j % 4 == 2 ? c.belly : j % 4 == 0 ? c.mane : dark;
                    facet(prev[k], prev[b], ring[b], low, low, high);
                    facet(prev[k], ring[k], ring[b], low, high, high);
                }
                if (!far && j % 2 && j < count) {
                    auto crest = at + axis * (w * .94f);
                    leaf(crest - side * .44f, crest + side * .44f, tangent * .34f, axis * .25f, c.mane,
                        j % 4 == 1 ? c.belly : c.eye, .69f);
                }
            }
            prev = ring;
        }
        for (float s : { -1.f, 1.f }) {
            auto root = head + Vec3 { 0, -.6f, -1.22f };
            float span = 3.61f + .79f * alert;
            auto edge = [&](float u) {
                float spread = std::sin(Pi * (u * .86f + .17f));
                return root
                    + Vec3 { s * (.49f + span * spread), 2.01f - 5.81f * u, -.88f * spread - .91f * u };
            };
            int ribs = far ? 6 : 16;
            auto pivot = root + Vec3 { .42f * s, -1.13f, -.13f };
            for (int j = 0; j < ribs; ++j) {
                float u = float(j) / ribs;
                auto a = edge(u), b = edge(float(j + 1) / ribs);
                auto innerA = pivot + (a - pivot) * .79f, innerB = pivot + (b - pivot) * .79f;
                Color rim = j % 3 ? c.mane : c.belly;
                facet(pivot, innerA, innerB, c.dark, 0x872859, 0xa8315a);
                facet(a, b, innerA, c.dark, rim, c.dark);
                facet(b, innerA, innerB, rim, c.dark, c.dark);
                bone(a, b, .11f, .12f, c.mane, .56f);
                if (j % 2 == 0) {
                    auto spine = pivot + Nose * .07f;
                    bone(spine, a, .089f, .052f, 0xff6553, .68f);
                    auto spike = a + (a - pivot) * .19f + Up * .24f;
                    bone(a, spike, .24f, 0, c.hide);
                    glow(spike, .41f, c.mane);
                }
            }
            auto mark = root + Vec3 { 2.51f * s, -.48f, -.44f };
            bead(mark, { .81f, 1.18f, .26f }, c.dark, .25f);
            bead(mark + Nose * .13f, { .68f, 1.02f, .23f }, Citrus, .69f);
            bead(mark + Nose * .24f, { .54f, .91f, .23f }, c.dark, .27f);
            bead(mark + Nose * .38f, { .24f, .71f, .19f }, signal, .9f);
            glow(mark + Nose * .57f, 1.09f, signal, 165);
        }
        bead(head, { 1.95f, 1.26f, 1.97f }, c.hide, .29f, 0, 20);
        auto snout = head + Vec3 { 0, -.27f, 1.03f };
        float gape = .71f + .21f * std::cos(beat * 1.31f) + alert * .68f;
        auto jaw = snout - Up * (.83f + gape) - Nose * (gape * .26f);
        bead(jaw, { 1.36f, .43f, 1.47f }, c.hide);
        bead(jaw + Up * .18f, { 1.26f, .39f, 1.29f }, 0x802346);
        bone(jaw - Nose * .92f, snout - Nose * .76f, .88f, 1.19f, 0x641937);
        bead(snout - Up * .18f, { 1.52f, .68f, 1.34f }, c.dark);
        bead(snout, { 1.56f, .68f, 1.37f }, c.belly);
        auto tongue = jaw + Nose * .73f + Up * .56f;
        auto end = tongue
            + Vec3 { .28f * std::sin(beat * 7), .13f * std::cos(beat * 7),
                  1.53f + .53f * std::sin(beat * 4) };
        bone(tongue, end, .12f, .083f, 0xff2862, .85f);
        for (float s : { -1.f, 1.f }) {
            eye(head + Vec3 { 1.29f * s, .23f, 1.06f }, .72f, s, .61f, true);
            auto nostril = snout + Vec3 { .54f * s, .21f, 1.21f };
            bead(nostril, { .14f, .18f, .083f }, c.dark);
            auto fang = snout + Vec3 { 1.12f * s, -.39f, .58f },
                 bend = fang + Vec3 { .056f * s, -.79f, .24f };
            bone(fang, bend, .29f, .177f, Pearl);
            bone(bend, bend + Vec3 { -.13f * s, -.86f, -.44f }, .18f, 0, IvoryFur);
            bone(end, end + Vec3 { .22f * s, .11f, .6f }, .089f, 0, 0xff2862, .8f);
        }
        auto crown = head + Up * 1.01f;
        bone(crown - Up * .33f, crown + Up * .29f, 1.34f, 1.47f, c.mane, .58f);
        for (int j = 0; j < 7; ++j) {
            float a = j * 2 * Pi / 7;
            auto out = Vec3 { std::sin(a), 0, std::cos(a) };
            auto p = crown + out * 1.23f;
            auto tip = p + out * .49f + Up * (j == 0 ? 1.99f : 1.44f);
            leaf(p, tip, Vec3 { out.z, 0, -out.x } * .58f, out * .36f, 0xb03a20, Citrus, .73f);
            ball(tip, .136f, Citrus, .84f);
            glow(tip, .51f, Citrus, 165, true);
        }
        auto gem = crown + Vec3 { 0, .78f, 1.85f };
        bead(gem, { .38f, .59f, .25f }, 0xd92645, .85f);
        glow(gem, .78f + alert, 0xff2544, 193, true);
    }
    // Below about thirty pixels spend triangles on silhouettes, rather
    // than shading tiny claws, fangs or individual strands of fur.
    void silhouette() const
    {
        Vec3 core = Up
            * (kind == Moth                             ? 5.5f
                    : kind == Stag                      ? 4.f
                    : kind == Gator || kind == Scorpion ? 1.15f
                                                        : 2.41f);
        if (kind == Cobra) {
            bead(Up, { 4, 1.17f, 4 }, c.hide);
            bone(Up, Up * 8, 1.25f, .74f, c.dark);
            bead(Up * 6.7f, { 3.75f, 2.72f, 1 }, c.mane);
            bead(Up * 7.8f + Nose, { 1.76f, 1.17f, 1.55f }, c.hide);
            return;
        }
        if (kind == Moth) {
            for (float s : { -1.f, 1.f }) {
                auto wing = core + Vec3 { 4.56f * s, 2.84f, -std::sin(t * 4.37f) * 3 };
                leaf(core, wing, Up * 3.1f, Nose * .62f, c.hide, c.mane, .84f);
                leaf(core, wing - Up * 5.4f, Up * 1.53f, Nose * .84f, c.dark, c.mane, .72f);
            }
            ball(core, 1.09f, c.belly);
            return;
        }
        if (kind == Scorpion) {
            auto tail = core - Nose * 2;
            auto high = tail + Up * 5.1f;
            bone(tail, high, .7f, .46f, c.hide);
            bone(high, high + Nose * 2.46f, .51f, .23f, c.mane);
            for (float s : { -1.f, 1.f })
                ball(core + Vec3 { 2.26f * s, 0, 2.7f }, 1.22f, c.mane);
        }
        float girth = kind == Toad ? 2.87f : 1.67f;
        bead(core, { girth, 1.64f, 2.93f }, c.hide);
        Vec3 head = core + Nose * 2.51f + Up * (kind == Stag ? 2.4f : kind == Hare ? 1.79f : .55f);
        if (kind == Gator) head += Nose * .9f;
        bead(head, { 1.47f, 1.49f, 1.57f }, kind == Tiger ? c.mane : c.hide);
        for (float s : { -1.f, 1.f }) {
            if (kind == Stag || kind == Hare || kind == Wolf) {
                bone(
                    head, head + Vec3 { s * 1.41f, kind == Wolf ? 2.48f : 4.41f, -.58f }, .69f, .09f, c.mane);
            }
            bone(core + Nose * s, Up * .08f + Nose * s * 1.73f, .9f, .39f, c.dark);
        }
    }
    void paint() const
    {
        r.disc(feet + Up * (unit * .021f), unit * 2.25f, unit * 2.64f, Obsidian, 162);
        if (dist > 243) return silhouette();
        switch (kind) {
        case Scorpion: scorpion(); break;
        case Toad: toad(); break;
        case Gator: gator(); break;
        case Moth: moth(); break;
        case Cobra: cobra(); break;
        default: quadruped(); break;
        }
    }
};
} // namespace
void drawBeast(Raster& r, Vec3 feet, float yaw, float size, int kind, float t, float alert, float hurt)
{
    if (kind < Hare || kind > Cobra || !(size > 0) || !r.visible(feet + Up * (.5f * size), size * 1.15f))
        return;
    WildModel { r, feet, yaw, size * .1f, static_cast<Species>(kind), t, clamp01(alert), clamp01(hurt) }
        .paint();
}
} // namespace snakecraft::wild
