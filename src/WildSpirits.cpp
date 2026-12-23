#include "WildSpirits.hpp"
#include "RangeMap.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Color Shell = 0xfff8da, Ebony = 0x16113b, Sun = 0xffaf20, Shine = 0xfff581;

struct Livery {
    Color deep, silk, edge, gem;
};
constexpr Livery colors[] { { 0x693199, 0xff6093, 0xffdeb4, 0x40fff3 },
    { 0x792756, 0xf98712, 0xffef69, 0x66ffe3 }, { 0x3936a6, 0x30c9fa, 0xf2ffff, 0xf879cd },
    { 0x3a1679, 0xf72e69, 0xffbf5d, 0x86fbff }, { 0x35134c, 0xf13e29, 0xffbb29, 0xfaff9a },
    { 0x271063, 0x9346ff, 0xee90ff, 0x40ffef }, { 0x93235a, 0xff7a15, 0xfff298, 0x13fbd4 },
    { 0x1c4368, 0x00d593, 0xbaff8e, 0xff8b47 }, { 0x4f2647, 0xd66434, 0xffce65, 0x46ffd2 },
    { 0x284bc4, 0x24c0ee, 0xedffff, 0xff95c8 }, { 0x1f114f, 0x7144e5, 0x4ff6ff, 0xffde44 },
    { 0x931349, 0xfe561b, 0xffdf4e, 0xfaffc6 } };
static_assert(std::size(colors) == RegionCount);

// Local +Z follows the flight path. Geometry and animation share the same
// frame whether the animal is soaring over a town or posing in the guide.
struct SpiritModel {
    Raster& r;
    Vec3 center;
    float yaw, unit, t;
    int region;
    bool restored;
    Livery c = colors[region];
    Vec3 x = right(yaw), z = forward(yaw);
    float range = distance(center, r.eye) / unit;
    bool near = range < 23, far = range > 64;
    float beat = t * (region % 4 == 3 ? 3.6f : 2.42f);
    Vec3 at(Vec3 a) const { return center + unit * (x * a.x + Up * a.y + z * a.z); }
    void ball(Vec3 a, Vec3 size, Color tone, float lit = .44f, int detail = 14) const
    {
        int n = near ? detail : far ? 5 : 8;
        r.orb(at(a), size * unit, tone, n, std::max(n / 2, 3), lit, yaw);
    }
    void rod(Vec3 a, Vec3 b, float ra, float rb, Color tone, float lit = .55f) const
    {
        r.pole(at(a), at(b), ra * unit, rb * unit, tone, near ? 8 : far ? 4 : 6, lit);
    }
    void spark(Vec3 a, Color color, float size, int power = 175) const
    {
        r.sparkle(at(a), color, size * unit, power, true);
    }
    void gem(Vec3 p, float rad) const
    {
        ball(p, { rad, rad * 1.43f, rad }, Sun, .7f, 6);
        ball(p + Vec3 { 0, 0, .39f * rad }, Vec3 { .8f, 1.1f, .8f } * rad, c.gem, .92f, 6);
        spark(p + Vec3 { 0, .3f, 1.f } * rad, c.gem, 2.4f * rad);
    }
    void eye(Vec3 p, float size) const
    {
        if (far) return;
        float blink = clamp01(22 * (1 - std::cos(1.7f * t + 1.2f)));
        auto shine = [&](float x, float y, float rad) {
            auto point = at(p);
            auto facing = normalized(r.eye - point);
            point += unit * size * (.78f * facing + r.side * x + r.up * y);
            r.orb(point, Vec3 { rad, rad, rad } * (size * unit), 0xffffff, 9, 5, 1);
        };
        ball(p, Vec3 { .91f, .14f + blink, .88f } * size, Ebony, .35f, 18);
        if (near && blink > .96f) {
            shine(-.26f, .42f, .275f);
            shine(.31f, -.35f, .123f);
        }
    }

    // A folded vane with a raised ridge, two differently lit faces and
    // a gradient toward the tip. Used for plumes, fins, ears and leaves.
    void vane(Vec3 root, Vec3 tip, Vec3 width, Vec3 arch, Color base, Color end) const
    {
        Vec3 ridge = (root + tip) * .5f + arch;
        Vec3 a = at(root), b = at(tip), m = at(ridge);
        Color middle = mix(base, end, .33f);
        for (int side : { -1, 1 }) {
            Vec3 edge = at(ridge + width * float(side) - arch * .43f);
            Color rim = side > 0 ? mix(middle, Shell, .24f) : mix(middle, c.deep, .36f);
            if (far)
                r.face(a, b, edge, rim, .65f);
            else {
                r.tintedFace(a, edge, m, base, rim, middle, .68f);
                r.tintedFace(m, edge, b, middle, rim, end, .68f);
            }
        }
    }

    void wing(float s, float scale = 1) const
    {
        float up = std::sin(beat), flex = std::sin(beat - .77f);
        Vec3 shoulder { s * .27f, .14f, .15f };
        Vec3 wrist { s * 1.98f, 1.17f + .62f * up, .51f };
        auto place = [&](Vec3 q) { return shoulder + (q - shoulder) * scale; };
        // Serrated primary feathers flex progressively later from shoulder
        // to tip. The smaller coverts follow the slower hinge of the wrist.
        int n = far ? 5 : 10;
        for (int i = 0; i <= n; ++i) {
            float u = float(i) / n;
            float drop = std::sin(beat - .9f - .47f * u);
            Vec3 tip { s * (4.99f - 4.2f * u * u - .27f * flex * flex),
                1.52f - 1.78f * u + (1.35f - .91f * u) * drop,
                -.15f - 2.14f * std::sin(1.85f * u) - .35f * flex };
            Vec3 start = shoulder + (wrist - shoulder) * (1 - .84f * u * u);
            Vec3 width = normalized(Vec3 { s * u, .51f, 1 - u }) * (far ? .71f : .43f);
            Vec3 arch { .13f * s, .11f + .23f * u, -.08f };
            vane(place(start), place(tip), width * scale, arch * scale, c.deep, i % 3 == 1 ? Shine : c.edge);
            if (!far) {
                Vec3 plume = start + (tip - start) * (.61f + .085f * (i % 2)) + Up * .26f;
                vane(place(start), place(plume), width * (.84f * scale), arch * scale, c.silk, c.edge);
                if (i % 3 == 0) spark(place(tip), restored ? Shine : c.gem, .21f, 134);
            }
        }
        Vec3 elbow { 1.21f * s, .77f + .33f * up, -.35f };
        // Scalloped coverts bridge the shoulder, elbow and first primaries.
        // Their roots turn with the leading edge while the tips trail it.
        for (int j = 0; j <= (far ? 3 : 7); ++j) {
            float u = j / (far ? 3.f : 7.f);
            Vec3 root = shoulder + (wrist - shoulder) * u;
            float reach = .63f + .57f * u;
            Vec3 tip = root + Vec3 { s * reach, -.45f - .47f * u + .23f * flex, -.95f - .4f * u };
            Vec3 width { s * .23f, .33f, -.11f };
            vane(place(root), place(tip), width * (scale * (far ? 1.55f : 1.f)),
                Vec3 { .055f * s, .12f, .36f } * scale, c.silk, j % 3 ? c.edge : Shine);
        }
        rod(shoulder, place(elbow), .26f, .23f, c.silk);
        rod(place(elbow), place(wrist), .23f, .16f, c.silk);
        rod(shoulder, place(wrist), .13f, .085f, Sun);
        if (!far) {
            gem(place(wrist), .148f * scale);
            vane(place(wrist), place({ s * 3.9f, 1.83f + 1.08f * flex, .41f }),
                Vec3 { .03f, .23f, .2f } * scale, Up * (.24f * scale), Sun, Shine);
        }
    }

    void stag() const
    {
        float bob = .064f * std::sin(beat - .44f);
        Color fur = mix(c.edge, Shell, .5f);
        Vec3 head { 0, .82f + bob, 1.27f };
        ball({ 0, -.08f, -.35f }, { .67f, .71f, 1.45f }, fur, .43f, 22);
        rod({ 0, 0, .5f }, head, .61f, .4f, fur);
        ball(head, { .66f, .626f, .61f }, fur, .53f, 26);
        ball(head + Vec3 { 0, -.211f, .48f }, { .381f, .28f, .37f }, Shell, .6f, 18);
        ball(head + Vec3 { 0, -.121f, .797f }, { .147f, .106f, .1f }, Ebony);
        if (near) {
            for (int j = -5; j < 5; ++j) {
                auto smile = [&](float x) {
                    return head + Vec3 { x * .04f, -.31f + x * x * .0018f, .832f - x * x * .00176f };
                };
                rod(smile(j), smile(j + 1), .015f, .015f, Ebony);
            }
        }
        for (float s : { -1.f, 1.f }) {
            wing(s);
            // Bent forelegs tuck under the chest while the hind legs trail.
            float stride = s * .19f * std::cos(beat);
            for (int front : { 0, 1 }) {
                Vec3 hip { .36f * s, -.17f, front ? .42f : -1.12f };
                Vec3 knee = hip + Vec3 { .08f * s, front ? -.62f + stride : -.38f, front ? .53f : -.61f };
                Vec3 hoof = knee + Vec3 { 0, front ? -.39f : -.29f + stride, front ? -.56f : -.66f };
                rod(hip, knee, .227f, .123f, fur);
                rod(knee, hoof, .133f, .088f, c.silk);
                rod(knee + (hoof - knee) * .71f, hoof, .137f, .15f, Sun, .81f);
            }
            vane(head + Vec3 { .32f * s, .16f, .04f }, head + Vec3 { 1.23f * s, .59f, -.12f },
                { -.07f * s, .235f, 0 }, { 0, 0, .15f }, c.silk, Shell);
            eye(head + Vec3 { .397f * s, .012f, .451f }, .184f);
            if (near) {
                ball(head + Vec3 { .476f * s, -.153f, .391f }, { .105f, .052f, .069f }, 0xff8b85, .91f);
                for (int j = 0; j < 3; ++j)
                    ball({ .585f * s, .125f * (j % 2), -.33f - j * .27f }, { .064f, .085f, .085f }, Shell, 1,
                        6);
            }
            // Crown of forked, luminous antlers. Each tine carries one bud.
            Vec3 p = head + Vec3 { .317f * s, .396f, .045f };
            for (int j = 0; j < 3; ++j) {
                float u = float(j);
                Vec3 q = p + Vec3 { (.22f + .15f * u) * s, .42f - .064f * u, -.18f };
                Vec3 tip = p + Vec3 { (.008f - .099f * u) * s, .69f, .013f };
                rod(p, q, .106f - u * .027f, .08f - u * .03f, Sun, .8f);
                rod(p, tip, .087f - u * .018f, 0, Shine, .84f);
                if (!far) {
                    vane(tip - Up * .13f, tip + Up * .25f, { .106f, 0, 0 }, { 0, 0, .08f }, c.silk, c.edge);
                    spark(tip, Shine, .29f);
                    if (restored && region == 0 && near) {
                        for (int b = 0; b < 4; ++b) {
                            float a = b * Pi * .5f;
                            ball(tip + Vec3 { .107f * std::cos(a), .107f * std::sin(a), 0 },
                                { .094f, .094f, .09f }, c.silk, .8f, 7);
                        }
                    }
                }
                p = q;
            }
            if (!far) {
                if (region == 0) {
                    // Blossom medallions at the base of the antlers.
                    Vec3 center = head + Vec3 { .497f * s, .34f, .245f };
                    for (int j = 0; j < 5; ++j) {
                        float a = j * 2 * Pi / 5;
                        ball(center + Vec3 { std::cos(a), std::sin(a), 0 } * .122f, { .107f, .1f, .081f },
                            c.silk, .8f, 8);
                    }
                    ball(center + Vec3 { 0, 0, .071f }, { .091f, .09f, .091f }, Shine, .96f, 8);
                } else if (region == 4) {
                    for (int j = 0; j < 6; ++j) {
                        float u = std::fmod(.57f * t + j / 6.f, 1.f);
                        spark(p + Vec3 { .16f * s * std::sin(6 * u), .58f * u, -.78f * u },
                            j % 2 ? Sun : c.silk, .37f * (1 - u));
                    }
                } else {
                    rod(p, p - Up * .53f, .014f, .014f, Shine);
                    gem(p - Up * .55f, .12f);
                }
            }
            vane({ 0, .08f, -1.46f }, { s * .35f, .74f + bob, -2.58f }, { .24f, .26f, 0 },
                { .13f * s, .24f, 0 }, c.silk, Shell);
            rod({ s * .435f, .42f, .83f }, { 0, .057f, 1.19f }, .09f, .08f, Sun);
        }
        gem({ 0, .027f, 1.19f }, .191f);
        gem(head + Vec3 { 0, .351f, .52f }, .109f);
    }

    // The three tails share a travelling wave, with a delay and a lateral
    // spread that depend on their attachment point along the back.
    void streamer(Vec3 anchor, float s, float extent, float width, float lift) const
    {
        int n = far ? 7 : near ? 24 : 14;
        Vec3 point = anchor, left = at(anchor), rightEdge = left;
        Vec3 axis { .86f, .42f * s, .16f * s };
        Color last = c.deep;
        for (int i = 1; i <= n; ++i) {
            float u = float(i) / n;
            float phase = beat - u * 5 + .54f * s;
            point = anchor
                + Vec3 { u * (1.29f * s + .56f * std::sin(phase)), u * (lift + .58f * std::cos(phase)),
                      -extent * u };
            Vec3 half = axis * (width * (.2f + std::sin(u * Pi)) * (1 - .45f * u));
            Vec3 a = at(point - half), b = at(point + half);
            Color tint = u < .6f ? mix(c.deep, c.silk, u / .6f) : mix(c.silk, c.edge, (u - .6f) / .4f);
            r.tintedFace(left, rightEdge, a, last, last, tint, .78f);
            r.tintedFace(a, rightEdge, b, tint, last, tint, .78f);
            if (near) r.pole(left, a, unit * .018f, unit * .018f, Shine, 4, .91f);
            left = a;
            rightEdge = b;
            last = tint;
        }
        if (!far) {
            vane(point + Vec3 { 0, 0, .17f }, point + Vec3 { 0, .04f, -.74f }, axis * .22f, Up * .16f, c.gem,
                Shine);
            spark(point, c.gem, .47f);
        }
    }

    void manta() const
    {
        ball({ }, { 1.41f, .531f, 1.43f }, c.deep, .48f, 22);
        ball({ 0, -.16f, .25f }, { 1.32f, .44f, 1.29f }, Shell, .55f, 16);
        gem({ 0, .31f, 1.11f }, .175f);
        for (float s : { -1.f, 1.f }) {
            eye({ .84f * s, .09f, 1.086f }, .21f);
            vane({ s * .44f, -.17f, 1.12f }, { s * .755f, -.2f + .15f * std::sin(beat), 2.35f },
                { s * .27f, .11f, 0 }, { s * .17f, -.17f, .05f }, Sun, c.edge);
            // Curved leading edge, undulating fins, rows of luminous spots.
            auto fin = [&](float u, float v) {
                float wave = std::sin(beat - 2.17f * u - v);
                float y = (.22f + .46f * std::sin(Pi * v)) * (1 - u) + u * (1.54f * wave + .34f);
                return Vec3 { s * (.52f + 4.46f * u - .23f * u * wave * wave), y,
                    1.06f - 2.33f * u * u - 3.28f * v * (1 - u) };
            };
            auto color = [&](float u, float v) {
                return mix(c.deep, u > .81f ? c.edge : c.silk, .2f + .72f * std::abs(2 * v - 1));
            };
            int n = near ? 18 : far ? 5 : 10, rows = near ? 8 : 4;
            for (int i = 0; i < n; ++i) {
                float a = float(i) / n, b = float(i + 1) / n;
                for (int j = 0; j < rows; ++j) {
                    float u = float(j) / rows, v = float(j + 1) / rows;
                    auto p = at(fin(a, u)), q = at(fin(b, u)), h = at(fin(a, v)), k = at(fin(b, v));
                    r.tintedFace(p, q, h, color(a, u), color(b, u), color(a, v), .62f);
                    r.tintedFace(h, q, k, color(a, v), color(b, u), color(b, v), .62f);
                }
                rod(fin(a, 0), fin(b, 0), .098f - .08f * a, .098f - .08f * b, Sun, .77f);
                if (!far) {
                    rod(fin(a, 1), fin(b, 1), .039f, .039f, c.gem, 1);
                    if (a > .16f && a < .84f) {
                        auto p = fin(a, .41f + .19f * std::sin(8 * a));
                        float radius = i % 3 == 1 ? .105f : .05f;
                        ball(p, Vec3 { radius, radius, radius }, c.gem, 1, 7);
                        if (i % 3 == 1) spark(p, c.gem, .31f);
                    }
                }
            }
            streamer({ s * .81f, .19f, -1.1f }, s, 3.43f, .12f, .41f);
            if (!far && region == 5) {
                // Nightbloom's two luminous, recurved antennae.
                Vec3 p { s * .39f, .43f, .3f };
                for (int i = 0; i < 9; ++i) {
                    float a = i * .32f;
                    Vec3 q { s * (.93f - .53f * std::cos(a)), .46f + .62f * std::sin(a), .28f };
                    rod(p, q, .029f, .029f, c.gem, 1.f);
                    p = q;
                }
                spark(p, Shine, .43f);
            }
        }
        if (restored && !far && region == 5) {
            auto p = Vec3 { 0, 1.1f + .08f * std::sin(beat), .26f };
            ball(p, { .29f, .29f, .29f }, Shell, .92f, 16);
            spark(p, c.edge, .83f);
        }
        streamer({ 0, 0, -.94f }, 0, 5.41f, .15f, .21f);
    }

    void dragon() const
    {
        Vec3 head { 0, .42f, 1.54f };
        ball(head, { .692f, .628f, .739f }, c.silk, .45f, 20);
        ball(head + Vec3 { 0, -.18f, .6f }, { .52f, .341f, .57f }, c.edge, .53f, 18);
        gem(head + Vec3 { 0, .448f, .54f }, .125f);
        if (!far && region == 10) {
            // Flickering forks of lightning jump between Volt's horns.
            auto arc = [&](int i) {
                float h = std::sin(13 * t + 3.48f * i);
                return head + Vec3 { -.8f + .2f * i, 1.24f + (i % 2 ? .22f * h : .03f), -.92f };
            };
            for (int i = 0; i < 8; ++i)
                rod(arc(i), arc(i + 1), .028f, .028f, c.gem, 1.f);
        }
        for (float s : { -1.f, 1.f }) {
            wing(s);
            eye(head + Vec3 { .485f * s, .077f, .451f }, .192f);
            ball(head + Vec3 { .211f * s, -.072f, 1.083f }, { .082f, .057f, .08f }, c.deep);
            Vec3 horn = head + Vec3 { s * .38f, .33f, -.04f };
            rod(horn, horn + Vec3 { s * .42f, .91f, -.94f }, .175f, .01f, Sun, .69f);
            for (int j = 0; j < 4; ++j) {
                float angle = 1.19f - j * .54f;
                Vec3 tip { s * 1.27f * std::cos(angle), 1.27f * std::sin(angle), -.71f };
                vane(head, head + tip, { -.34f * s * std::sin(angle), .34f * std::cos(angle), 0 },
                    { 0, .061f, .286f }, c.deep, c.gem);
            }
            if (far) continue;
            Vec3 start = head + Vec3 { s * .32f, -.24f, .88f };
            for (int j = 1; j <= 12; ++j) {
                float u = j / 12.f;
                Vec3 next = head
                    + Vec3 { s * (.32f + 1.42f * u), -.24f + u * .39f * std::sin(beat - u * 5),
                          .88f - 1.73f * u * u };
                rod(start, next, .035f, .029f, Shine, .87f);
                start = next;
            }
            spark(start, c.gem, .26f);
        }
        int n = near ? 35 : far ? 12 : 22;
        Vec3 prev = head;
        // Transport a ring around the undulating spine for a continuous
        // curving body with an unbroken stripe of belly scales.
        int sides = near ? 14 : far ? 6 : 10;
        std::array<Vec3, 14> last { };
        for (int j = 0; j <= n; ++j) {
            float u = float(j) / n;
            float sway = beat * .75f - u * 8;
            Vec3 p { 2.16f * u * std::sin(sway), .42f - 1.7f * u + 1.04f * u * std::cos(sway),
                1.54f - 8 * u };
            float next = (.44f + .12f * std::sin(Pi * u)) * (1 - u) + .046f;
            auto tangent = normalized(Vec3 { 2.16f * (std::sin(sway) - 8 * u * std::cos(sway)),
                -1.7f + 1.04f * (std::cos(sway) + 8 * u * std::sin(sway)), -8 });
            auto lateral = normalized(cross(tangent, Up));
            auto top = cross(lateral, tangent);
            std::array<Vec3, 14> ring { };
            for (int k = 0; k < sides; ++k) {
                float a = 2 * Pi * k / sides;
                ring[k] = at(p + next * (lateral * std::sin(a) + top * std::cos(a)));
            }
            if (j)
                for (int k = 0; k < sides; ++k) {
                    int b = (k + 1) % sides;
                    float level = std::cos(2 * Pi * (k + .5f) / sides);
                    auto coat = mix(c.silk, c.deep, u);
                    Color hue = level < -.49f ? c.edge : level < -.23f ? Sun : coat;
                    auto shade = mix(hue, Shell, j % 2 && level < -.49f ? .29f : .09f);
                    r.face(last[k], ring[k], ring[b], hue, .57f);
                    r.face(last[k], last[b], ring[b], shade, .57f);
                }
            last = ring;
            if (!far && j % 2) {
                vane(p, p + Vec3 { 0, .36f + next, -.49f }, { 0, .112f, .21f }, { .097f, .084f, 0 }, Sun,
                    Shine);
            }
            prev = p;
        }
        vane(prev, prev + Vec3 { 0, 0, -1.21f }, { .32f, 0, 0 }, Up * .17f, c.silk, c.gem);
        spark(prev, c.gem, .53f);
    }

    void phoenix() const
    {
        ball({ 0, .04f, -.31f }, { .728f, .71f, 1.43f }, c.silk, .57f, 20);
        ball({ 0, -.074f, .43f }, { .586f, .62f, .734f }, c.edge, .57f, 18);
        Vec3 head { 0, .536f, 1.09f };
        ball(head, { .627f, .604f, .642f }, c.silk, .48f, 22);
        rod(head + Vec3 { 0, -.056f, .438f }, head + Vec3 { 0, -.241f, 1.093f }, .252f, .01f, Sun);
        for (float s : { -1.f, 1.f }) {
            wing(s);
            eye(head + Vec3 { .347f * s, .022f, .509f }, .179f);
            vane(head, head + Vec3 { s * 1.15f, .47f, -.38f }, { s * -.071f, .246f, .04f }, { 0, .04f, .14f },
                c.deep, c.edge);
            for (int j = 0; j < 4; ++j) {
                float u = j / 3.f;
                vane({ s * .2f, .31f, .79f }, { s * (.42f + .39f * u), -.83f + .33f * u, .71f - u },
                    { .191f, .069f, 0 }, { 0, .05f, .21f }, c.silk, Shine);
            }
        }
        gem({ 0, .075f, 1.19f }, .16f);
        for (float s : { -1.f, 0.f, 1.f }) {
            vane(head + Up * .34f,
                head + Vec3 { .46f * s, 1.51f - .4f * std::abs(s), -.61f + .21f * std::cos(beat + s) },
                { .222f, 0, 0 }, { 0, .1f, .24f }, Sun, Shine);
            streamer({ s * .228f, .04f, -1.16f }, s, 5 - std::abs(s) * 1.3f, .477f, .52f);
            if (region == 7 && !far) {
                auto mote = Vec3 { s * 1.66f, .34f * std::sin(beat + s), -3.71f - .73f * s };
                ball(mote, { .125f, .176f, .125f }, Sun, 1.f, 7);
                spark(mote, Shine, .57f);
            }
        }
    }
};
} // namespace

void drawSpirit(Raster& r, Vec3 center, float heading, float span, int region, float t, bool restored)
{
    if (span <= 0 || region < 0 || region >= RegionCount || !r.visible(center, span)) return;
    SpiritModel spirit { r, center, heading, span * .1f, t, region, restored };
    switch (region % 4) {
    case 0: spirit.stag(); break;
    case 1: spirit.manta(); break;
    case 2: spirit.dragon(); break;
    case 3: spirit.phoenix(); break;
    }
    if (restored && !spirit.far) {
        for (int i = 0; i < 24; ++i) {
            float u = std::fmod(.43f * t + i / 24.f, 1.f);
            float a = 1.16f * t + i * 2.4f;
            Vec3 p { (1.8f + 2.5f * u) * std::sin(a), std::cos(a) * (1.3f + u), .41f - 5.2f * u };
            spirit.spark(p, i % 2 ? Shine : spirit.c.gem, .1f + .24f * u, int(218 * (1 - u)));
        }
    }
}

void drawSongGate(
    Raster& r, Vec3 center, Vec3 normal, float radius, int region, float t, bool active, bool finale)
{
    if (radius <= 0 || region < 0 || region >= RegionCount || !r.visible(center, radius * 1.8f)) return;
    auto c = colors[region];
    auto n = length(normal) > .001f ? normalized(normal) : forward(0);
    auto across = normalized(cross(n, std::abs(n.y) > .98f ? right(0) : Up));
    auto vertical = cross(across, n);
    auto at = [&](float angle, float scale, float depth = 0.f) {
        return center
            + radius * (scale * (vertical * std::cos(angle) + across * std::sin(angle)) + n * depth);
    };
    Color rim = active ? finale ? Shine : c.gem : mix(c.deep, c.edge, .42f);
    int segments = active ? 48 : 24;
    for (int i = 0; i < segments; ++i) {
        float a = i * 2 * Pi / segments, b = (i + 1) * 2 * Pi / segments;
        if (!active && i % 3 == 0) continue;
        float wide = radius * (active ? .041f : .022f);
        r.pole(at(a, 1.05f), at(b, 1.05f), wide, wide, rim, active ? 7 : 4, active ? 1 : .5f);
        if (!active) continue;
        auto inner = at(a, 1.11f), outer = at(a, 1.19f);
        auto next = at(b, 1.11f), edge = at(b, 1.19f);
        r.tintedFace(inner, next, outer, c.silk, c.deep, c.deep, .85f);
        r.tintedFace(outer, next, edge, c.deep, c.deep, c.silk, .85f);
        if (i % 6 != 0) r.pole(outer, edge, radius * .019f, radius * .019f, Sun, 5, .9f);
        if (i % 3 == 0) {
            float u = a + t * .71f;
            r.sparkle(at(u, 1.05f), rim, radius * (.19f + .1f * std::sin(5 * u + t)), 167, true);
        }
    }
    if (!active) return;
    if (finale) {
        // An eight-point sunburst opens up around the last gate. Its flares
        // live entirely outside the flight line, even at the smallest radius.
        for (int i = 0; i < 8; ++i) {
            float a = (i + .5f) * Pi / 4;
            auto stem = at(a, 1.14f), jewel = at(a, 1.49f, .09f);
            auto tip = at(a, 1.78f + .078f * std::sin(3.6f * t));
            for (int sign : { -1, 1 }) {
                auto side = at(a + sign * .105f, 1.38f);
                r.tintedFace(stem, jewel, side, c.deep, Shine, c.silk, .81f);
                r.tintedFace(tip, jewel, side, Shell, Shine, c.silk, .96f);
            }
            r.sparkle(tip, Shine, radius * .22f, 191, true);
        }
    }
    for (int i = 0; i < 8; ++i) {
        float a = i * Pi / 4;
        float lift = (finale ? .24f : .11f) * (.5f + .5f * std::sin(3 * t + i * Pi));
        auto jewel = at(a, 1.22f + lift);
        for (int sign : { -1, 1 }) {
            auto side = at(a + sign * .125f, 1.24f + lift);
            auto ridge = at(a, 1.24f + lift, sign * .114f);
            for (int end : { -1, 1 }) {
                auto tip = at(a, end < 0 ? 1.01f : 1.49f + lift);
                r.tintedFace(tip, side, ridge, Shine, Sun, Shell, .9f);
                r.face(tip, side, at(a, 1.24f + lift, -sign * .114f), Sun, .87f);
            }
        }
        Vec3 size = Vec3 { .116f, .116f, .116f } * radius;
        for (int sign : { -1, 1 })
            r.orb(jewel + n * (sign * .107f * radius), size, c.gem, 7, 4, 1);
        r.sparkle(jewel, Shine, radius * .35f, 182, true);
    }
}
} // namespace snakecraft::wild
