#include "SeaLife.hpp"

#include <array>
#include <cmath>

namespace snakecraft::wild {
namespace {

constexpr Color Ice = 0xbaffff, Warm = 0xffedba, Pupil = 0x101330;
struct TurtleColors {
    Color skin, scale, shell, highlight, rim;
};
constexpr TurtleColors TurtlePalettes[] = { { 0x72ed92, 0x068967, 0x087968, 0x52de87, 0xffde64 },
    { 0xffbd49, 0xee632d, 0xb93e37, 0xff8d28, 0xffff99 },
    { 0xbea3ff, 0x7742d3, 0x4a38ab, 0xdd78f1, 0x75ffef } };

struct Turtle {
    Raster& r;
    Vec3 origin, side, front;
    float yaw, size, beat, range;
    TurtleColors colors;

    Vec3 at(float x, float y, float z) const { return origin + size * (side * x + Up * y + front * z); }

    // A six-sided crown surrounded by individual raised plates. Adjacent
    // plates share the same gold seam, including the corners of the crown.
    void shell() const
    {
        auto point = [&](int i, float radius, float y) {
            float a = i * Pi / 6;
            return at(.58f * radius * std::sin(a), y, .68f * radius * std::cos(a) - .115f);
        };
        auto tile = [&](Vec3 center, std::array<Vec3, 6> rim, Color top) {
            for (int i = 0; i < 6; ++i) {
                auto a = rim[i], b = rim[(i + 1) % 6];
                Vec3 c = a + (center - a) * .093f, d = b + (center - b) * .093f;
                r.face(a, b, d, colors.rim, .74f);
                r.face(a, c, d, colors.rim, .74f);
                auto hue = mix(colors.shell, top, i == 3 ? .44f : .79f);
                r.face(center, c, d, hue, .45f);
                if (range < 10) {
                    auto tip = center + Up * (.024f * size);
                    r.face(tip, center + (c - center) * .5f, center + (d - center) * .5f, top, .61f);
                }
            }
        };
        std::array<Vec3, 6> crown;
        for (int i = 0; i < 6; ++i) {
            int k = 2 * i;
            crown[i] = point(k, .403f, .298f);
            tile(point(k + 1, .67f, .235f),
                { crown[i], point(k + 2, .403f, .298f), point(k + 2, .6715f, .1675f),
                    point(k + 2, .94f, .037f), point(k + 1, .94f, .047f), point(k, .94f, .037f) },
                i % 2 ? colors.highlight : mix(colors.shell, colors.highlight, .68f));
        }
        tile(at(0, .392f, -.115f), crown, colors.highlight);
        for (int i = 0; i < 12; ++i) {
            auto a = point(i, .94f, i % 2 ? .047f : .037f);
            auto b = point(i + 1, .94f, i % 2 ? .037f : .047f);
            auto c = point(i, 1, -.034f), d = point(i + 1, 1, -.034f);
            r.face(a, b, c, colors.shell, .42f);
            r.face(b, d, c, colors.scale, .43f);
            r.face(c, d, at(0, -.218f, -.115f), Warm, .65f);
            if (range < 14) r.pole(c, d, .032f * size, .032f * size, colors.rim, 6, .63f);
        }
        r.orb(at(0, -.062f, -.115f), Vec3 { .557f, .166f, .652f } * size, Warm, 12, 6, .56f, yaw);
        r.pole(at(0, -.091f, -.68f), at(0, -.095f, -.919f), .1f * size, .012f * size, colors.skin, 6, .46f);
    }

    // The wave lags at the tips. The hind flippers kick in opposition.
    void flipper(float sign, bool hind) const
    {
        struct Section {
            float span, reach, chord;
        };
        constexpr Section fore[] = { { .31f, .226f, .116f }, { .51f, .303f, .177f }, { .74f, .31f, .166f },
            { .919f, .22f, .126f }, { 1.049f, .073f, .073f }, { 1.114f, -.029f, 0 } };
        constexpr Section aft[] = { { .24f, -.431f, .12f }, { .38f, -.549f, .17f }, { .456f, -.615f, .182f },
            { .531f, -.692f, .154f }, { .591f, -.754f, .098f }, { .624f, -.771f, 0 } };
        std::array<Vec3, 6> prev;
        for (int i = 0; i < 6; ++i) {
            auto [span, reach, chord] = hind ? aft[i] : fore[i];
            float u = i * .2f, stroke = beat - u * .95f + (hind ? Pi : 0);
            float lift = (hind ? .129f : .409f) * u * std::sin(stroke);
            Vec3 base = at(sign * (span - .19f * std::abs(lift)), -.092f + lift,
                reach + u * (hind ? .045f : .164f) * std::cos(stroke));
            std::array<Vec3, 6> rib;
            for (int j = 0; j < 6; ++j) {
                float a = j * Pi / 3;
                float z = chord * std::cos(a);
                rib[j] = base
                    + size * (front * z + Up * (chord * .4f * std::sin(a) + .33f * z * std::cos(stroke)));
            }
            if (i) {
                for (int j = 0; j < 6; ++j) {
                    int k = (j + 1) % 6;
                    Color hue = j >= 3 ? Warm : j == 1 && (i == 2 || i == 4) ? colors.scale : colors.skin;
                    r.face(prev[j], prev[k], rib[j], hue, .56f);
                    if (i < 5) r.face(rib[k], prev[k], rib[j], hue, .56f);
                }
                if (range < 9 && !hind)
                    r.pole(prev[0], rib[0], size * .012f, size * .01f, colors.rim, 4, .71f);
            }
            prev = rib;
        }
    }

    void head() const
    {
        auto head = at(0, .061f + .039f * std::sin(beat - .52f), .663f);
        auto chin = head - Up * (size * .13f) + front * (size * .018f);
        bool close = range < 8;
        int sides = close ? 24 : range < 15 ? 14 : 8, rings = sides / 2;
        r.orb(at(0, -.041f, .43f), Vec3 { .22f, .171f, .257f } * size, colors.skin, 10, 5, .59f, yaw);
        r.orb(head, Vec3 { .398f, .35f, .368f } * size, colors.skin, sides, rings, .65f, yaw);
        r.orb(chin, Vec3 { .35f, .228f, .341f } * size, Warm, sides, rings, .71f, yaw);
        if (dot(r.eye - head, front) < -.89f * distance(r.eye, head)) return;
        for (float sign : { -1.f, 1.f }) {
            float gaze = yaw + sign * .698f;
            auto out = forward(gaze), across = right(gaze);
            if (dot(r.eye - head, out) < -size * .35f) continue;
            float blink = std::clamp(13 * std::abs(std::cos(beat * .317f)), .067f, 1.f);
            Vec3 pos = head + (out * .355f + Up * .048f) * size;
            auto eye = [&](float x, float y, float z, Vec3 extent, Color tint, float shine) {
                auto p = pos + size * (across * x + Up * (y * blink) + out * z);
                extent.y *= blink;
                r.orb(p, extent * size, tint, close ? 14 : 8, close ? 8 : 4, shine, gaze);
            };
            eye(0, 0, 0, { .132f, .149f, .065f }, Pupil, 1);
            if (blink > .22f) {
                eye(0, -.005f, .012f, { .12f, .131f, .065f }, 0xfffcf2, .96f);
                eye(-sign * .021f, .003f, .034f, { .105f, .117f, .052f }, 0x153477, .86f);
                eye(-sign * .023f, -.025f, .045f, { .088f, .091f, .046f }, 0x26d2db, .87f);
                eye(-sign * .024f, .017f, .065f, { .082f, .088f, .043f }, Pupil, 1);
                eye(-sign * .024f - .032f, .052f, .101f, { .034f, .034f, .019f }, 0xffffff, 1);
                if (close) eye(-sign * .024f + .041f, -.019f, .097f, { .014f, .014f, .012f }, Ice, 1);
            }
            if (range > 14) continue;
            auto cheek = head + size * (forward(yaw + sign * 1.024f) * .363f - Up * .118f);
            r.orb(cheek, Vec3 { .086f, .039f, .022f } * size, 0xff9191, 10, 5, .84f, yaw + sign * 1.024f);
            r.orb(head + size * (front * .364f + side * (sign * .041f) - Up * .012f),
                Vec3 { .013f, .019f, .012f } * size, colors.scale, 7, 4, .71f);
            for (int i = 0; i < 3; ++i) {
                float a = .189f + i * .224f;
                float y = .267f - i * .021f;
                float z = .368f * std::sqrt(1 - y * y / (.35f * .35f));
                auto spot = head + size * (Up * y + forward(yaw + sign * a) * z);
                float w = size * (.027f - .006f * i);
                r.orb(spot, { w, w, w }, colors.scale, 7, 4, .61f);
            }
            Vec3 last;
            for (int i = 0; i <= 6; ++i) {
                float t = i / 6.f, a = t * .352f;
                float y = .121f - .043f * t * t;
                float radius = std::sqrt(1 - y * y / (.35f * .35f));
                auto p = head
                    + size
                        * (front * (.368f * radius * std::cos(a) + .011f)
                            + side * (.398f * sign * radius * std::sin(a)) - Up * y);
                if (i) r.pole(last, p, size * .011f, size * .011f, Pupil, 5, 1);
                last = p;
            }
            r.orb(last, Vec3 { .015f, .015f, .015f } * size, Pupil, 6, 3, 1);
        }
    }
};
} // namespace

void seaTurtle(Raster& r, Vec3 p, float yaw, float size, float time, int kind)
{
    if (size <= 0 || !r.visible(p, 1.33f * size)) return;
    Turtle t { r, p, right(yaw), forward(yaw), yaw, size, time * 2.75f + kind * 1.13f,
        distance(p, r.eye) / size, TurtlePalettes[std::clamp(kind, 0, 2)] };
    t.shell();
    t.head();
    for (float sign : { -1.f, 1.f }) {
        t.flipper(sign, true);
        t.flipper(sign, false);
    }
}

void seaJelly(Raster& r, Vec3 p, float size, float time)
{
    if (size <= 0 || !r.visible(p, 1.69f * size)) return;
    float range = distance(r.eye, p) / size;
    bool close = range < 12;
    float beat = 3.06f * time;
    float pulse = .5f + .5f * std::sin(beat);
    float spread = (.92f + .12f * pulse) * size;
    // The bell contracts upwards, pushing out a rippling skirt.
    constexpr Color Rose = 0xff346f, Pink = 0xff83ea, Lilac = 0xa458ff, Pearl = 0xffdcc0;
    constexpr float radii[] = { 0, .339f, .572f, .709f, .755f, .814f, .794f, .665f, .31f, 0 };
    constexpr float levels[] = { .72f, .667f, .526f, .316f, .178f, .058f, .016f, .057f, .135f, .182f };
    constexpr Color hues[] = { Pearl, Pink, 0xff50af, 0xcb2889, Rose, 0xffefba, 0xffb6df, 0x9b2999,
        0xfc589f };
    const int count = close ? 32 : 16;
    std::array<Vec3, 10> prev { };
    for (int i = 0; i <= count; ++i) {
        float angle = i * 2 * Pi / count;
        Vec3 ray = forward(angle);
        std::array<Vec3, 10> ring;
        float scallop = std::cos(8 * angle);
        for (int j = 0; j < 10; ++j) {
            float wave = (j > 2 && j < 8) ? .071f * scallop : 0;
            ring[j] = p + ray * (spread * radii[j] * (1 + .026f * scallop))
                + Up * (size * (levels[j] * (1.08f - .22f * pulse) + wave));
            if (!i || !j) continue;
            Color hue = hues[j - 1];
            if (j <= 4 && (i - 1) % (count / 8) == 0) hue = mix(hue, Pearl, .39f);
            r.face(prev[j - 1], prev[j], ring[j], hue, .74f);
            if (j > 1) r.face(prev[j - 1], ring[j - 1], ring[j], hue, .78f);
        }
        prev = ring;
        if (i == count || i % (count / 8)) continue;
        r.orb(ring[3], Vec3 { .052f, .052f, .052f } * size, Pearl, 6, 3, 1);
        r.sparkle(ring[5], Rose, .435f * size, 121);
    }
    // Stagger the currents down each tendril. Short curls and longer
    // stingers alternate so they read separately from every angle.
    for (int i = 0; i < 8; ++i) {
        float a = (i + .5f) * Pi / 4;
        bool sting = i % 2;
        int steps = close ? 10 : 5;
        Vec3 last = p + forward(a) * (spread * (sting ? .29f : .601f)) + Up * (.125f * size);
        float width = (sting ? .073f : .036f) * size;
        for (int j = 1; j <= steps; ++j) {
            float t = float(j) / steps;
            float phase = beat - 6 * t + i * 1.7f;
            float radial = (sting ? .29f : .601f) + t * .133f * std::sin(phase);
            float h = .125f - (sting ? 1.455f : .987f) * t + .138f * t * std::sin(beat - 4 * t + i);
            auto pt = p + forward(a + .33f * t * std::cos(phase)) * (radial * spread) + Up * (size * h);
            float end = width * (1 - .78f * t);
            auto hue = mix(sting ? Rose : Lilac, sting ? Pearl : Pink, t);
            r.pole(last, pt, width * (1 - .78f * (j - 1) / steps), end, hue, close ? 6 : 4, .79f);
            last = pt;
        }
        r.orb(last, Vec3 { .049f, .061f, .049f } * size, sting ? Pearl : Pink, 6, 3, 1);
        if (sting) r.sparkle(last, Rose, size * .282f, 171);
    }
    r.sparkle(p + Up * (.39f * size), Rose, size * 1.41f, int(97 + 55 * pulse));
}

void seaManta(Raster& r, Vec3 p, float yaw, float size, float time)
{
    if (size <= 0 || !r.visible(p, 4 * size)) return;
    struct Rib {
        float span, reach, chord, height;
    };
    constexpr Rib shape[] = { { 0, .06f, 1.304f, .344f }, { .29f, .071f, 1.278f, .314f },
        { .528f, .099f, 1.159f, .225f }, { .704f, .096f, .99f, .163f }, { 1.001f, .097f, .813f, .123f },
        { 1.33f, .098f, .678f, .107f }, { 1.69f, .087f, .552f, .094f }, { 1.97f, .031f, .459f, .072f },
        { 2.29f, -.048f, .352f, .057f }, { 2.56f, -.161f, .245f, .046f }, { 2.8f, -.324f, .165f, .029f },
        { 3.041f, -.597f, 0, 0 } };
    constexpr Color Cobalt = 0x242278, Neon = 0x09dfde, Violet = 0x7750e6, Sun = 0xffc84e;
    Vec3 side = right(yaw), front = forward(yaw);
    auto at = [&](float x, float y, float z) { return p + size * (side * x + Up * y + front * z); };
    bool close = distance(p, r.eye) < size * 14;
    float beat = time * 1.76f;
    for (float sign : { -1.f, 1.f }) {
        std::array<Vec3, 16> prev;
        int steps = close ? 16 : 8;
        for (int i = 0; i < int(std::size(shape)); ++i) {
            auto [span, reach, chord, height] = shape[i];
            float u = span / 3;
            // A travelling wave from shoulder to tip. Fold the wings in
            // on each power stroke to preserve their apparent length.
            float lift = u * 1.089f * std::sin(beat - 1.44f * u);
            float tuck = std::abs(lift) * .218f;
            auto axis = at(sign * (span - tuck), lift, reach);
            std::array<Vec3, 16> rib;
            for (int j = 0; j < steps; ++j) {
                float a = j * 2 * Pi / steps, z = chord * std::cos(a);
                rib[j] = axis
                    + size * (front * z + Up * (height * std::sin(a) + z * u * .215f * std::cos(beat - u)));
            }
            if (i) {
                for (int j = 0; j < steps; ++j) {
                    int k = (j + 1) % steps;
                    float v = float(j) * 2 / steps;
                    Color hue = v < 1 ? mix(Cobalt, Violet, u) : mix(0xe7ffea, 0x56d7ee, u);
                    if (!j || v == 1) hue = Neon;
                    if (v >= .75f && v < 1) hue = mix(0x2868c4, Neon, u);
                    r.face(prev[j], prev[k], rib[j], hue, .58f);
                    if (chord > 0) r.face(rib[k], prev[k], rib[j], hue, .61f);
                }
                if (close) r.pole(prev[0], rib[0], size * .017f, size * .017f, Sun, 5, .96f);
                if (i < 11) {
                    int slot = (i % 3 == 0 ? steps / 4 : steps / 8);
                    auto star = rib[slot] + Up * (.014f * size);
                    float width = (i % 3 == 0 ? .081f : .041f) * size;
                    r.orb(star, { width, width * .49f, width }, i % 3 == 0 ? Warm : Ice, 7, 4, 1);
                    if (i % 3 == 0) r.sparkle(star, Ice, size * .318f, 141, true);
                    if (close) {
                        auto node = prev[i % 3 == 1 ? steps / 4 : steps / 8];
                        r.pole(node + Up * (size * .014f), star, size * .009f, size * .009f, Sun, 4, .97f);
                        r.orb(rib[6], Vec3 { .032f, .021f, .049f } * size, Ice, 6, 3, 1);
                        r.orb(rib[steps - slot], { width, width * .39f, width }, Cobalt, 7, 4, 1);
                    }
                }
            }
            // A little four-pointed star joins the two constellations
            // at the spine. Its lateral points follow the wing stroke.
            if (i == 1) {
                auto center = prev[steps / 4] + Up * (size * .054f);
                auto lateral = rib[steps / 4] + Up * (size * .016f);
                for (float dir : { -1.f, 1.f }) {
                    auto tip = center + size * (front * (dir * .487f) - Up * .074f);
                    auto notch = center + (lateral - center) * .27f + front * (size * dir * .128f);
                    r.face(center, tip, notch, dir > 0 ? Ice : Warm, .95f);
                    r.face(center, lateral, notch, Sun, .93f);
                }
            }
            prev = rib;
        }
        r.sparkle(prev[0], Neon, size * .455f, 141, true);
        // Curled cephalic fins sit in front of the eyes.
        auto base = at(sign * .339f, 0, 1.127f), elbow = at(sign * .48f, -.038f, 1.471f);
        auto tip = at(sign * .435f, .093f + .055f * std::sin(beat), 1.774f);
        r.pole(base, elbow, .159f * size, .113f * size, 0x3088db, 8, .63f);
        r.pole(elbow, tip, .117f * size, .021f * size, Neon, 8, .72f);
        r.orb(tip, Vec3 { .049f, .051f, .055f } * size, Sun, 7, 4, 1);
        auto pos = at(sign * .523f, .077f, 1.179f);
        auto gaze = yaw + sign * .738f;
        auto direction = forward(gaze) * size;
        r.orb(pos, Vec3 { .151f, .147f, .176f } * size, 0x214baf, 12, 6, .57f, gaze);
        r.orb(pos + direction * .074f, Vec3 { .124f, .121f, .133f } * size, Sun, 10, 5, .86f, gaze);
        r.orb(pos + direction * .114f, Vec3 { .101f, .101f, .106f } * size, Pupil, 10, 5, 1, gaze);
        r.orb(
            pos + direction * .205f + Up * (.048f * size), Vec3 { .033f, .033f, .033f } * size, Ice, 6, 4, 1);
        r.pole(at(0, -.062f, 1.352f), at(sign * .295f, -.039f, 1.346f), .028f * size, .016f * size, Pupil, 5,
            .9f);
    }

    auto prev = at(0, 0, -1.07f);
    for (int i = 1; i <= 14; ++i) {
        float u = i / 14.f;
        auto next = at(u * .324f * std::sin(beat - u * 3.08f), u * .376f * std::cos(beat - 3.55f * u),
            -1.07f - u * 2.6f);
        auto width = [&](int j) { return size * (.024f + .104f * (1 - j / 14.f) * (1 - j / 14.f)); };
        r.pole(prev, next, width(i - 1), width(i), mix(Cobalt, Neon, u), 6, .84f);
        prev = next;
    }
    r.orb(prev, Vec3 { .084f, .084f, .133f } * size, Warm, 8, 5, 1, yaw);
    r.sparkle(prev, Ice, size * .493f, 205, true);
}

void seaShark(Raster& r, Vec3 p, float yaw, float size, float time, float anger)
{
    if (size <= 0 || !r.visible(p, 3.32f * size)) return;
    anger = clamp01(anger);
    // Each half rib runs from the dorsal ridge to the seam of the jaws
    // and back under the belly. The lower jaw hinges behind the eyes.
    struct Rib {
        float z, width, top, seam, belly;
    };
    constexpr Rib shape[] = { { 2.09f, 0, -.061f, -.061f, -.061f }, { 2.047f, .211f, .041f, -.072f, -.167f },
        { 1.924f, .36f, .141f, -.111f, -.237f }, { 1.741f, .474f, .265f, -.143f, -.331f },
        { 1.534f, .565f, .391f, -.169f, -.436f }, { 1.32f, .607f, .489f, -.172f, -.512f },
        { 1.089f, .637f, .577f, -.212f, -.575f }, { .76f, .673f, .654f, -.246f, -.636f },
        { .404f, .673f, .678f, -.264f, -.648f }, { .045f, .641f, .647f, -.261f, -.616f },
        { -.293f, .563f, .587f, -.233f, -.556f }, { -.609f, .47f, .501f, -.203f, -.461f },
        { -.91f, .353f, .394f, -.144f, -.348f }, { -1.191f, .237f, .286f, -.091f, -.242f },
        { -1.49f, .148f, .185f, -.041f, -.139f }, { -1.764f, .09f, .151f, -.027f, -.117f },
        { -2.01f, 0, .012f, .012f, .012f } };
    constexpr Color Midnight = 0x0b1031, Ocean = 0x14478a, Belly = 0xc6f2f9, Teeth = 0xfffcd4;
    Color neon = mix(0x12dbff, 0xff2840, anger), flare = mix(Ice, 0xff8739, anger);
    Color streak = mix(0x166acd, 0xe40732, anger);
    Vec3 side = right(yaw), front = forward(yaw);
    float beat = time * 3.42f;
    float open = .109f + .047f * std::sin(beat) + anger * (.412f + .095f * std::sin(2 * beat));
    auto at = [&](float x, float y, float z) {
        float u = std::max(0.f, -z / 3);
        float sway = u * u
            * ((.895f + .181f * anger) * std::sin(beat + z * 1.46f) + .15f * anger * std::sin(2 * beat + z));
        return p + size * (side * (x + sway) + Up * y + front * z);
    };
    auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color col, float emission) {
        r.face(a, b, c, col, emission);
        r.face(a, c, d, col, emission);
    };
    bool close = distance(p, r.eye) < 14 * size;
    for (float s : { -1.f, 1.f }) {
        std::array<Vec3, 8> prev;
        for (int i = 0; i < int(std::size(shape)); ++i) {
            auto [z, w, top, lip, bottom] = shape[i];
            float gape = clamp01((z - 1.32f) / .77f);
            float drop = open * gape, jaw = z - (.078f + open * .14f) * gape;
            std::array<Vec3, 8> rib { at(0, top, z), at(s * .58f * w, .826f * top + .174f * lip, z),
                at(s * .908f * w, .548f * top + .452f * lip, z), at(s * w, lip, z),
                at(s * .954f * w, lip - drop, jaw), at(s * .887f * w, .6f * lip + .4f * bottom - drop, jaw),
                at(s * .57f * w, .149f * lip + .851f * bottom - drop, jaw), at(0, bottom - drop, jaw) };
            if (i) {
                constexpr Color tones[] = { Midnight, 0x12235c, Ocean, 0x08193c, 0x3e89bc, 0x87cbec, Belly };
                for (int j = 0; j < 7; ++j) {
                    Color hue = i <= 5 && j == 3 ? 0x3c0923 : tones[j];
                    quad(prev[j], prev[j + 1], rib[j + 1], rib[j], hue, .49f);
                }
                if (i >= 3 && i <= 6) {
                    auto gleam = Up * (.013f * size);
                    float v = (i - 3) * .236f;
                    auto a = prev[0] + (prev[1] - prev[0]) * v + gleam;
                    auto b = rib[0] + (rib[1] - rib[0]) * (v + .236f) + gleam;
                    r.pole(a, b, size * .009f * i, size * (i == 6 ? .004f : .009f * (i + 1)),
                        i == 3 ? flare : neon, 5, .87f);
                }
                if (i <= 5) {
                    // Pair a row of small upper teeth with a staggered lower row.
                    auto outer = side * (s * .008f * size) + front * (.008f * size);
                    auto upper = (prev[3] + rib[3]) * .5f + outer, lower = (prev[4] + rib[4]) * .5f + outer;
                    float h = .108f + .082f * anger;
                    auto tooth = [&](Vec3 a, Vec3 b, Vec3 to) {
                        auto center = (a + b) * .5f + outer;
                        auto tip = center + normalized(to - center) * std::min(h, distance(to, center) * .74f)
                            + outer;
                        r.face(a + outer, b + outer, tip, Teeth, .98f);
                    };
                    tooth(prev[3], rib[3], lower);
                    if (i < 5) tooth(prev[4], rib[4], upper);
                    r.pole(prev[3], rib[3], .014f * size, .014f * size, Midnight, 4, .84f);
                }
                if (i >= 7 && i <= 14) {
                    // Swept tapered stripes follow the same spine as the tail.
                    Vec3 out = side * (s * .012f * size);
                    auto a = prev[1] + out, b = rib[1] + out, c = prev[2] + out, d = rib[2] + out;
                    float stripe = i % 2 ? .46f : .26f;
                    auto hook = c + (d - c) * .663f;
                    quad(a, a + (b - a) * stripe, hook + (d - c) * .17f, hook, i < 8 ? Midnight : streak,
                        .87f);
                    r.face(hook, hook + (d - c) * .17f, rib[3] + out, neon, .96f);
                    if (i % 2 && close) r.sparkle(hook, neon, size * .42f, int(51 + anger * 146));
                }
            }
            prev = rib;
        }
        // Amber eyes behind a forward sloping brow.
        auto eye = at(s * .468f, .116f, 1.611f);
        float gaze = yaw + s * .879f;
        Vec3 look = forward(gaze) * size;
        r.orb(eye, Vec3 { .176f, .168f, .119f } * size, Midnight, 10, 5, .78f, gaze);
        r.orb(eye + look * .045f, Vec3 { .143f, .125f, .107f } * size, 0xffac07, 10, 6, 1, gaze);
        r.orb(eye + look * .132f, Vec3 { .057f, .102f, .053f } * size, Pupil, 10, 5, 1, gaze);
        r.orb(eye + look * .179f + Up * (.049f * size), Vec3 { .027f, .027f, .027f } * size, Teeth, 6, 4, 1);
        r.sparkle(eye, 0xff8521, .37f * size, int(47 + anger * 62));
        auto brow = at(s * .375f, .158f - .053f * anger, 1.801f), temple = at(s * .613f, .316f, 1.38f);
        r.pole(brow, temple, .034f * size, .084f * size, Midnight, 6, .64f);
        r.pole(brow + Up * (.033f * size), temple + Up * (.071f * size), .014f * size, .033f * size, neon, 5,
            .92f);
        for (int i = 0; i < 3; ++i) {
            auto a = at(s * (.632f + .009f * i), .204f, 1.202f - i * .117f);
            auto b = at(s * (.662f + .009f * i), -.253f, 1.279f - i * .121f);
            r.pole(a, b, .028f * size, .011f * size, Midnight, 4, .92f);
        }
        // Scythe-shaped pectoral fins spread and pitch down on the charge.
        auto shoulder = at(s * .482f, -.114f, .81f), root = at(s * .441f, -.223f, .075f);
        auto elbow = at(s * 1.164f, -.138f - .067f * anger, .095f);
        auto tip = at(s * 1.611f, -.371f + .153f * std::sin(beat - .41f) - .239f * anger, -.736f);
        auto edge = at(s * 1.081f, -.385f, -.211f);
        quad(shoulder, elbow, edge, root, Ocean, .51f);
        r.face(elbow, edge, tip, Midnight, .64f);
        r.pole(elbow, tip, .032f * size, .009f * size, neon, 5, .98f);
        r.sparkle(tip, neon, .38f * size, int(68 + anger * 115));
        // Dorsal fin with a luminous leading edge.
        Vec3 ridge = at(.064f * s, .768f, -.149f), crown = at(.083f * std::sin(beat), 1.34f, -.558f);
        auto back = at(s * .097f, .496f, -.553f), nose = at(s * .128f, .599f, .369f);
        r.face(nose, ridge, back, Ocean, .59f);
        r.face(ridge, crown, back, Midnight, .61f);
        r.face(ridge, nose, crown, streak, .77f);
        r.face(crown, nose, at(0, .646f, .353f), streak, .86f);
        r.face(crown, back, at(0, .493f, -.53f), Ocean, .63f);
        if (s > 0) {
            r.pole(at(0, .646f, .353f), crown, .042f * size, .012f * size, neon, 5, .89f);
            r.sparkle(crown, flare, .519f * size, int(91 + anger * 108));
        }
        // The upper lobe of the tail extends past the lower one.
        float reach = s > 0 ? 1.f : .78f;
        auto base = at(0, .154f * s, -1.661f), notch = at(0, .071f * s, -2.109f);
        auto bend = at(0, .479f * s * reach, -2.098f),
             point = at(0, .959f * s * reach, -2.14f - .853f * reach);
        auto hem = at(0, .29f * s * reach, -2.27f);
        quad(base, bend, hem, at(0, 0, -1.95f), Ocean, .6f);
        r.face(at(0, 0, -1.95f), notch, hem, Midnight, .52f);
        r.face(bend, point, hem, streak, .76f);
        r.pole(bend, point, .037f * size, .013f * size, neon, 5, .93f);
    }
}

namespace {
struct FishColors {
    Color flank, stripe, fin;
};
constexpr FishColors Species[] = { { 0xff771b, 0xfffbe9, 0xee4222 }, { 0x1a61ff, 0x102065, 0xffdb4b },
    { 0xffea31, 0xffac15, 0xff8f27 }, { 0xc040e3, 0xff99eb, 0xff7971 }, { 0x31f7f0, 0x1868bd, 0x9cfff1 },
    { 0x594eff, 0x54fff4, 0xbd77ff } };

void reefFish(Raster& r, Vec3 p, float yaw, float size, float phase, FishColors fish)
{
    float dist = distance(r.eye, p);
    if (dist > 30 || dist < 1.65f || !r.visible(p, .58f * size)) return;
    Vec3 front = forward(yaw) * size, side = right(yaw) * size, high = Up * size;
    float sway = std::sin(phase) * .141f;
    auto nose = p + front * .379f;
    auto root = p - front * .243f + side * (sway * .41f);
    auto tail = p - front * .499f + side * sway;
    for (float sign : { -1.f, 1.f }) {
        Vec3 tip = tail + high * (sign * .161f);
        r.face(root, tip, tail + front * .058f, fish.fin, .78f);
        r.face(root, tip, root + high * (sign * .063f), fish.fin, .76f);
    }
    Vec3 dorsal = p + high * .167f;
    r.face(dorsal, dorsal - front * .124f + high * .088f, root + high * .058f, fish.fin, .81f);
    if (dist > 16 * size) {
        for (float sign : { -1.f, 1.f }) {
            auto gill = p + high * (sign * .164f);
            r.face(nose, gill, p - front * .063f, fish.flank, .71f);
            r.face(p - front * .063f, gill, root, fish.stripe, .75f);
        }
        return;
    }
    // A diamond section and contrasting bars keep the little fish
    // legible even when a whole school is turning together.
    struct Ring {
        float z, height, width;
    };
    constexpr Ring body[] = { { .379f, 0, 0 }, { .19f, .129f, .076f }, { .119f, .159f, .09f },
        { -.059f, .167f, .098f }, { -.132f, .121f, .07f }, { -.243f, .062f, .031f } };
    std::array<Vec3, 4> prev;
    for (int j = 0; j < int(std::size(body)); ++j) {
        auto [z, height, width] = body[j];
        Vec3 at = p + front * z + side * (z < 0 ? -z * 1.68f * sway : 0.f);
        std::array<Vec3, 4> section = { at + high * height, at + side * width, at - high * height,
            at - side * width };
        if (j) {
            for (int i = 0; i < 4; ++i) {
                Color hue = j % 2 ? fish.flank : fish.stripe;
                if (i == 1 || i == 2) hue = mix(hue, Warm, .21f);
                int k = (i + 1) % 4;
                r.face(section[i], section[k], prev[i], hue, .65f);
                if (j > 1) r.face(prev[i], prev[k], section[k], hue, .64f);
            }
        }
        prev = section;
    }
    for (float sign : { -1.f, 1.f }) {
        auto eye = p + front * .237f + high * .026f + side * (sign * .052f);
        r.orb(eye, Vec3 { .025f, .036f, .036f } * size, Pupil, 5, 3, 1, yaw);
        if (dist < 6 * size)
            r.orb(eye + high * .014f + side * (sign * .023f), Vec3 { .011f, .011f, .011f } * size, Ice, 5, 3,
                1);
        auto fin = p + side * (sign * .095f);
        r.face(fin + front * .069f, fin + front * .056f - high * .052f,
            fin + side * (sign * .108f) - front * .124f - high * .059f, fish.fin, .8f);
    }
}
} // namespace

void drawShoals(Raster& r, int zone, float time, Vec3 player)
{
    struct School {
        float radius, depth, start, speed;
        int count, type;
    };
    constexpr School schools[] = { { 16.f, 5.88f, .57f, -.122f, 10, 0 },
        { 18.6f, 4.15f, -.647f, .171f, 8, 2 }, { 11.6f, 8.27f, -.291f, -.201f, 12, 1 },
        { 7.24f, 3.09f, 2.41f, .216f, 9, 3 }, { 21.3f, 8.3f, 2.62f, .164f, 12, 4 },
        { 23.24f, 3.13f, 4.41f, -.112f, 8, 1 }, { 14.17f, 6.38f, -1.77f, .163f, 10, 2 },
        { 19.8f, 9.2f, 1.58f, .119f, 12, 3 } };
    for (auto school : schools) {
        float a = school.start + time * school.speed;
        Vec3 center { school.radius * std::sin(a), school.depth + .65f * std::sin(3 * a),
            school.radius * std::cos(a) };
        if (!r.visible(center, 5.f) || distance(center, r.eye) > 34) continue;
        float yaw = (school.speed > 0 ? Pi * .5f : -Pi * .5f) - a;
        int species = zone == 2 ? 4 + school.type % 2 : zone == 1 ? (school.type + 2) % 6 : school.type;
        for (int i = 0; i < school.count; ++i) {
            float seed = i * 2.411f + school.start;
            float phase = time * 1.56f + seed;
            auto p = center + right(yaw) * (1.462f * std::sin(seed) + .24f * std::cos(phase))
                + Up * (.776f * std::cos(i * 4.67f) + .153f * std::sin(phase))
                + forward(yaw) * ((school.count * .5f - i) * .531f + .27f * std::sin(phase));
            // Scatter around the swimmer and rejoin the moving formation
            // without any persistent simulation state.
            auto d = p - player;
            float scatter = clamp01(1 - distance(p, player) / 3.46f);
            float turn = std::clamp(3 * dot(d, right(yaw)), -1.f, 1.f) * scatter;
            p += normalized(d) * scatter * 2.87f;
            // Leave a clear foreground for the close-up dialogue cameras.
            float clearance = player == r.eye ? 6.6f : 1.75f;
            float size = (.77f + .234f * std::cos(seed)) * clamp01((distance(p, r.eye) - clearance) * .8f);
            if (size < .05f) continue;
            reefFish(r, p, yaw + .22f * std::sin(phase) + turn, size, time * 7.88f + seed, Species[species]);
        }
    }
    if (zone != 2) {
        float a = time * .114f - .43f;
        Vec3 p { std::sin(a) * 17, 10.415f + .531f * std::cos(2 * a), std::cos(a) * 12 };
        auto heading = std::atan2(17 * std::cos(a), 12 * std::sin(a));
        if (distance(p, r.eye) > 4 && distance(p, r.eye) < 34) seaManta(r, p, heading, .834f, time);
    }
}

} // namespace snakecraft::wild
