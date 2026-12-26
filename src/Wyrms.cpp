#include "Wyrms.hpp"

#include <array>

namespace snakecraft::wild {
namespace {
constexpr Color Coal = 0x120d2c, Pearl = 0xfff9ce, GoldLeaf = 0xffaf34;
constexpr Vec3 Across { 1, 0, 0 }, Nose { 0, 0, 1 };
struct Palette {
    Color shadow, scale, light, fringe, core, iris;
};
constexpr Palette breeds[] { { 0x480e36, 0xcb1d30, 0xff6430, 0xffb421, 0xfff282, 0xffb41b },
    { 0x13216b, 0x1465bb, 0x08d5dd, 0x7ffffd, 0xe1ffff, 0x66ffff },
    { 0x221049, 0x5c2ec5, 0xc55dff, 0xff60c1, 0xffe775, 0xffb83a },
    { 0x063f49, 0x039c7c, 0x78df88, 0xffbe28, 0xfffbad, 0x53f4ed } };
Vec3 lerp(Vec3 a, Vec3 b, float k)
{
    return a + (b - a) * k;
}

// Model space points down the flight path (+Z), with ten units per span.
// Keep the eyes fixed to the skull. The caller controls the head motion.
struct Wyrm {
    Raster& r;
    Vec3 head;
    float yaw, unit;
    int kind;
    float time, hurt;
    bool freed;
    const std::vector<Vec3>* trail;
    Palette c = breeds[kind];
    Vec3 side = right(yaw), front = forward(yaw);
    float range = distance(head, r.eye) / unit;
    bool near = range < 19, far = range > 56;
    float beat = time * (kind == 2 ? 3.7f : kind == 1 ? 2.3f : 2.9f);
    Color rim = freed ? Pearl : c.fringe;
    Vec3 dir(Vec3 p) const { return side * p.x + Up * p.y + front * p.z; }
    Vec3 point(Vec3 p) const { return head + dir(p) * unit; }
    Color flash(Color color) const { return hurt > 0 ? mix(color, 0xffefc7, .8f * hurt) : color; }
    void bead(Vec3 p, Vec3 size, Color tone, float emission = .35f, int detail = 14, float turn = 0) const
    {
        int n = near ? detail : far ? 6 : std::min(10, detail);
        r.orb(point(p), size * unit, flash(tone), n, std::max(3, n / 2), emission, yaw + turn);
    }
    void rod(Vec3 a, Vec3 b, float ra, float rb, Color tone, float emission = .38f) const
    {
        r.pole(point(a), point(b), ra * unit, rb * unit, flash(tone), near ? 8 : far ? 4 : 6, emission);
    }
    void star(Vec3 p, float size, Color tone, int opacity = 174) const
    {
        r.sparkle(point(p), tone, size * unit, opacity, true);
    }
    void shard(Vec3 base, Vec3 tip, Vec3 width, Vec3 rise, Color root, Color end) const
    {
        Vec3 ridge = lerp(base, tip, .41f) + rise;
        Vec3 edge = lerp(base, tip, .37f) + rise * .24f;
        auto mid = mix(root, end, .39f);
        for (int sign : { -1, 1 }) {
            auto corner = point(edge + width * sign);
            Color color = sign > 0 ? mix(mid, Pearl, .24f) : mix(mid, c.shadow, .49f);
            r.tintedFace(point(base), corner, point(ridge), root, color, mid, .57f);
            r.tintedFace(point(tip), corner, point(ridge), end, color, mid, .59f);
            if (!far) r.tintedFace(point(base), corner, point(tip), root, color, end, .47f);
        }
    }
    // All ornaments on the back use the same travelling wave as the skin.
    Vec3 spine(float u) const
    {
        if (trail) {
            // Keep the wing roots near the head as rescues lengthen the
            // player. The tail follows every link, including wrapped turns.
            int last = int(trail->size()) - 1;
            float extension = clamp01((u - .33f) / .67f);
            float neck = std::min(23.f, 2.f * last);
            float sample = std::clamp(u * neck + (last - neck) * extension, 0.f, float(last));
            int i = std::min(int(sample), last - 1);
            float v = sample - i;
            auto a = (*trail)[i], b = (*trail)[i + 1];
            Vec3 d = lerp(a, b, v) - head;
            return Vec3 { dot(d, side), d.y, dot(d, front) } / unit;
        }
        float bend = clamp01((u - .15f) * 1.9f);
        return { (.15f + 1.52f * bend) * std::sin(u * 8.3f - 1.87f * time) * clamp01(u * 6),
            -.59f * std::sin(Pi * u)
                + (.21f + 1.26f * bend) * std::sin(2.1f * time - u * 10.7f) * clamp01(u * 7),
            -u * 12 };
    }
    float radius(float u) const { return (.67f - .56f * u) + .27f * std::exp(-62 * (u - .29f) * (u - .29f)); }
    void collar() const
    {
        // The three seals make the binding legible from both sides of a
        // chase. Their metalwork disappears when the wyrm is released.
        float u = .123f;
        auto center = spine(u);
        auto tangent = normalized(spine(u + .012f) - spine(u - .012f));
        auto x = normalized(cross(tangent, Up)), y = cross(x, tangent);
        float width = radius(u) + .052f;
        auto edge = tangent * .211f;
        rod(center - edge, center + edge, width, width, c.shadow);
        for (int sign : { -1, 1 }) {
            auto a = center + edge * sign;
            rod(a - tangent * .046f, a + tangent * .046f, width + .026f, width + .026f, GoldLeaf, .67f);
        }
        if (far) return;
        for (float a : { -.31f, 1.71f, 3.99f }) {
            auto out = x * std::sin(a) + y * std::cos(a);
            auto hinge = x * std::cos(a) - y * std::sin(a);
            auto base = center + out * (width - .036f);
            rod(base, base + out * .164f, .313f, .28f, GoldLeaf, .65f);
            rod(base + out * .16f, base + out * .181f, .237f, .23f, Coal, .61f);
            auto pin = base + out * .20f;
            rod(pin, pin + out * .034f, .146f, .146f, c.core, .96f);
            rod(pin - hinge * .1f, pin + hinge * .1f, .066f, .045f, c.core, .94f);
            star(pin + out * .036f, .29f, c.core);
        }
    }
    void body() const
    {
        constexpr int sides = 16;
        int sections = far ? 16 : near ? 42 : 28;
        if (trail) sections = std::max(sections, int(trail->size()) + 20);
        int step = far ? 2 : 1;
        struct Vertex {
            Vec3 p, n;
        };
        std::array<Vertex, sides + 1> ring { };
        for (int i = 0; i <= sections; ++i) {
            float u = float(i) / sections;
            // Keep the same plate spacing on the neck as the player grows.
            if (trail) u = i <= 14 ? .33f * i / 14 : .33f + .67f * (i - 14) / (sections - 14);
            Vec3 center = spine(u);
            Vec3 tangent = normalized(spine(u + .005f) - spine(u - .005f));
            Vec3 x = normalized(cross(tangent, Up));
            if (length(x) < .5f) x = Across;
            Vec3 y = cross(x, tangent);
            float w = radius(u);
            auto old = ring;
            for (int j = 0; j <= sides; j += step) {
                float a = j * (2 * Pi / sides);
                Vec3 n = x * std::sin(a) + y * std::cos(a);
                ring[j] = { point(center + n * w), dir(n) };
                if (!i || !j) continue;
                auto &a0 = old[j - step], &b0 = old[j], &a1 = ring[j - step], &b1 = ring[j];
                auto outward = a1.n + b1.n;
                // Allow a margin at grazing angles for tapered rings on tight bends.
                auto view = r.eye - a1.p;
                if (dot(outward, view) < -.65f * length(view)) continue;
                int band = std::min(j - step, sides - j);
                auto shade = band >= 6 ? mix(c.fringe, Pearl, i % 2 ? .67f : .36f)
                    : band == 5        ? c.shadow
                    : band == 4        ? c.light
                                       : c.scale;
                r.smoothFace(a0.p, b0.p, b1.p, a0.n, b0.n, b1.n, flash(shade), .35f);
                r.smoothFace(a0.p, b1.p, a1.p, a0.n, b1.n, a1.n, flash(shade), .35f);
            }
            if (i == 0 || i % 2 || i == sections || (!freed && std::abs(u - .123f) < .032f)) continue;
            Vec3 tip = center + y * (w * (kind == 2 ? 2.37f : 1.96f)) + tangent * (w * 1.1f);
            shard(center + y * (w * .82f) - tangent * (w * .41f), tip, tangent * (w * .53f), x * (w * .24f),
                c.shadow, rim);
            if (!far)
                for (int sign : { -1, 1 }) {
                    auto n = x * (.83f * sign) + y * .56f;
                    auto pivot = center + n * w;
                    auto h = x * (-.56f * sign) + y * .83f;
                    shard(pivot - tangent * (w * .73f), pivot + tangent * (w * .87f), h * (w * .38f),
                        n * (w * .15f), c.shadow, c.fringe);
                    auto mark = center + x * (w * sign);
                    rod(mark - tangent * (w * .41f), mark + tangent * (w * .43f), w * .12f, 0, c.core, .92f);
                }
            if (i % 6 == 0) star(tip, .33f * w, c.core, 135);
        }
        auto tail = spine(1);
        auto path = normalized(tail - spine(.975f));
        auto horizontal = normalized(cross(path, Up));
        if (length(horizontal) < .5f) horizontal = Across;
        auto vertical = cross(horizontal, path);
        bead(tail, { .13f, .13f, .13f }, c.fringe, .57f, 8);
        int rays = (kind == 3 || kind == 1) ? 3 : 1;
        for (int j = -rays; j <= rays; ++j) {
            float u = float(j) / rays;
            auto tip = tail + path * (1.48f - .68f * std::abs(u)) + horizontal * (u * .93f)
                + vertical * (.33f * std::sin(beat + u));
            shard(tail - path * .08f, tip, horizontal * .29f, vertical * .23f, c.scale, c.core);
            star(tip, .21f, rim);
        }
    }
    void wing(float s) const
    {
        auto root = spine(.265f);
        auto joint = [&](float x, float y, float z) { return root + Vec3 { s * x, y, z }; };
        float flap = std::sin(beat), flex = std::sin(beat - .72f);
        Vec3 shoulder = joint(.39f, .13f, .28f);
        Vec3 elbow = joint(1.47f, .81f + .53f * flap, -.13f);
        Vec3 wrist = joint(2.65f, 1.84f + flap, .78f);
        rod(shoulder, elbow, .37f, .19f, c.shadow);
        rod(elbow, wrist, .2f, .14f, c.scale);
        rod(elbow + Up * .13f, wrist + Up * .11f, .08f, .063f, rim);
        bead(wrist, { .19f, .21f, .2f }, GoldLeaf, .61f, 8);
        auto claw = wrist + Vec3 { s * .13f, .62f, .17f };
        rod(wrist, claw, .14f, 0, Pearl, .47f);
        star(wrist + Up * .14f, .4f, c.core);
        // Each wing finger moves about the carpal joint. Interpolate their
        // shared edges to keep the sail sealed even at full extension.
        constexpr int count = 6;
        auto tip = [&](int j) {
            float u = float(j) / count;
            if (j == count) return joint(.39f, .02f, -1.93f);
            float angle = std::sin(beat - .8f - u);
            // The ember's wing sweeps high. The tide dragon's is paddle-shaped,
            // the storm dragon's serrated and the jade dragon's feathered.
            float height = kind == 0 ? .64f : kind == 1 ? -.34f : kind == 2 ? (j % 2 ? -.36f : .59f) : .3f;
            float sweep = kind == 0 ? .35f : kind == 1 ? -.65f : kind == 2 ? (j % 2 ? .46f : -.38f) : 0;
            return joint(5.04f - 3.97f * u * u - .29f * flex * flex,
                2.41f - 2.88f * u + (1.44f - u) * angle + height * (1 - u),
                -.26f - 2.74f * std::sin(u * 1.97f) + .62f * flex + sweep);
        };
        auto mid = [&](int j) {
            return j < count ? lerp(wrist, tip(j), .51f) + Vec3 { .23f * s, .29f, 0 } : elbow;
        };
        for (int j = 0; j < count; ++j) {
            Vec3 start = wrist, kn = mid(j), end = tip(j);
            rod(start, kn, .083f, .06f, j == 0 ? c.scale : c.shadow);
            rod(kn, end, .068f, .012f, j == 0 ? rim : c.shadow);
            auto scallop = lerp(lerp(end, tip(j + 1), .54f), wrist, .21f);
            auto base = mix(c.shadow, c.scale, .33f);
            auto color = mix(c.scale, c.light, .62f);
            auto panel = [&](Vec3 a, Vec3 b, Vec3 d, Color ca, Color cb, Color cd) {
                r.tintedFace(point(a), point(b), point(d), ca, cb, cd, .57f);
            };
            panel(start, kn, mid(j + 1), base, color, color);
            if (j == count - 1) {
                panel(start, elbow, shoulder, base, color, base);
                panel(elbow, shoulder, tip(count), color, base, c.light);
            }
            for (int k : { j, j + 1 }) {
                panel(mid(k), scallop, tip(k), color, c.light, rim);
                rod(scallop, tip(k), .034f, .019f, rim, .73f);
            }
            panel(kn, mid(j + 1), scallop, color, color, c.light);
            if (!far) {
                // Small enamelled markings on both sides of the membrane.
                auto center = (kn + mid(j + 1) + scallop) / 3;
                auto edge = mid(j + 1) - kn;
                auto vertical = scallop - center;
                for (int k : { -1, 1 }) {
                    Vec3 anchor = center + normalized(cross(edge, vertical)) * (k * .011f);
                    if (dot(dir(anchor - center), r.eye - point(center)) <= 0) continue;
                    Vec3 wide = edge * .219f;
                    for (int j : { -1, 1 }) {
                        auto top = point(anchor - vertical * .48f);
                        auto base = point(anchor + vertical * .57f);
                        r.tintedFace(top, point(anchor + wide * j), base, c.scale, c.fringe, c.core, .8f);
                    }
                }
                auto thorn = end + Vec3 { (1 - j * .17f) * s * .35f, .28f, -.43f };
                if (kind == 0 || kind == 2) {
                    if (kind == 2) thorn += Up * (j % 2 ? -.5f : .5f);
                    rod(end, thorn, .087f, 0, rim, .64f);
                    if (kind == 0) {
                        float age = std::fmod(time * .8f + .361f * j, 1.f);
                        star(
                            thorn + Up * (age * .61f) - Nose * age, .23f * age, c.core, int(170 * (1 - age)));
                    }
                }
                if (kind == 1 || kind == 3) {
                    Vec3 feather = end + Vec3 { (.8f - j * .21f) * s * .67f, -.3f, -.84f };
                    shard(lerp(end, kn, .75f), feather, normalized(tip(j + 1) - end) * .38f, Up * .25f,
                        c.scale, rim);
                }
                star(end, .22f, c.core, 121);
            }
        }
        for (int j = 0; j < 5; ++j) {
            auto base = lerp(elbow, wrist, j * .21f);
            auto end = base + Vec3 { .69f * s, .38f + .14f * j, -.35f };
            shard(base, end, Vec3 { -.18f * s, .18f, 0 }, Nose * .18f, c.scale, rim);
        }
    }
    void ribbons(float s) const
    {
        // The trails run back along the relative wind. Phase lags with length.
        Vec3 last { .545f * s, -.26f, 1.11f };
        for (int j = 1; j <= 18; ++j) {
            float u = j / 18.f;
            auto wind = .28f * std::sin(beat - u * 6);
            auto arc = kind == 1 ? .52f * std::sin(u * 5 + 2.3f) : -.14f;
            Vec3 next { s * (.545f + 1.26f * std::sin(u * 2.32f) + u * wind), -.26f + u * (wind - .41f + arc),
                1.11f - 3.55f * u * u };
            rod(last, next, .045f - u * .022f, .042f - u * .022f, rim, .69f);
            if (j % 6 == 0) {
                bead(next, { .075f, .075f, .075f }, kind == 1 ? Pearl : GoldLeaf, .71f, 8);
                star(next, .15f, c.core, 128);
            }
            last = next;
        }
    }
    void eye(float s) const
    {
        float turn = .52f * s;
        Vec3 axis { std::sin(turn), 0, std::cos(turn) };
        Vec3 glance { std::cos(turn), 0, -std::sin(turn) };
        Vec3 origin { .535f * s, .11f, .618f };
        float open = .13f + .87f * clamp01((1 - std::cos(1.69f * time + 2.10f)) * 24);
        auto pupil = origin - glance * (.06f * s);
        auto lens = [&](Vec3 center, float depth, float w, float h, float d, Color shade, float glow) {
            bead(center + axis * depth, { w, h * open, d }, shade, glow, near ? 22 : 12, turn);
        };
        lens(origin, 0, .336f, .347f, .203f, Coal, .42f);
        if (open > .41f) {
            lens(origin, .08f, .29f, .303f, .164f, freed ? Pearl : c.iris, .83f);
            lens(pupil, .132f, freed ? .239f : .146f, .281f, .139f, Coal, .51f);
            if (!far) {
                bead(pupil + axis * .267f + Up * (.106f * open) - glance * .07f,
                    { .077f, .08f * open, .053f }, 0xffffff, 1, 10, turn);
                bead(pupil + axis * .259f - Up * (.113f * open) + glance * .07f,
                    { .036f, .037f * open, .035f }, c.core, 1, 8, turn);
            }
        }
        if (freed) {
            auto arch = origin + Up * .39f;
            rod(arch - glance * .19f, arch, .048f, .066f, c.shadow);
            rod(arch + glance * .19f, arch, .048f, .066f, c.shadow);
            return;
        }
        auto a = origin - glance * (s * .286f) + Up * .135f + axis * .177f;
        auto b = origin + glance * (s * .15f) + Up * .33f + axis * .135f;
        auto d = origin + glance * (s * .571f) + Up * .64f - axis * .23f;
        rod(a, b, .061f, .149f, c.shadow);
        rod(b, d, .15f, .007f, c.shadow);
        rod(a + Up * .057f, b + Up * .10f, .035f, .065f, rim, .57f);
        rod(b + Up * .10f, d, .065f, .009f, rim, .57f);
    }
    void horn(float s) const
    {
        auto root = Vec3 { .555f * s, .52f, -.146f };
        auto elbow = root + Vec3 { .45f * s, .49f, -.46f };
        auto tip = root + Vec3 { .6f * s, 1.24f, -1.17f };
        if (kind == 1) {
            elbow += Vec3 { .14f * s, -.12f, 0 };
            tip += Vec3 { .48f * s, -.39f, -.5f };
        }
        if (kind == 2) {
            elbow += Vec3 { .34f * s, .06f, 0 };
            tip += Vec3 { .61f * s, -.1f, -.13f };
        }
        if (kind == 3) {
            elbow += Up * .13f;
            tip += Up * .42f;
        }
        rod(root, elbow, .29f, .149f, c.shadow);
        if (kind == 0) {
            Vec3 shoulder = lerp(elbow, tip, .58f) + Vec3 { .15f * s, -.06f, 0 };
            rod(elbow, shoulder, .15f, .095f, GoldLeaf, .57f);
            rod(shoulder, tip, .097f, 0, Pearl, .69f);
            if (!far)
                for (int i = 0; i < 6; ++i) {
                    float age = std::fmod(time * 1.1f + i * .167f, 1.f);
                    Vec3 spark = lerp(elbow, tip, i * .18f)
                        + Vec3 { .23f * s * std::sin(i + time * 4), age * .56f, -age * .77f };
                    star(spark, .17f, GoldLeaf, int(194 * (1 - age)));
                }
        } else
            rod(elbow, tip, .15f, 0, rim, .55f);
        for (int j = 0; j < 3; ++j) {
            auto dir = elbow - root;
            auto a = root + dir * (.13f + .28f * j);
            rod(a, a + dir * .103f, .296f - j * .04f, .286f - j * .04f, GoldLeaf, .64f);
        }
        if (kind == 3 || kind == 1) {
            for (int j = 0; j < 2; ++j) {
                auto base = lerp(elbow, tip, .31f * j);
                auto prong = base + Vec3 { (j ? .17f : .43f) * s, .48f + j * .15f, .13f };
                rod(base, prong, .108f, 0, c.core, .53f);
            }
        }
        if (kind == 2) {
            auto fork = elbow + Vec3 { -.32f * s, .27f, -.13f };
            rod(elbow, fork, .13f, .106f, c.fringe, .71f);
            auto farTip = tip + Up * .43f;
            rod(fork, farTip, .114f, 0, c.core, .73f);
            if (!far) {
                auto last = farTip;
                for (int n = 1; n <= 9; ++n) {
                    float u = n / 9.f;
                    auto end = lerp(farTip, tip, u);
                    end.x += s * .105f * std::sin(13 * time + 2.67f * n) * std::sin(u * Pi);
                    rod(last, end, .014f, .014f, Pearl, .92f);
                    last = end;
                }
            }
        }
        if (kind == 0) rod(elbow, elbow + Vec3 { .47f * s, .25f, -.39f }, .135f, 0, c.light);
        star(tip, .26f, c.core);
    }
    void mask() const
    {
        bead({ }, { .95f, .806f, .926f }, c.scale, .38f, 24);
        auto brow = Vec3 { 0, .628f, .687f };
        for (float s : { -1.f, 1.f }) {
            horn(s);
            for (int j = 0; j < 4; ++j) {
                auto start = Vec3 { s * .67f, .23f - .18f * j, -.04f };
                auto end
                    = Vec3 { s * (1.61f - .104f * j), .56f - .48f * j + .066f * std::sin(beat + j), -.73f };
                if (kind == 1) end.x += s * .28f;
                if (kind == 3) end.y += .25f;
                shard(start, end, Vec3 { .06f * s, .353f, 0 }, Vec3 { .24f * s, .03f, .42f }, c.shadow, rim);
            }
            eye(s);
            for (int j = 0; j < 3; ++j) {
                auto spot = Vec3 { s * (.80f + .045f * j), -.18f + .074f * j, .47f - .16f * j };
                bead(spot, { .066f, .042f, .066f }, c.fringe, .72f, 7);
            }
            rod({ 0, .31f, .91f }, brow + Across * (s * .37f), .065f, .024f, rim, .58f);
        }
        // A cut jewel with a metal bezel forms the focal point of the mask.
        auto gem = [&](float w, float h, Vec3 center, Color left, Color right) {
            auto a = point(center + Up * h - Nose * (h * .69f)),
                 b = point(center - Up * h + Nose * (h * .49f));
            auto mid = point(center + Nose * (w * .58f));
            for (float s : { -1.f, 1.f }) {
                auto side = point(center + Across * (s * w));
                Color tone = s > 0 ? right : left;
                r.tintedFace(a, side, mid, Pearl, tone, tone, .82f);
                r.tintedFace(b, side, mid, c.shadow, tone, Pearl, .7f);
            }
        };
        gem(.26f, .378f, brow, 0xff7d21, GoldLeaf);
        gem(.186f, .279f, brow + Nose * .064f, freed ? 0x44ffd5 : c.core, freed ? 0x11ae96 : c.iris);
        star(brow + Nose * .19f, .28f, c.core, 162);
        float gap = freed ? .07f : .135f + .16f * (.5f + .5f * std::sin(beat)) + .09f * hurt;
        bead({ 0, -.486f, .925f }, { .576f, .168f + gap * .46f, .525f }, Coal, .42f, 16);
        if (!far) {
            bead({ 0, -.494f - gap * .67f, 1.32f }, { .381f, .055f, .136f }, freed ? 0xf28d77 : 0xa9375b,
                .48f, 14);
            for (int j = 0; j < 4; ++j) {
                auto spot = Vec3 { (j - 1.5f) * .13f, .074f, .918f };
                bead(spot, { .05f, .027f, .078f }, c.fringe, .58f, 8);
            }
        }
        bead({ 0, -.569f - gap, .895f }, { .576f, .17f, .602f }, mix(rim, Pearl, .58f), .33f, 18);
        bead({ 0, -.50f - gap, .921f }, { .524f, .116f, .528f }, 0xec3e59, .31f, 16);
        bead({ 0, -.218f, .984f }, { .659f, .33f, .601f }, c.light, .37f, 22);
        for (float s : { -1.f, 1.f }) {
            auto pit = Vec3 { .268f * s, -.135f, 1.496f };
            if (!far)
                bead(pit - Nose * .016f, { .116f, .09f, .046f }, mix(c.light, c.core, .31f), .49f, 14,
                    .41f * s);
            bead(pit, { .088f, .067f, .04f }, c.shadow, .26f, 10, .41f * s);
            auto fang = Vec3 { .416f * s, -.39f, 1.31f };
            rod(fang, fang - Up * (freed ? .21f : .348f) + Nose * .05f, .091f, 0, Pearl, .6f);
            if (!freed)
                rod({ s * .212f, -.52f - gap, 1.413f }, { s * .199f, -.38f - gap, 1.479f }, .066f, 0, Pearl,
                    .52f);
            if (!far && (kind == 1 || kind == 3)) ribbons(s);
        }
    }
    void draw() const
    {
        body();
        if (!freed) collar();
        for (float s : { -1.f, 1.f })
            wing(s);
        mask();
        if (hurt > .01f) star({ 0, 0, 1.7f }, 1.67f, c.core, int(hurt * 204));
    }
};
} // namespace
void drawWyrm(Raster& r, Vec3 head, float yaw, float size, int kind, float t, float hurt, bool freed,
    const std::vector<Vec3>* trail)
{
    if (trail && trail->size() < 2) trail = nullptr;
    if (size <= 0 || (!trail && !r.visible(head - forward(yaw) * (.59f * size), .86f * size))) return;
    Wyrm { r, head, yaw, size * .1f, std::clamp(kind, 0, 3), t, clamp01(hurt), freed, trail }.draw();
}

// The streams frame the targets. Once the blast reaches maximum range,
// the wake clears from the mouth outwards.
void dragonBreath(Raster& r, Vec3 head, float yaw, int kind, float t, float life)
{
    if (!(life > 0)) return;
    kind = std::clamp(kind, 0, 3);
    life = clamp01(life);
    const auto& c = breeds[kind];
    const auto front = forward(yaw), side = right(yaw);
    if (!r.visible(head + front * 35, 38)) return;
    const auto mouth = head + front * 1.06f - Up * .38f;
    const float end = .036f + .964f * clamp01((1 - life) * 3.25f);
    const float start = 1 - clamp01(2.67f * life);
    const float energy = clamp01(7 * life);
    Color hot = kind == 2 ? 0xffecff : c.core;
    Color edge = kind == 1 || kind == 3 ? c.scale : c.light;
    if (start == 0) r.sparkle(mouth + front * .75f, c.fringe, .83f, 192);
    for (float s : { -1.f, 1.f }) {
        // Two bright, rolling strands per side. The leading ones sweep the
        // outer 21 degree arc and the others spiral inside the cone.
        for (int outer : { 0, 1 }) {
            float angle = s * (outer ? 21 : 13) * Pi / 180;
            auto ray = front * std::cos(angle) + side * std::sin(angle);
            Vec3 last, rim;
            int steps = 2 + int(30 * (end - start));
            for (int i = 0; i <= steps; ++i) {
                float v = float(i) / steps;
                float u = start + (end - start) * v;
                float wave = u * 19 - t * 19 + Pi * outer + .45f * s;
                float amp = (.31f + 2 * u) * clamp01(9 * u);
                float sway = std::cos(wave);
                float lift = std::sin(wave);
                if (kind == 0) {
                    lift += .43f * std::sin(2.4f * wave);
                } else if (kind == 1) {
                    amp *= .39f;
                } else if (kind == 2) {
                    sway = std::sin(91 * u - 22 * t + outer + s);
                    lift = std::cos(75 * u - 19 * t + outer - s);
                }
                Vec3 p = mouth + ray * (64 * u) + (side * (s * sway) + Up * lift) * amp;
                float taper = clamp01(5 * (1 - v)) * clamp01(9 * v + 1 - 5 * start);
                float width = energy * taper * (outer ? 1 : .49f) * (.144f + .48f * u);
                if (kind == 0) width *= 2.12f + .84f * std::cos(1.6f * wave);
                if (kind == 1) width *= 1.48f;
                if (kind == 2) width *= .72f;
                auto extent = normalized(cross(ray, p - r.eye)) * width;
                if (i) {
                    for (float sign : { -1.f, 1.f }) {
                        auto a = last + rim * sign, b = p + extent * sign;
                        r.tintedFace(last, a, p, hot, edge, hot, 1);
                        r.tintedFace(p, a, b, hot, edge, edge, 1);
                    }
                }
                if (outer && width > .01f) r.sparkle(p, edge, 1 + 4 * u, int(116 * energy * taper));
                rim = extent;
                last = p;
            }
        }

        // Fragments move through the wake independently of the strands.
        for (int j = 0; j < 43; ++j) {
            float seed = j * 1.7391f + s;
            float v = t * (1.47f + .18f * (j % 3)) + j * .61803f;
            float u = v - std::floor(v);
            if (u <= start || u >= end) continue;
            float scale = energy * (.41f + 1.66f * u) * clamp01(13 * std::min(u - start, end - u));
            float a = seed + t * 9;
            float spread = s * (.252f + .114f * std::sin(seed));
            auto ray = normalized(front + side * spread);
            auto across = side * std::cos(a) + Up * std::sin(a);
            auto p = mouth + ray * (64 * u) + across * (4.4f * u);
            auto d = across * scale;
            if (kind == 2) {
                auto elbow = p - ray * (2 * scale) + d;
                r.pole(p - ray * (4 * scale), elbow, 0, .12f * scale, edge, 4, 1);
                r.pole(elbow, p, .12f * scale, 0, hot, 4, 1);
            } else {
                // Flames stream back, frost forms long prisms, leaves tumble.
                auto tip = p + d * 1.64f;
                if (kind == 0) tip = p - ray * (2.4f * scale) + d;
                if (kind == 1) tip = p + ray * (2.2f * scale) + d * .53f;
                auto mid = lerp(p, tip, .37f);
                auto w = normalized(cross(tip - p, p - r.eye)) * ((kind == 1 ? .27f : .51f) * scale);
                r.tintedFace(p, mid + w, tip, hot, edge, c.fringe, 1);
                r.tintedFace(p, mid - w, tip, c.fringe, c.scale, edge, 1);
            }
            r.sparkle(p, c.fringe, .87f * scale, int(202 * energy), energy > .65f && j % 4 == 0);
        }
    }
}
} // namespace snakecraft::wild
