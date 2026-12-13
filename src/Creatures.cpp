#include "Creatures.hpp"

#include <cmath>

namespace snakecraft::wild {
namespace {

constexpr Color Onyx = 0x21152f, Brass = 0xdb7821, Sun = 0xffca43, Ruby = 0xff2253;

Vec3 floorAt(Vec3 p, float height)
{
    return { p.x, ground(p.x, p.z) + height, p.z };
}

// All three creatures face along z. Keep their features and animation in
// local units, including the larger version of the cobra's skeleton.
struct Model {
    Raster& r;
    const Enemy& enemy;
    float scale;
    bool close;
    Vec3 x, y, z;

    Model(Raster& raster, const Enemy& e, float size)
        : r(raster)
        , enemy(e)
        , scale(size)
        , close(distance(r.eye, e.pos) < 16.f * size)
        , x(right(e.yaw) * size)
        , y(Up * size)
        , z(forward(e.yaw) * size)
    {
    }

    void ball(Vec3 p, Vec3 size, Color c, float light = .25f, int sides = 10, float turn = 0) const
    {
        int n = close ? sides : std::max(6, sides / 2);
        r.orb(p, size * scale, c, n, n / 2, light, enemy.yaw + turn);
    }

    void limb(Vec3 a, Vec3 b, float start, float end, Color c, float light = .25f) const
    {
        r.pole(a, b, start * scale, end * scale, c, close ? 8 : 5, light);
    }

    void eyes(Vec3 face, float width, Color color) const
    {
        for (float side : { -1.f, 1.f }) {
            Vec3 eye = face + x * (side * width);
            Vec3 normal = forward(enemy.yaw + side * .45f) * scale;
            ball(eye, { .15f, .135f, .086f }, Onyx, .32f, 12, side * .45f);
            ball(eye + normal * .03f, { .121f, .1f, .078f }, color, 1, 12, side * .45f);
            ball(eye + normal * .094f, { .029f, .09f, .024f }, Onyx, .5f, 8, side * .45f);
            limb(eye - x * (.116f * side) + y * .022f + normal * .083f, eye + x * (.176f * side) + y * .151f,
                .034f, .072f, Onyx);
            if (dot(r.eye - eye, normal) > 0) r.sparkle(eye + normal * .11f, color, .24f * scale, 95);
        }
    }

    void beetle(float time, float wind, float dash) const;
    void cobra(float time, float wind, float dash) const;
    void crown(Vec3 head) const;
};

void Model::beetle(float time, float wind, float dash) const
{
    float gait = 13 * time;
    float stride = enemy.stun > 0 ? 0 : 1 - wind;
    Vec3 thorax = enemy.pos + y * (.53f + .038f * stride * std::sin(2 * gait) - .105f * wind);
    Vec3 head = thorax + z * (.58f + .12f * dash);
    ball(thorax, { .56f, .34f, .81f }, Onyx, .18f, 14);
    ball(head, { .45f, .36f, .4f }, 0xa32024, .35f, 14);
    ball(head + z * .165f - y * .046f, { .41f, .285f, .31f }, 0x421528);
    eyes(head + z * .385f + y * .029f, .208f, 0xffeb52);
    for (float side : { -1.f, 1.f }) {
        Vec3 out = x * side;
        // The two outer legs share a footfall with the opposite middle leg.
        for (int i = -1; i <= 1; ++i) {
            float phase = (i == 0 ? -side : side) * stride;
            Vec3 hip = thorax + out * .33f + z * (.39f * i);
            Vec3 knee =
                hip + out * (.39f + .06f * wind) + y * (.05f + .09f * phase * std::sin(gait)) + z * (.2f * i);
            Vec3 foot = floorAt(knee + out * .17f + z * (.13f * i + .21f * phase * std::cos(gait)),
                .012f + .16f * std::max(0.f, phase * std::sin(gait)));
            limb(hip, knee, .092f, .076f, Onyx);
            limb(knee, foot, .106f, .018f, 0x361830);
            ball(knee, { .128f, .124f, .128f }, 0xf04c20, .34f, 8);
        }
        // Paired enamel wing cases with a ridge of tipped thorns.
        Vec3 shell = thorax + out * .256f - z * .175f;
        ball(shell, { .364f, .369f, .68f }, 0xff791c, .44f, 14);
        ball(shell + y * .091f, { .352f, .403f, .67f }, 0xec2c19, .48f, 14);
        for (int i = -1; i <= 1; ++i) {
            Vec3 root = shell + out * .114f + y * (.427f - .076f * i * i) + z * (.32f * i);
            Vec3 spike = y * (.36f - .054f * i * i) + out * .215f - z * .18f;
            limb(root - y * .045f, root + spike * .59f, .145f, .057f, 0x60152b);
            limb(root + spike * .59f, root + spike, .061f, 0, 0xffbb39, .66f);
        }
        Vec3 jaw = head + out * .248f + z * .25f - y * .145f;
        Vec3 hinge = jaw + out * (.074f + .092f * wind) + z * .285f;
        limb(jaw, hinge, .12f, .077f, 0x521b2a);
        limb(hinge, hinge + z * .16f + y * .14f - out * .177f, .081f, 0, Ivory, .46f);
    }
    Vec3 horn = head + y * .265f + z * .18f;
    limb(horn, horn + y * .48f + z * .21f, .161f, 0, 0xff8116, .58f);
}

void Model::crown(Vec3 head) const
{
    Vec3 rim = head + y * .32f;
    r.pole(rim - y * .125f, rim, .38f * scale, .43f * scale, Brass, 16, .55f);
    r.pole(rim - y * .061f, rim, .438f * scale, .431f * scale, Sun, 16, .66f);
    auto radial = [&](float angle) { return x * std::sin(angle) + z * std::cos(angle); };
    for (int i = 0; i < 8; ++i) {
        float a = i * Pi / 4;
        Vec3 axis = radial(a);
        Vec3 peak = rim + axis * .548f + y * (i == 0 ? .404f : i % 2 ? .186f : .29f);
        Vec3 mid = rim + axis * .458f - y * .035f;
        for (float side : { -1.f, 1.f }) {
            Vec3 valley = rim + radial(a + side * Pi / 8) * .425f - y * .022f;
            r.face(mid, valley, peak, side > 0 ? 0xffeb79 : 0xffae23, .67f);
        }
        ball(peak, { .036f, .04f, .036f }, 0xffef9a, .86f, 8);
    }
    Vec3 jewel = rim + z * .484f + y * .083f;
    ball(jewel, { .119f, .169f, .081f }, Brass, .52f, 8);
    ball(jewel + z * .03f, { .09f, .136f, .084f }, Ruby, .87f, 8);
    if (dot(r.eye - head, z) > 0) r.sparkle(jewel + z * .109f, 0xff6f72, .24f * scale, 152, true);
}

void Model::cobra(float time, float wind, float dash) const
{
    bool king = enemy.kind == EnemyKind::King;
    Color skin = king ? 0x0e495d : 0x6b2abc;
    Color edge = king ? Sun : 0xff55ba;
    Color scales = king ? 0x17898a : 0xb475ff;
    float wave = time * (king ? 2.9f : 4.6f);
    float sway = .145f * std::sin(wave) * (1 - wind);
    float height = 1.45f + .054f * std::cos(wave) + .11f * wind - .38f * dash;
    Vec3 hood = enemy.pos + x * sway + y * height + z * (.4f * dash - .165f * wind);
    Vec3 head = hood + z * .295f;

    // The wave travels from the lifted chest to the tapered tip. Keep the
    // trailing segments on the hillside even when the hood lunges forward.
    Vec3 prev = enemy.pos + y * .21f;
    int links = close ? 16 : 9;
    for (int i = 1; i <= links; ++i) {
        float t = float(i) / links;
        float radius = .244f - .216f * t;
        Vec3 next = enemy.pos - z * (2.42f * t)
            + x * ((.62f - .32f * dash) * std::sin(8.f * t - wave) * std::min(1.f, 4 * t));
        next = floorAt(next, radius * scale);
        r.disc(next, radius * 1.1f * scale, radius * 1.1f * scale, Onyx, 112);
        limb(prev, next, radius + .216f / links, radius, i % 4 == 0 ? edge : skin);
        ball(next, { radius, radius, radius }, skin, .25f, 6);
        prev = next;
    }
    auto throat = [&](float t) {
        return enemy.pos + (hood - enemy.pos) * t + z * (.155f * std::sin(t * 2 * Pi));
    };
    for (int i = 0; i < 8; ++i) {
        Vec3 at = throat(.14f + i * .108f);
        ball(at, { .267f, .254f, .256f }, skin);
        ball(at + z * .159f, { .218f, .132f, .139f }, king ? 0xffbe5a : 0xf8a2cc, .43f);
    }

    for (float side : { -1.f, 1.f }) {
        Vec3 out = x * side;
        // A broad, flared hood with a raised rim and matching eyespots.
        Vec3 flare = hood + out * (.453f + .066f * wind) - y * .25f - z * .129f;
        ball(flare, { .513f, .653f, .198f }, Onyx, .25f, 16);
        ball(flare + z * .024f, { .478f, .612f, .21f }, edge, .6f, 16);
        ball(flare + z * .041f, { .421f, .537f, .219f }, skin, .4f, 16);
        Vec3 spot = flare + out * .176f + z * .215f;
        ball(spot, { .157f, .215f, .061f }, edge, .6f);
        ball(spot + z * .023f, { .117f, .176f, .055f }, Onyx);
        ball(spot + z * .059f, { .048f, .117f, .033f }, king ? Aqua : 0xff71e7, .95f, 8);
        if (dot(r.eye - flare, z) < scale) {
            Vec3 back = flare - z * .065f;
            ball(back, { .438f, .57f, .166f }, edge, .55f, 12);
            ball(back - z * .041f, { .37f, .494f, .156f }, skin, .34f, 12);
            Vec3 emblem = back - z * .184f;
            for (float sign : { -1.f, 1.f }) {
                r.face(emblem + y * .305f, emblem - y * .305f, emblem + out * (.163f * sign) - z * .035f,
                    sign < 0 ? scales : edge, .62f);
            }
        }
        if (king) {
            for (int i = -1; i <= 1; ++i) {
                Vec3 base = flare + out * (.447f - .047f * i * i) + y * (.285f * i);
                limb(base, base + out * .204f + y * (.22f + .12f * i) - z * .095f, .108f, 0, Sun, .63f);
            }
        }
    }
    ball(head, { .533f, .356f, .474f }, skin, .32f, 16);
    ball(head - y * .178f + z * .256f, { .372f, .165f, .332f }, Onyx);
    ball(head + z * .357f - y * .069f, { .319f, .14f, .269f }, scales, .39f, 12);
    eyes(head + z * .365f + y * .06f, .283f, king ? Ruby : 0xe1ff46);
    for (float side : { -1.f, 1.f }) {
        Vec3 out = x * side;
        Vec3 fang = head + out * .201f + z * .493f - y * .122f;
        limb(fang, fang - y * .257f - out * .047f + z * .017f, .069f, 0, Ivory, .67f);
        ball(head + out * .108f + z * .593f - y * .058f, { .029f, .041f, .03f }, Onyx, .25f, 6);
    }
    float flick = .16f + .103f * std::sin(13 * time);
    Vec3 mouth = head + z * .53f - y * .235f;
    Vec3 fork = mouth + z * flick - y * .052f;
    limb(mouth, fork, .034f, .019f, Ruby, .77f);
    for (float side : { -1.f, 1.f })
        limb(fork, fork + x * (.056f * side) + z * .11f, .021f, 0, Ruby, .8f);
    if (king) {
        crown(head);
        Vec3 clasp = throat(.51f) + z * .298f;
        for (float side : { -1.f, 1.f }) {
            Vec3 top = throat(.63f) + x * (.27f * side) + z * .055f;
            limb(clasp, top, .061f, .041f, Sun, .65f);
        }
        ball(clasp, { .149f, .184f, .076f }, Brass, .61f, 8);
        ball(clasp + z * .025f, { .127f, .157f, .072f }, Sun, .72f, 8);
        ball(clasp + z * .063f, { .091f, .121f, .062f }, Ruby, .95f, 8);
    }
}

void warning(Raster& r, const Enemy& e, float size)
{
    // The warning follows the terrain. The narrowing ring counts down to
    // the dash and the chevrons point along the coming charge.
    const float progress = clamp01(1.f - e.windup);
    const float radius = size * (1.86f - .59f * progress);
    Color hot = mix(0xff8721, Ruby, progress);
    auto rim = [&](int index, float offset) {
        return floorAt(e.pos + forward(index * Pi / 20) * (radius + offset * size), .128f);
    };
    for (int i = 0; i < 40; ++i) {
        Vec3 a = rim(i, 0), b = rim(i + 1, 0), c = rim(i, -.118f), d = rim(i + 1, -.118f);
        Color tint = i % 5 ? hot : Ivory;
        r.face(a, b, c, tint, 1);
        r.face(b, c, d, tint, 1);
    }
    for (int i = 0; i < 3; ++i) {
        Vec3 tip = e.pos + forward(e.yaw) * (radius + .69f * size + .62f * i);
        Vec3 a = floorAt(tip, .15f);
        Vec3 b = floorAt(tip - forward(e.yaw) * .23f, .15f);
        for (float side : { -1.f, 1.f }) {
            Vec3 end = tip + right(e.yaw) * (.46f * side) - forward(e.yaw) * .44f;
            r.face(a, b, floorAt(end, .15f), i == 1 ? Ivory : hot, 1);
        }
    }
}

} // namespace

void drawEnemy(Raster& r, const Enemy& enemy, float time)
{
    const bool king = enemy.kind == EnemyKind::King;
    const bool beetle = enemy.kind == EnemyKind::Beetle;
    const float size = king ? 2.12f : 1.f;
    if (!r.visible(enemy.pos + Up * size, 3.1f * size)) return;

    const bool stunned = enemy.stun > 0;
    const float wind = !stunned && enemy.windup > 0 ? 1.f - .62f * clamp01(enemy.windup) : 0.f;
    const float dash = stunned ? 0.f : clamp01(enemy.charge * 8);
    Model model(r, enemy, size);
    r.disc(enemy.pos, .86f * size, .83f * size, Onyx, 70);
    r.disc(enemy.pos, .54f * size, .56f * size, Onyx, 130);
    if (stunned) {
        float height = beetle ? 1.55f : king ? 2.42f : 2.13f;
        for (int i = 0; i < 3; ++i) {
            float a = time * 5 + i * 2 * Pi / 3;
            Vec3 point = enemy.pos + size * (forward(a) * .53f + Up * (height + .118f * std::sin(a)));
            auto corner = [&](int j) {
                float t = j * Pi / 5 + .3f * std::cos(a);
                return point + (r.side * std::sin(t) + r.up * std::cos(t)) * (j % 2 ? .057f : .135f) * size;
            };
            for (int j = 0; j < 10; ++j)
                r.face(point, corner(j), corner(j + 1), j % 2 ? Sun : Ivory, 1);
            r.sparkle(point, Sun, .24f * size, 80);
        }
    } else if (wind > 0) {
        warning(r, enemy, size);
    } else if (dash > 0) {
        for (int i = 0; i < 8; ++i) {
            float t = std::fmod(time * 2.75f + .382f * i, 1.f);
            Vec3 p = enemy.pos + model.x * (i % 2 ? .67f : -.67f) - model.z * (1.95f * t)
                + model.y * (.34f + .19f * (i % 3));
            model.limb(p, p - model.z * .56f, .024f * (1 - t), 0, Sun, 1);
            r.sparkle(p, 0xff6327, .21f * size, int(180 * (1 - t)));
        }
    }
    if (beetle)
        model.beetle(time, wind, dash);
    else
        model.cobra(time, wind, dash);
}

} // namespace snakecraft::wild
