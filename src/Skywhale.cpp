#include "Skywhale.hpp"

#include <array>
#include <cmath>

namespace snakecraft::wild {
namespace {

// The seam describes the curve from the smile to the edge of the pale belly.
// Each cross-section is an ellipse in the whale's local vertical plane.
struct Ring {
    float along, lift, width, height, seam;
};
constexpr Ring Shape[] = { { 1.98f, -.235f, 0, 0, 1.57f }, { 1.94f, -.112f, .321f, .273f, 2.00f },
    { 1.84f, -.045f, .520f, .473f, 1.90f }, { 1.73f, .004f, .682f, .613f, 1.79f },
    { 1.60f, .030f, .798f, .724f, 1.91f }, { 1.44f, .045f, .902f, .815f, 1.97f },
    { 1.22f, .060f, 1.008f, .899f, 2.00f }, { .94f, .058f, 1.089f, .962f, 2.00f },
    { .62f, .039f, 1.115f, .99f, 1.997f }, { .29f, .019f, 1.092f, .970f, 1.994f },
    { -.07f, .004f, 1.021f, .895f, 1.985f }, { -.46f, .01f, .913f, .780f, 1.948f },
    { -.83f, .015f, .763f, .645f, 1.866f }, { -1.17f, .05f, .579f, .511f, 1.805f },
    { -1.52f, .097f, .403f, .385f, 1.704f }, { -1.83f, .139f, .275f, .267f, 1.724f },
    { -2.11f, .20f, .19f, .183f, 1.776f }, { -2.36f, .26f, .158f, .137f, 1.81f },
    { -2.63f, .32f, .185f, .11f, 1.834f }, { -2.745f, .33f, 0, 0, 1.9f } };

constexpr Color Pearl = 0xfff6dd, Frost = 0xa1fff6, Honey = 0xffcd53, Rose = 0xfa8199;
constexpr Color Lagoon = 0x0598b8, Spritz = 0x31ebde;
struct Mark {
    Vec3 p, n;
};

// Curved flippers and flukes have an arched section, like a wing.
struct Rib {
    float span, rise, reach, chord, thickness;
};
constexpr std::array<Rib, 7> Flipper { { { .86f, -.20f, .60f, .30f, .11f },
    { 1.14f, -.20f, .45f, .46f, .147f }, { 1.39f, -.16f, .22f, .52f, .142f },
    { 1.63f, -.12f, -.09f, .487f, .12f }, { 1.84f, -.083f, -.39f, .395f, .084f },
    { 2.f, -.022f, -.708f, .255f, .049f }, { 2.09f, .087f, -1.082f, 0, 0 } } };
constexpr std::array<Rib, 7> Fluke { { { 0, 0, .016f, .247f, .081f }, { .22f, .069f, .028f, .36f, .095f },
    { .44f, .131f, -.062f, .41f, .096f }, { .69f, .19f, -.210f, .37f, .083f },
    { .91f, .222f, -.401f, .294f, .067f }, { 1.11f, .227f, -.629f, .167f, .037f },
    { 1.26f, .186f, -.842f, 0, 0 } } };

struct Whale {
    Raster& r;
    Vec3 center, x, f;
    float yaw, size, time, beat, song;
    bool calf, close, distant;

    Vec3 spine(float z) const
    {
        // A travelling wave grows from the shoulder to the flukes.
        float tail = clamp01(-z / 2.95f);
        return center + f * (z * size)
            + Up * (size * (.07f * std::sin(beat) + tail * tail * .81f * std::sin(beat + z * .82f)));
    }

    Mark skin(int i, float theta) const
    {
        auto section = Shape[i];
        float w = section.width, h = section.height;
        if (!calf) {
            w *= .93f;
            h *= .88f;
        }
        float c = std::cos(theta), s = std::sin(theta);
        auto p = spine(section.along) + size * (x * (s * w) + Up * (section.lift + c * h));
        if (!i) return { p, f };
        if (i == int(std::size(Shape)) - 1) return { p, -f };
        auto a = Shape[i - 1], b = Shape[i + 1];
        float dw = (a.width - b.width) * s, dh = (a.height - b.height) * c + a.lift - b.lift;
        float dz = (s * dw / w + c * dh / h) / (a.along - b.along);
        return { p, normalized(x * (s / w) + Up * (c / h) - f * dz) };
    }

    void jewel(Vec3 p, Vec3 across, Vec3 high, float radius, float glow) const
    {
        auto v = across * size * radius, u = high * size * radius;
        auto top = p + normalized(cross(high, across)) * (radius * size * .23f);
        for (float a : { -1.f, 1.f })
            for (float b : { -1.f, 1.f }) {
                auto notch = p + (a * v + b * u) * .236f;
                r.face(top, p + v * a, notch, b > 0 ? 0xffe763 : Honey, .85f);
                r.face(top, p + u * b, notch, a > 0 ? Honey : Pearl, .97f);
            }
        if (glow > 0) r.sparkle(p, 0xffdb6a, size * radius * 3.3f, int(28 + glow * 65));
    }

    void body() const
    {
        int cells = distant ? 4 : close ? 10 : 7;
        int belly = distant ? 2 : close ? 6 : 4;
        const auto top = calf ? 0x4145b4 : 0x271e76;
        for (float sign : { -1.f, 1.f }) {
            std::array<Mark, 17> strip { };
            for (int i = 0; i < int(std::size(Shape)); ++i) {
                float line = Shape[i].seam;
                Mark last { }, old { };
                for (int j = 0; j <= cells + belly; ++j) {
                    float theta = j < cells ? line * j / cells : line + (Pi - line) * (j - cells) / belly;
                    auto v = skin(i, theta * sign);
                    if (i && j) {
                        float u = float(j - 1) / (cells - 1);
                        Color col = u <= .69f
                            ? mix(top, calf ? Lagoon : 0x235ca1, u / .69f)
                            : mix(calf ? Lagoon : 0x235ca1, calf ? 0x4be5df : 0x13bfc7, (u - .69f) / .31f);
                        if (j > cells)
                            col = j == cells + 1 ? 0xd3ffef : Pearl;
                        else if (i <= 7) {
                            // The leading edge has more turquoise than the saddle.
                            float h = (v.p.y - center.y) / size;
                            float fade = clamp01((7 - i) / 5.f);
                            col = mix(col, mix(calf ? 0x1dc6d6 : 0x117dad, top, clamp01(h)), fade);
                        }
                        auto a = old, b = strip[j], c = v, d = last;
                        if (dot(a.n + b.n + c.n + d.n, r.eye - v.p) > -size * .8f) {
                            if (distant) {
                                r.face(a.p, b.p, c.p, col, .66f);
                                r.face(a.p, c.p, d.p, col, .66f);
                            } else {
                                r.smoothFace(a.p, b.p, c.p, a.n, b.n, c.n, col, .61f);
                                r.smoothFace(a.p, c.p, d.p, a.n, c.n, d.n, col, .61f);
                            }
                        }
                    }
                    old = strip[j];
                    strip[j] = last = v;
                }
            }
        }
    }

    void fin(float sign, bool tail) const
    {
        const auto& foil = tail ? Fluke : Flipper;
        Vec3 at = tail ? spine(-2.6f) + Up * (size * .3f) : spine(0);
        std::array<Vec3, 8> prev { };
        for (int j = 0; j < int(foil.size()); ++j) {
            auto rib = foil[j];
            float t = float(j) / (foil.size() - 1);
            float longer = calf ? 1.f : 1 + .15f * t;
            float sway = tail ? .33f * std::sin(beat - 2.78f) : .47f * std::cos(beat - .81f * t);
            float tilt = tail ? .37f * std::sin(beat - 1.69f) : -.13f;
            auto root =
                at + size * (x * (sign * rib.span * longer) + f * rib.reach + Up * (rib.rise + sway * t));
            std::array<Vec3, 8> section;
            int edges = distant ? 4 : 8;
            for (int k = 0; k < edges; ++k) {
                float angle = k * (2 * Pi / edges), z = std::cos(angle) * rib.chord;
                section[k] = root + size * (f * z + Up * (std::sin(angle) * rib.thickness + tilt * z));
            }
            // Mother and daughter share a tiny sapphire birthmark. Paint it
            // on both faces so it catches the light on either wing stroke.
            if (!tail && sign > 0 && j == 3 && !distant) {
                auto axis = normalized(f + Up * tilt);
                auto edge = normalized(section[2] - prev[2]);
                auto normal = normalized(cross(edge, axis));
                auto lateral = cross(axis, normal);
                // Only the visible side can be painted. The other side is
                // completely hidden by the opaque flipper.
                float side = dot(normal, r.eye - root) > 0 ? 1.f : -1.f;
                if (std::abs(dot(normal, normalized(r.eye - root))) > .19f) {
                    auto n = normal * side;
                    auto p = section[side > 0 ? 2 : 6] + n * (size * .006f);
                    auto stamp = [&](Vec3 point, float radius, Color color) {
                        auto old = point + lateral * (size * radius);
                        for (int k = 1; k <= 14; ++k) {
                            float a = k * 2 * Pi / 14;
                            auto next =
                                point + (lateral * std::cos(a) + axis * std::sin(a)) * (size * radius);
                            r.face(point, old, next, color, 1);
                            old = next;
                        }
                    };
                    stamp(p, .112f, 0xc6fffd);
                    stamp(p + n * (size * .004f), .086f, 0x123596);
                    stamp(p + (n * .009f + axis * .027f - lateral * .023f) * size, .026f, 0x4481ff);
                    stamp(p + (axis * .126f - lateral * .121f) * size, .047f, 0xf1ffff);
                    stamp(p + (-axis * .161f - lateral * .011f) * size, .033f, Frost);
                    auto star = p + (lateral * .153f - axis * .139f) * size;
                    jewel(star, lateral, -side * axis, .076f, song);
                }
            }
            if (j) {
                Color surface = mix(tail ? 0x463797 : 0x2444b4, Spritz, t * t);
                for (int k = 0; k < edges; ++k) {
                    int next = (k + 1) % edges;
                    Color ink = k < edges / 2 ? surface : mix(Pearl, 0x70dcd4, t);
                    if (k == edges / 2 - 1) ink = Frost;
                    r.face(prev[k], prev[next], section[next], ink, .54f);
                    r.face(prev[k], section[next], section[k], ink, .54f);
                }
                if (!distant)
                    r.pole(
                        prev[0], section[0], size * .018f, size * (t == 1 ? .005f : .018f), Honey, 5, .89f);
            }
            prev = section;
        }
        r.sparkle(prev[0], Frost, size * (.21f + song * .20f), int(48 + song * 110), song > .65f);
    }

    void face(float sign) const
    {
        auto cheek = skin(4, 1.19f * sign);
        auto brow = skin(3, 1.14f * sign);
        cheek.p = (cheek.p + brow.p) * .5f;
        float gaze = yaw + sign * .695f;
        Vec3 out = forward(gaze), across = right(gaze);
        float blink = std::max(.07f, clamp01(16 * std::abs(std::sin(.84f * time + 1.4f))));
        float e = size * (calf ? .262f : .18f);
        int sides = close ? 20 : distant ? 7 : 12, rings = close ? 12 : distant ? 4 : 7;
        auto eye = [&](float horizontal, float up, float depth, Vec3 extent, Color ink, float shine) {
            auto p = cheek.p + (across * horizontal + Up * (up * blink) + out * (depth - .094f)) * e;
            extent.y *= blink;
            r.orb(p, extent * e, ink, sides, rings, shine, gaze);
        };
        if (dot(cheek.n, r.eye - cheek.p) > -size * 1.8f) {
            eye(0, .035f, -.16f, { 1.08f, 1.13f, .53f }, 0x19265b, .37f);
            if (blink > .31f) {
                eye(0, 0, -.051f, { 1, 1.04f, .49f }, 0xf7feff, .63f);
                eye(-sign * .028f, .056f, .107f, { .91f, .974f, .45f }, 0x073257, .36f);
                eye(-sign * .044f, -.01f, .225f, { .815f, .84f, .403f }, 0x059ae1, .62f);
                eye(-sign * .068f, .135f, .307f, { .697f, .709f, .381f }, 0x081231, 1.f);
                eye(-.205f, .413f, .61f, { .247f, .247f, .13f }, 0xfffdf5, 1);
                eye(.287f, -.166f, .61f, { .102f, .102f, .085f }, Frost, 1);
            }
            if (!distant) {
                auto at = skin(5, sign * 1.599f);
                r.orb(at.p, Vec3 { .149f, .082f, .054f } * size, Rose, 12, 7, .82f, yaw + sign * 1.088f);
            }
        }

        // Follow the actual boundary of the two meshes along the smile.
        for (int i = 0; i < 3; ++i) {
            auto a = skin(i, sign * Shape[i].seam).p, b = skin(i + 1, sign * Shape[i + 1].seam).p;
            float radius = size * (calf ? .026f : .021f);
            r.pole(a, b, radius, radius, 0x211732, 6, .83f);
            if (i == 2) r.orb(b, { radius * 1.4f, radius * 1.4f, radius * 1.4f }, 0x211732, 8, 4, .83f);
        }
    }

    void markings(float sign) const
    {
        auto forehead = skin(3, .31f * sign);
        if (!distant) r.orb(forehead.p, Vec3 { .039f, .036f, .041f } * size, Pearl, 7, 4, 1);
        Vec3 previous { };
        for (int i = 6; i < 17; ++i) {
            float theta = 1.024f + .233f * std::sin(i * 1.46f);
            auto m = skin(i, theta * sign);
            auto p = m.p + m.n * (size * .017f);
            if (!distant && i > 6) r.pole(previous, p, size * .009f, size * .009f, 0xffd672, 4, .95f);
            previous = p;
            if (i == 8 || i == 11 || i == 14) {
                auto tangent = normalized(cross(m.n, Up));
                jewel(p, tangent, cross(tangent, m.n), i == 8 ? .138f : .109f, song);
            } else if (!distant)
                r.orb(p, Vec3 { .035f, .035f, .035f } * size, 0xffde86, 6, 3, 1);
            if (close) {
                auto dot = skin(i, (theta + .293f) * sign);
                r.orb(dot.p, Vec3 { .032f, .03f, .034f } * size, Frost, 8, 4, .94f);
            }
        }
    }

    void pleats(float sign) const
    {
        if (distant) return;
        for (int j = 1; j <= 3; ++j) {
            Vec3 last { };
            for (int i = 1; i <= 12; ++i) {
                auto mark = skin(i, sign * (Pi - (Pi - Shape[i].seam) * j / 4.7f));
                float width = .009f * size * (1 - clamp01(std::abs(i - 6) * .118f));
                if (i > 1) r.pole(last, mark.p, width, width, 0x7097af, 4, .73f);
                last = mark.p;
            }
        }
    }

    void crest() const
    {
        // A small curved dorsal fin. Its root follows the swimming motion.
        auto stem = skin(11, 0).p;
        auto root = skin(10, 0).p - Up * (.094f * size);
        auto end = skin(13, 0).p - Up * (.082f * size);
        auto tip = stem + size * (Up * (calf ? .229f : .39f) - f * .49f);
        auto elbow = stem + size * (Up * (calf ? .188f : .33f) - f * .25f);
        auto notch = stem + size * (Up * .003f - f * .411f);
        for (float side : { -1.f, 1.f }) {
            auto ridge = stem + size * (x * side * .136f - Up * .097f);
            r.face(root, ridge, elbow, 0x283ea0, .48f);
            r.face(ridge, elbow, tip, 0x24a7dc, .58f);
            r.face(ridge, tip, notch, Frost, .71f);
            r.face(ridge, notch, end, 0x1f65b8, .51f);
        }
        r.pole(elbow, tip, .015f * size, .006f * size, Honey, 5, 1);
    }

    void spray() const
    {
        auto source = skin(7, 0).p;
        r.orb(source, Vec3 { .111f, .032f, .073f } * size, 0x0d2864, 10, 5, .49f, yaw);
        if (song < .02f) return;
        // A fan of droplets with staggered launch times, lifted by the song.
        for (int i = 0; i < (distant ? 4 : 11); ++i) {
            float phase = time * 1.07f + i * .382f;
            float t = phase - std::floor(phase);
            float life = 4 * t * (1 - t);
            float spread = .79f * std::sin(i * 2.85f);
            Vec3 arc = x * (spread * t) - f * (t * .48f) + Up * (life * (.7f + .17f * std::cos(i * 1.94f)));
            auto p = source + arc * (size * song);
            float radius = size * .062f * life * song;
            auto hue = i % 3 ? Frost : 0xffdc65;
            r.orb(p, { radius, .9f * radius, radius }, hue, 7, 4, 1);
            r.sparkle(p, hue, radius * 5, int(151 * song * life), i % 3 == 0);
        }
    }

    void crown(float sign) const
    {
        // Two tapered ornamental crests framing the mother's blowhole.
        auto root = skin(6, sign * .48f).p;
        auto elbow = skin(7, sign * .53f).p;
        auto tip = elbow + size * (Up * .366f + x * (sign * .112f) - f * .492f);
        auto tail = skin(9, sign * .422f).p;
        auto mid = (root + tip + tail) / 3 + Up * (size * .038f);
        r.face(root, mid, elbow, 0x2054ab, .58f);
        r.face(mid, elbow, tip, 0x2dcedf, .76f);
        r.face(mid, tail, tip, Frost, .88f);
        r.face(root, mid, tail, 0xffdda4, .67f);
        r.pole(root, elbow, size * .014f, size * .027f, Honey, 6, .92f);
        r.pole(elbow, tip, size * .026f, size * .008f, Honey, 6, .92f);
        r.orb(tip, Vec3 { .052f, .062f, .05f } * size, 0xffe496, 8, 4, 1);
        r.sparkle(tip, 0xffda72, size * .28f, int(90 + 79 * song));
    }

    void draw() const
    {
        body();
        crest();
        spray();
        for (float sign : { -1.f, 1.f }) {
            fin(sign, false);
            fin(sign, true);
            face(sign);
            markings(sign);
            pleats(sign);
            if (!calf) crown(sign);
        }
        auto front = skin(3, 0);
        jewel(front.p + front.n * (.025f * size), x, cross(x, front.n), calf ? .185f : .233f, song);
    }
};

} // namespace

void skywhale(Raster& r, Vec3 center, float yaw, float scale, float time, bool calf, float song)
{
    if (scale <= 0 || !r.visible(center, scale * 4.1f)) return;
    float dist = distance(r.eye, center) / scale;
    Whale { r, center, right(yaw), forward(yaw), yaw, scale, time, time * (calf ? 2.22f : 1.64f),
        clamp01(song), calf, dist < 9, dist > 15 }
        .draw();
}

} // namespace snakecraft::wild
