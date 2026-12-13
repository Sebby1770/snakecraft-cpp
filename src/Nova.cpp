#include "Nova.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {

constexpr Color Indigo = 0x47318e, Violet = 0x7553db, Lilac = 0xb99cff;
constexpr Color Sky = 0x5edcfa, Ice = 0xc7f5ff, Midnight = 0x140f37;

// The star has two raised facets per point. It twinkles as the tail rolls.
void star(Raster& r, Vec3 at, Vec3 axis, Vec3 up, float angle)
{
    Vec3 normal = normalized(cross(axis, up)) * (.38f * length(axis));
    auto corner = [&](int i) {
        float t = angle + i * Pi / 5;
        return at + (axis * std::sin(t) + up * std::cos(t)) * (i % 2 ? .49f : 1.f);
    };
    for (int i = 0; i < 10; ++i) {
        auto a = corner(i), b = corner(i + 1);
        r.face(at + normal, a, b, i % 2 ? 0xffae24 : 0xfff288, .94f);
        r.face(at - normal, a, b, i % 2 ? 0xfff288 : 0xffae24, .94f);
    }
}

} // namespace

void drawNova(Raster& r, Vec3 center, float yaw, float scale, float time)
{
    if (!r.visible(center, 1.55f * scale)) return;
    const auto x = right(yaw) * scale, y = Up * scale, z = forward(yaw) * scale;
    auto p = [&](float side, float above, float ahead) { return center + x * side + y * above + z * ahead; };
    const bool close = distance(r.eye, center) < 6.f * scale;
    auto ball = [&](Vec3 at, Vec3 axes, Color color, float glow = .32f, int detail = 12, float turn = 0) {
        int n = close ? detail : std::max(6, detail / 2);
        r.orb(at, axes * scale, color, n, n / 2, glow, yaw + turn);
    };
    auto taper = [&](Vec3 a, Vec3 b, float start, float end, Color color, float glow = .32f) {
        r.pole(a, b, scale * start, scale * end, color, close ? 9 : 6, glow);
    };

    // A trailing wave sweeps down the tail from the hips to the star.
    auto tail = [&](float t) {
        return p(t * t * (.83f + .11f * std::sin(3 * time - 3 * t)),
            -.09f - .34f * std::sin(Pi * t) + t * t * (-.10f + .09f * std::sin(time * 4 - 4 * t)),
            -.31f - 1.54f * t + .67f * t * t);
    };
    for (int i = 0; i < 16; ++i) {
        float t = i / 16.f;
        float width = .135f - .108f * t;
        taper(tail(t), tail(t + .069f), width, width - .004f, mix(Indigo, Violet, t));
        if (i % 4 == 2) {
            Vec3 q = tail(t) + y * (.64f * width);
            taper(q, q + y * width - z * width, .52f * width, 0, Sky, .72f);
        }
    }
    const auto tip = tail(1);
    auto side = normalized(cross(tip - r.eye, Up));
    auto top = normalized(cross(side, tip - r.eye));
    star(r, tip, side * (.177f * scale), top * (.177f * scale), .27f * std::sin(time * 4));
    r.sparkle(tip, 0xffb93e, .32f * scale, 142);
    for (int i = 0; i < 4; ++i) {
        float a = time * 2 + i * 1.57f;
        Vec3 q = tip + x * (.22f * std::cos(a)) + y * (.22f * std::sin(a)) + z * (.11f * std::cos(2 * a));
        r.sparkle(q, Gold, scale * (.09f + .04f * std::sin(3 * a)), 170, true);
    }

    ball(p(0, -.096f, -.08f), { .268f, .266f, .39f }, Indigo, .29f, 20);
    ball(p(0, -.156f, .062f), { .221f, .218f, .257f }, Sky, .42f, 18);
    ball(p(0, -.147f, .101f), { .193f, .208f, .244f }, Ice, .48f, 18);
    ball(p(0, .124f, .316f), { .362f, .314f, .332f }, Violet, .31f, 28);
    ball(p(0, .009f, .524f), { .248f, .136f, .163f }, Ice, .55f, 20);
    ball(p(0, .049f, .574f), { .197f, .109f, .151f }, 0x91dcff, .48f, 20);

    for (int k = 0; k < 3; ++k) {
        Vec3 spine = p(0, .104f - .037f * k, -.177f - .087f * k);
        taper(spine, spine + y * .117f - z * .084f, .058f, 0, Sky, .56f);
    }
    const float blink = .1f + .9f * clamp01(std::abs(std::fmod(time, 4.2f) - 2.73f) * 10);
    float beat = time * 14.f;
    for (float s : { -1.f, 1.f }) {
        // Shoulder, wrist and three fingers. The tips lag behind the leading
        // edge, curving the membrane through both phases of the wing beat.
        float arm = .53f + .52f * std::sin(beat);
        float hand = .21f + .73f * std::sin(beat - .62f);
        auto root = p(s * .17f, -.018f, .015f);
        auto wrist = root + x * (s * .38f * std::cos(arm)) + y * (.38f * std::sin(arm)) + z * .028f;
        auto point = [&](float span, float back, float drop) {
            float a = hand - drop;
            return wrist + x * (s * span * std::cos(a)) + y * (span * std::sin(a) - back * .45f) - z * back;
        };
        Vec3 edges[] = { point(.59f, .16f, 0), point(.4f, .247f, .15f), point(.43f, .437f, .24f),
            point(.205f, .379f, .35f), point(.142f, .568f, .45f), point(-.028f, .399f, .50f),
            p(s * .16f, -.1f, -.35f) };
        for (int j = 0; j < 6; ++j) {
            Vec3 a = edges[j], b = edges[j + 1];
            Vec3 u = wrist + (a - wrist) * .58f, v = wrist + (b - wrist) * .58f;
            r.face(wrist, u, v, j % 2 ? 0x764ed9 : 0x8962f5, .48f);
            r.face(u, v, a, j % 2 ? 0x4789ef : 0x629cff, .54f);
            r.face(a, b, v, Sky, .72f);
            taper(a, b, .006f, .006f, Indigo);
            if (j % 2 == 0) taper(wrist, a, .023f, .004f, Indigo);
        }
        r.face(root, wrist, edges[6], Indigo);
        taper(root, wrist, .062f, .048f, Violet);
        taper(wrist, edges[0], .044f, .008f, Lilac);
        taper(wrist, wrist + y * .104f + z * .044f, .039f, 0, Gold, .7f);
        r.sparkle(edges[0], Sky, scale * .099f, 130, true);

        // Swept ears, gold-tipped horns and cheek fins.
        Vec3 ear = p(s * .473f, .407f + .024f * std::sin(beat * .5f), .057f);
        Vec3 upper = p(s * .211f, .361f, .224f), base = p(s * .324f, .176f, .241f);
        Vec3 ridge = p(s * .364f, .285f, .246f);
        r.face(ear, upper, ridge, Lilac, .46f);
        taper(ear, upper, .003f, .019f, Lilac);
        r.face(ear, base, ridge, Indigo, .4f);
        r.face(ear, base, upper, Violet, .36f);
        r.face(upper, base, ridge, Violet, .38f);
        r.face(ear, p(s * .363f, .23f, .259f), p(s * .296f, .334f, .271f), Sky, .63f);
        Vec3 horn = p(s * .177f, .446f, .187f);
        taper(p(s * .142f, .349f, .232f), horn, .086f, .062f, 0xe99437, .46f);
        taper(horn, p(s * .206f, .59f, .079f), .062f, 0, 0xffe27a, .68f);
        taper(p(s * .264f, .069f, .318f), p(s * .421f, .118f, .119f), .071f, 0, Sky, .55f);

        // Tucked hind feet and floating, mitten-shaped front paws.
        float kick = .025f * std::sin(time * 5 + s);
        ball(p(s * .173f, -.228f, -.25f), { .127f, .124f, .134f }, Violet);
        ball(p(s * .174f, -.29f + kick, -.333f), { .096f, .108f, .105f }, Lilac);
        Vec3 paw = p(s * .207f, -.257f + kick, .222f);
        taper(p(s * .179f, -.106f, .098f), paw, .09f, .077f, Indigo);
        ball(paw, { .102f, .11f, .102f }, Violet);
        for (int i = -1; i <= 1; ++i)
            ball(paw + x * (i * .044f) + z * .069f - y * .04f, { .024f, .031f, .029f }, Ice, .6f, 8);

        Vec3 eye = p(s * .178f, .169f, .563f);
        float turn = s * .48f;
        auto normal = forward(yaw + turn) * scale;
        auto iris = [&](float height, float depth, Vec3 size, Color color, float light) {
            size.y *= blink;
            ball(eye + normal * depth + y * (height * blink), size, color, light, 18, turn);
        };
        iris(.009f, 0, { .112f, .14f, .083f }, Midnight, .5f);
        iris(-.003f, .012f, { .101f, .126f, .08f }, 0x3c69c8, .6f);
        iris(-.043f, .021f, { .086f, .078f, .072f }, Sky, .77f);
        iris(.018f, .033f, { .088f, .103f, .073f }, 0x0e102f, .73f);
        if (blink > .5f) {
            auto horizontal = right(yaw + turn) * scale;
            auto glint = eye + normal * .096f + y * .058f + horizontal * .025f;
            ball(glint, { .034f, .036f, .031f }, 0xffffff, 1, 10);
            ball(eye + normal * .096f - y * .018f - horizontal * .035f, { .017f, .017f, .016f }, Ice, 1, 8);
        }
        ball(p(s * .255f, .037f, .514f), { .064f, .029f, .036f }, 0xff87b5, .7f, 12, turn);
        ball(p(s * .063f, .087f, .703f), { .014f, .019f, .016f }, Indigo, .4f, 10);
    }
    star(r, p(0, .327f, .57f), x * .064f, (y - z * .7f) * .058f, 0);
    ball(p(0, -.008f, .681f), { .081f, .054f, .033f }, Midnight, .55f, 16);
    ball(p(0, -.033f, .692f), { .054f, .026f, .026f }, 0xff8097, .78f, 14);
}

} // namespace snakecraft::wild
