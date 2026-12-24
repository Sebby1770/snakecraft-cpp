#include "Starfall.hpp"

namespace snakecraft::wild {

void PhotoLens::adjust(float turn, float tilt, float zoom)
{
    yaw = std::remainder(yaw + turn, 2 * Pi);
    pitch = std::clamp(pitch + tilt, -.12f, 1.46f);
    distance = std::clamp(distance + zoom, 3.2f, 17.f);
}

void starGem(Raster& r, Vec3 center, float radius, float time)
{
    // A faceted, bevelled gold star. Keep the silhouette legible from every direction.
    auto side = r.side * std::cos(.39f * std::sin(time * 1.86f)) + r.aim * (.38f * std::sin(time * 1.86f));
    auto ridge = [&](int i) {
        float a = i * Pi / 5.f + .14f * std::sin(time * 1.6f);
        return (side * std::sin(a) + Up * std::cos(a)) * ((i % 2 ? .51f : 1.f) * radius);
    };
    for (int i = 0; i < 10; ++i) {
        Vec3 a = ridge(i), b = ridge(i + 1);
        Vec3 apex = center - r.aim * (.31f * radius);
        Vec3 u = center + a * .81f - r.aim * (.12f * radius), v = center + b * .81f - r.aim * (.12f * radius);
        r.face(apex, u, v, i % 2 ? 0xffc11f : 0xfff284, .96f);
        r.face(center + a, u, v, i % 2 ? 0xff941c : 0xffffce, .96f);
        r.face(center + a, center + b, v, i % 2 ? 0xff941c : 0xffffce, .96f);
        r.face(center + a, center + b, center + r.aim * (.34f * radius), 0xff8c28, .97f);
    }
    r.sparkle(center, 0xffb328, radius * 2.12f, 135);
    r.sparkle(center + ridge(0) * .88f - r.aim * .1f, 0xffffb8, radius * .48f, 217, true);
    for (int j = 0; j < 6; ++j) {
        float a = j * Pi / 3 + time * 1.39f;
        Vec3 p = center
            + (r.side * std::cos(a) + Up * std::sin(a)) * ((1.14f + .12f * std::sin(time + j)) * radius);
        r.sparkle(p, j % 2 ? 0xffdc55 : 0xffffe8, .24f * radius, 140, true);
    }
}

void shrine(Raster& r, Vec3 base, float time, bool collected)
{
    if (!r.visible(base + Up * 3, 4.6f)) return;
    auto tier = [&](float y, float h, float width, Color color) {
        r.pole(base + Up * y, base + Up * (y + h), width, width * .91f, color, 10, .38f);
    };
    if (collected) {
        tier(-.17f, .21f, 1.32f, 0x51496b);
        tier(.04f, .023f, .88f, 0x8988b6);
        return;
    }
    tier(-.19f, .27f, 1.42f, 0x434661);
    tier(.08f, .08f, 1.18f, Gold);
    tier(.16f, .08f, 1.05f, 0x473982);
    tier(.24f, .04f, .69f, 0xffdfa0);
    for (int j = 0; j < 6; ++j) {
        Vec3 v = forward(j * Pi / 3);
        Vec3 stone = base + v * 1.12f;
        r.pole(stone, stone + Up * .38f + v * .15f, .18f, .13f, 0x62548a, 5);
        r.pole(stone + Up * .38f + v * .15f, stone + Up * .57f + v * .2f, .13f, 0, 0xffdb59, 5, .92f);
    }
    float wave = time + base.x;
    Vec3 p = base + Up * (1.72f + .18f * std::sin(wave * 2));
    starGem(r, p, .94f, wave);
    for (int i = 0; i < 24; ++i) {
        float t = std::fmod(.29f * time + i * .618f, 1.f);
        Vec3 v = base + Up * (.4f + 5.7f * t) + forward(i * 2.4f + time) * (.19f + .52f * (1 - t));
        r.sparkle(v, 0xffcd57, .17f + .15f * t, int(192 * (1 - t)), i % 4 == 0);
    }
    r.sparkle(base + Up * .61f, 0xfe8127, 1.25f, 175);
}

void headpiece(Raster& r, Vec3 head, float yaw, const Outfit& suit)
{
    Vec3 x = right(yaw), f = forward(yaw);
    auto local = [&](float across, float height, float depth) {
        return head + x * across + Up * height + f * depth;
    };
    switch (suit.trim) {
    case Trim::Plain:
        return;
    case Trim::Flowers:
        for (int i = -2; i <= 2; ++i) {
            auto origin = local(i * .244f, .74f - .028f * i * i, .08f);
            for (int k = 0; k < 5; ++k) {
                float a = k * 2 * Pi / 5;
                auto offset = x * std::cos(a) + (Up * .77f - f * .66f) * std::sin(a);
                r.orb(origin + offset * .087f, { .086f, .071f, .085f }, i % 2 ? 0xfff0dd : 0xff4582, 8, 5,
                    .32f);
            }
            r.orb(origin + (Up + f) * .052f, { .064f, .067f, .065f }, Gold, 8, 5, .73f);
        }
        break;
    case Trim::Solstice:
        // A rising sun between two swept-back wings of gold.
        for (int sign : { -1, 1 }) {
            for (int i = 0; i < 4; ++i) {
                auto base = local(sign * (.22f + .1f * i), .68f - i * .045f, .15f);
                auto tip = local(sign * (.55f + .16f * i), 1.18f - i * .18f, -.42f + i * .09f);
                r.pole(base, tip, .129f, .016f, i % 2 ? 0xffbd37 : 0xffed7a, 7, .85f);
                r.sparkle(tip, Gold, .15f, 141, true);
            }
        }
        r.orb(local(0, .8f, .27f), { .24f, .24f, .12f }, Gold, 16, 8, 1, yaw);
        starGem(r, local(0, .8f, .39f), .17f, 0);
        break;
    case Trim::Eclipse:
        for(int i=0;i<30;++i){
            auto halo=[&](int k){
                float a=k*(2*Pi/30);
                return local(.98f*std::cos(a),.86f+.25f*std::cos(a),.68f*std::sin(a));
            };
            r.pole(halo(i),halo(i+1),.043f,.043f,i%2?0xffaa2e:Gold,6,1);
            if(i%5==0)r.sparkle(halo(i),Aqua,.18f,226,true);
        }
        starGem(r,local(0,.94f,.63f),.29f,0);
        break;
    case Trim::Storm:
        for (int sign : {-1,1}) {
            Vec3 a = local(sign*.47f,.47f,-.24f);
            for (int i=1;i<=7;++i) {
                float t = i / 7.f;
                Vec3 b = local(sign*(.47f+.44f*std::sin(2.55f*t)),.47f+.74f*t,-.24f-.57f*t);
                r.pole(a,b,.17f*(1-t)+.03f,.17f*(1-t),i%2?0xffac24:0xffe989,8,.75f);
                a=b;
            }
            r.sparkle(a,Gold,.27f,183,true);
        }
        starGem(r,local(0,.74f,.12f),.21f,0);
        break;
    case Trim::Moonfin:
        for (int sign : { -1, 1 }) {
            Vec3 root = local(.66f * sign, .18f, -.26f);
            for (int j = 0; j < 6; ++j) {
                auto edge = [&](int i) {
                    return local(sign * (1.04f + .26f * std::sin(.58f * i)), .94f - .21f * i, -.91f + .08f * i);
                };
                r.face(root, edge(j), edge(j + 1), j % 2 ? 0x4f91ff : 0x64ffde, .88f);
                r.pole(root, edge(j), .046f, .023f, 0xffcf6b, 5, .7f);
                r.sparkle(edge(j), Aqua, .18f, 129);
            }
        }
        for (int i = -6; i <= 6; ++i) {
            auto p = local(i * .087f, .71f - .005f * i * i, .15f);
            r.orb(p, {.055f,.054f,.065f}, Gold, 6, 4, .8f);
        }
        r.orb(local(0,.82f,.14f), {.14f,.18f,.14f}, 0xd1fffd, 12, 7, 1);
        r.sparkle(local(0,.92f,.17f), Aqua, .35f, 157, true);
        break;
    case Trim::Aurora:
        for (int sign : { -1, 1 }) {
            for (int j = 0; j < 4; ++j) {
                auto joint = local(.61f * sign, .30f - .08f * j, -.23f);
                auto end = local(sign * (1.07f - .047f * j), .97f - .19f * j, -.64f - .075f * j);
                auto ridge = (joint + end) * .5f;
                r.pole(joint, ridge, .058f, .123f, j % 2 ? 0x916aff : 0x22fff1, 5, .85f);
                r.pole(ridge, end, .124f, .006f, j % 2 ? 0xe3baff : 0xa7ffff, 5, 1);
                r.sparkle(end, Aqua, .28f, 130, true);
            }
        }
        for (int i = 0; i < 7; ++i) {
            Vec3 p = local(.176f * (i - 3), .647f - .019f * std::abs(i - 3), .34f - .04f * std::abs(i - 3));
            float size = i == 3 ? .113f : .055f;
            r.orb(p, { size, .144f, size }, i == 3 ? 0xff90ff : Gold, 6, 3, .95f);
            r.sparkle(p, 0xffb4ff, .25f, 120);
        }
        break;
    case Trim::Fins:
        for (int side : { -1, 1 }) {
            Vec3 anchor = local(side * .59f, .15f, -.21f);
            Vec3 last = anchor;
            for (int i = 0; i <= 5; ++i) {
                Vec3 tip = local(side * (1.12f - .05f * i), .67f - .18f * i, -.37f - .099f * i);
                if (i) r.face(anchor, tip, last, i % 2 ? 0xff9a34 : 0xffdc4d, .4f);
                r.pole(anchor, tip, .044f, .014f, 0xf66933, 5, .32f);
                last = tip;
            }
        }
        break;
    case Trim::Horns:
        for (int sign : { -1, 1 }) {
            Vec3 root = local(.42f * sign, .53f, -.18f), joint = local(.55f * sign, .79f, -.28f);
            r.pole(root, joint, .145f, .10f, 0xffaa37, 9, .5f);
            r.pole(joint, local(.48f * sign, 1.01f, -.47f), .10f, .006f, 0xffec8d, 8, .6f);
            r.pole(joint, local(.71f * sign, .93f, -.27f), .063f, .003f, 0xffec8d, 7, .55f);
        }
        for (int j = -1; j <= 1; j++) {
            Vec3 p = local(j * .21f, .61f - .061f * std::abs(j), .35f);
            r.orb(p, { .048f, .089f, .064f }, Aqua, 5, 2, 1);
            r.sparkle(p, Aqua, .18f, 67);
        }
        break;
    case Trim::Cobra: {
        for (int sign : { -1, 1 }) {
            auto origin = local(.19f * sign, -.18f, -.38f);
            Vec3 prev = origin;
            for (int i = 0; i <= 14; ++i) {
                float theta = i * Pi / 14.f;
                auto edge =
                    local(sign * (.23f + .94f * std::sin(theta)), .17f + .79f * std::cos(theta), -.43f);
                if (i) {
                    r.face(origin, prev, edge, (i / 2) % 2 ? 0x7d42c3 : 0x302473, .42f);
                    r.pole(prev, edge, .041f, .041f, Gold, 5, .65f);
                }
                prev = edge;
            }
            r.orb(local(.98f * sign, .37f, -.44f), { .107f, .195f, .087f }, Gold, 8, 5, .65f, yaw);
            r.orb(local(.98f * sign, .37f, -.44f), { .07f, .13f, .097f }, 0xc13669, 8, 5, .58f, yaw);
        }
        break;
    }
    case Trim::Crown:
        Vec3 base = local(0, .60f, -.11f);
        r.pole(base, base + Up * .2f, .38f, .43f, 0xf79b24, 12, .38f);
        r.pole(base + Up * .02f, base + Up * .097f, .434f, .441f, 0xffdf48, 12, .77f);
        for (int j = 0; j < 8; ++j) {
            Vec3 delta = forward(yaw + j * Pi / 4);
            Vec3 point = base + Up * (j % 2 ? .352f : .442f) + delta * .49f;
            for (int side : { -1, 1 }) {
                Vec3 vertex = base + Up * .19f + forward(yaw + (j + .5f * side) * Pi / 4) * .43f;
                r.face(point, vertex, base + Up * .16f + delta * .46f, side > 0 ? 0xffff9a : 0xffbf19, .68f);
            }
            r.orb(point, { .055f, .055f, .055f }, Gold, 8, 5, .79f);
            r.orb(base + delta * .45f + Up * .144f, { .055f, .093f, .055f }, j % 2 ? Aqua : 0xff2255, 6, 3,
                .57f);
        }
    }
}

namespace {
// Arch the primaries up and away from the body. The wrist leads the stroke,
// then the hand and finally the trailing edge flex under the air load.
void flightPlumes(Raster& r, Vec3 root, float yaw, float time, Color accent)
{
    Vec3 f = forward(yaw);
    Color shadow = mix(accent, 0x16357c, .74f), lagoon = mix(accent, 0x0096db, .62f);
    Color ice = mix(accent, 0xebffff, .74f);
    for (int side : { -1, 1 }) {
        Vec3 out = right(yaw) * float(side);
        auto wing = [&](float span, float height, float sweep) {
            float angle = .23f * std::sin(4.95f * time + .96f - .38f * span - .57f * sweep);
            return root + out * (span * std::cos(angle)) + Up * (height + span * std::sin(angle)) - f * sweep;
        };
        auto edge = [&](float t) {
            return wing(.22f + 2.58f * t, .17f + .93f * t + .24f * std::sin(4.6f * t),
                .08f - .35f * std::sin(3.85f * t));
        };
        Vec3 a = edge(0), b = a - f * .49f;
        for (int j = 1; j <= 12; ++j) {
            float t = j / 12.f;
            Vec3 c = edge(t), d = c - f * .49f;
            r.face(a, b, c, shadow, .47f);
            r.face(c, b, d, lagoon, .59f);
            float radius = .135f - t * .089f;
            r.pole(a, c, radius + .009f, radius, 0xffb439, 7, .57f);
            r.pole(a + Up * radius, c + Up * (radius - .009f), .041f, .04f, 0xfff5af, 5, .82f);
            a = c;
            b = d;
        }
        Vec3 end { };
        // A convex fold down each vane catches light on both sides. Short
        // coverts overlap the roots of the longer flight feathers.
        for (int layer : { 0, 1 }) {
            for (int j = 0; j <= 10; ++j) {
                float t = j * .1f;
                Vec3 start = edge(t) + Up * (.123f * layer);
                float sweep = 1.53f + .79f * std::sin(3.5f * t) - .62f * t;
                Vec3 tip = wing(.57f + 2.97f * t, .04f + .64f * t + 1.19f * t * t * t, sweep);
                if (j == 10) end = tip;
                if (layer) tip = start * .52f + tip * .48f + Up * .11f;
                Vec3 across = out * (.216f - .105f * t * t) + f * (.05f + .19f * t) + Up * (.1f * t);
                Vec3 ridge = start, left = start, right = start;
                Color rootTone = layer ? lagoon : shadow;
                Color core = layer ? ice : accent;
                Color high = rootTone, low = rootTone;
                for (int k = 1; k <= 6; ++k) {
                    float u = k / 6.f, bend = 4 * u * (1 - u);
                    float width = k == 6 ? 0 : std::sqrt(bend) * (1.16f - .33f * u);
                    Vec3 spine = start + (tip - start) * u + (Up * .19f - out * .064f) * bend;
                    Vec3 l = spine - (across + Up * .095f) * width;
                    Vec3 h = spine + (across - Up * .066f) * width;
                    Color lit = u > .7f ? mix(core, 0xfffcd7, 3.3f * (u - .7f)) : mix(rootTone, core, u * 1.4f);
                    Color shade = mix(rootTone, lit, u * .82f);
                    Color glint = mix(lit, 0xffffff, .35f);
                    if (k > 1) {
                        r.tintedFace(ridge, left, l, high, low, shade, .56f);
                        r.tintedFace(ridge, right, h, high, high, lit, .65f);
                    }
                    if (k < 6) {
                        r.tintedFace(ridge, l, spine, high, shade, glint, .62f);
                        r.tintedFace(ridge, h, spine, high, lit, glint, .72f);
                    }
                    ridge = spine;
                    left = l;
                    right = h;
                    high = glint;
                    low = shade;
                }
                if (!layer && j % 3 == 1) r.sparkle(tip, ice, .25f, 145, true);
            }
        }
        auto wrist = edge(.38f) + Up * .126f;
        r.orb(wrist, { .26f, .134f, .215f }, Gold, 12, 6, .66f, yaw);
        r.orb(wrist + Up * .082f, { .19f, .13f, .154f }, accent, 12, 6, .82f, yaw);
        r.sparkle(wrist + Up * .22f, 0xfffdea, .34f, 190, true);
        r.sparkle(end, ice, .59f, 177, true);
        for (int k = 0; k < 11; ++k) {
            float t = std::fmod(time * 1.46f + k / 11.f, 1.f);
            Vec3 trail = end - f * (t * 3.6f) - Up * (t * .6f) + out * (.15f * std::sin(21 * t));
            r.sparkle(trail, k % 2 ? 0xffed9a : ice, .2f, int(210 * (1 - t)), k % 4 == 0);
        }
    }
}
}

void wings(Raster& r, Vec3 root, float yaw, float time, Color accent)
{
    if (r.isRange()) return flightPlumes(r, root, yaw, time, accent);
    Vec3 f = forward(yaw);
    for (int side : { -1, 1 }) {
        Vec3 outward = right(yaw) * float(side);
        float beat = .19f * std::sin(time * 5);
        auto p = [&](float span, float height, float sweep) {
            return root + outward * span + Up * (height + beat * span) - f * sweep;
        };
        // Primary feathers fan backwards from a two-part leading edge.
        auto joint = p(1.16f, .67f, -.22f);
        r.pole(p(.18f, .13f, .08f), joint, .24f, .135f, accent, 8, .42f);
        auto end = p(2.94f, .87f, .37f);
        r.pole(joint, end, .147f, .035f, 0xffde74, 7, .59f);
        Vec3 prevA { }, prevB { };
        for (int i = 0; i < 10; ++i) {
            float t = i / 9.f;
            Vec3 start = p(.23f + 2.39f * t, .16f + .7f * std::sqrt(t), .06f - .24f * std::sin(t * 4));
            Vec3 tip = p(.61f + 2.65f * t, .13f + t * .81f, 1.44f + .69f * std::sin(t * 3.1f) - .83f * t);
            Vec3 mid = start * .48f + tip * .52f + Up * .15f;
            Vec3 w = (outward * .217f + f * (.05f + .119f * t));
            if (i) {
                r.face(prevA, start, mid, 0x82ceef, .48f);
                r.face(prevA, prevB, mid, 0x47b7e9, .46f);
            }
            prevA = start;
            prevB = mid;
            Color tint = mix(accent, 0xdefbff, .33f + .6f * t);
            r.face(start - w, start + w, mid, tint, .5f);
            for (int dir : { -1, 1 }) {
                Vec3 edge = mid + w * float(dir) - Up * .09f;
                r.face(start + w * float(dir), mid, edge, dir < 0 ? tint : 0xffffff, .62f);
                r.face(edge, mid, tip, dir < 0 ? mix(accent, 0x29cfff, .57f) : tint, .53f);
            }
        }
        r.sparkle(end, Aqua, .63f, 156, true);
        for (int k = 0; k < 10; ++k) {
            float t = std::fmod(time * 1.46f + k * .1f, 1.f);
            auto v = end - f * (t * 3.6f) - Up * (t * .6f) + outward * (.18f * std::sin(21 * t));
            r.sparkle(v, k % 2 ? 0xffed9a : 0x8fffee, .16f + .09f * t, int(196 * (1 - t)), k % 4 == 0);
        }
    }
}

} // namespace snakecraft::wild
