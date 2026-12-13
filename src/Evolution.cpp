#include "Evolution.hpp"

namespace snakecraft::wild {

void applyForm(Outfit& suit, Form form, bool ascended)
{
    if (form == Form::Hatchling) return;
    const auto& skin = lineage(form);
    suit.scales = mix(suit.scales, skin.scales, .88f);
    suit.flank = mix(skin.scales, skin.shade, .44f);
    suit.spots = skin.shade;
    suit.highlight = ascended ? Gold : skin.light;
    suit.belly = mix(suit.belly, skin.light, .42f);
    suit.scarf = ascended ? Gold : mix(suit.scarf, skin.shade, .32f);
}

// Each family grows its own silhouette. The dorsal plates follow the
// physical spine through turns and jumps, including the coiled studio pose.
void drawForm(
    Raster& r, Vec3 head, const std::vector<Vec3>& spine, float yaw, Form form, bool ascended, float time)
{
    if (form == Form::Hatchling) return;
    Vec3 facing = forward(yaw);
    const auto& skin = lineage(form);
    for (int sign : { -1, 1 }) {
        Vec3 out = right(yaw) * float(sign);
        Vec3 base = head + out * .48f + Up * .33f - facing * .29f;
        if (form == Form::Tempest) {
            for (int i = 0; i < 3; ++i) {
                Vec3 tip =
                    base + out * (.72f - .12f * i) + Up * (.54f - i * .26f) - facing * (.43f + .22f * i);
                Vec3 ridge = (base + tip) * .5f + Up * .18f;
                r.face(base, ridge, tip, skin.light, .6f);
                r.face(base, tip, ridge - Up * .34f, skin.shade, .42f);
                r.pole(base, tip, .068f, .017f, i == 0 ? Gold : skin.scales, 6, .5f);
            }
        } else if (form == Form::Glacier) {
            for (int i = 0; i < 3; ++i) {
                auto v = base - facing * (.13f * i) + out * (.08f * i);
                Vec3 tip = v + Up * (.92f - i * .235f) + out * (.18f + .19f * i) - facing * .29f;
                Vec3 joint = v + (tip - v) * .58f;
                r.pole(v, joint, .145f, .119f, skin.shade, 6, .45f);
                r.pole(joint, tip, .119f, .008f, skin.light, 6, .74f);
                r.sparkle(tip, 0x92fffd, .19f, 108, true);
            }
        } else {
            auto joint = base + out * .33f + Up * .43f - facing * .25f;
            Vec3 tip = joint - out * .11f + Up * .29f - facing * .35f;
            r.pole(base, joint, .21f, .14f, 0x782944, 8, .31f);
            r.pole(base + (joint - base) * .62f, joint, .184f, .152f, 0xffb62d, 8, .49f);
            r.pole(joint, tip, .146f, .008f, 0xffdc72, 8, .49f);
            r.sparkle(tip, 0xff7336, .29f, 121);
        }
    }
    for (std::size_t i = 2; i + 2 < spine.size(); i += 2) {
        float scale = 1.f - float(i) / spine.size();
        Vec3 dir = normalized(spine[i + 1] - spine[i - 1]);
        Vec3 pos = spine[i] + Up * (.28f + .065f * scale);
        float height = (ascended ? .68f : .48f) * scale;
        Vec3 tip = pos + Up * height + dir * (form == Form::Tempest ? .66f : .29f);
        r.pole(pos, tip, .206f * scale, .005f, skin.shade, 5, .25f);
        r.pole(
            pos + (tip - pos) * .42f, tip, .138f * scale, .003f, ascended ? 0xffc24e : skin.light, 5, .69f);
        if (i % 4 == 2) {
            float phase = std::fmod(time * 1.44f + i * .47f, 1.f);
            r.sparkle(tip + Up * phase * .49f + dir * (phase * .71f), skin.light, .23f * scale,
                int((1 - phase) * 142), true);
        }
    }
    if (!ascended) return;
    // A floating diadem marks the final evolution, even from the chase camera.
    auto orbit = [&](int i) {
        float a = i * Pi / 12 + time * .65f;
        return head + forward(a) * .58f + Up * (1.19f + .06f * std::sin(2 * a));
    };
    for (int i = 0; i < 24; ++i) {
        auto p = orbit(i);
        r.pole(p, orbit(i + 1), .024f, .024f, Gold, 4, .89f);
        if (i % 4 == 0) {
            r.orb(p, { .065f, .107f, .065f }, skin.light, 5, 2, 1);
            r.sparkle(p, Gold, .33f, 148, true);
        }
    }
}

void drawPulse(Raster& r, const Realm& realm)
{
    if (realm.wave <= 0) return;
    const auto& skin = lineage(realm.form);
    float t = clamp01(1 - realm.wave / .45f);
    float outer = realm.reach() * (1 - std::pow(1 - t, 3.f));
    for (int i = 0; i < 80; ++i) {
        auto point = [&](int k, float scale) {
            auto p = realm.origin + forward(k * Pi / 40) * (outer * scale);
            p.y = ground(p.x, p.z) + .24f + .12f * std::sin(12. * t + k * Pi / 5);
            return p;
        };
        auto p = point(i, 1), q = point(i + 1, 1);
        float width = .09f * (1 - t) + .013f;
        r.pole(p, q, width, width, skin.light, 4, .97f);
        if (i % 5 != 0)
            r.pole(point(i, .88f), point(i + 1, .88f), width * .43f, width * .43f, skin.scales, 4, .85f);
        if (i % 2 == 0) r.sparkle(p, skin.light, .86f, int((1 - t) * 209));
        if (i % 4 == 0) {
            auto tip = p + Up * (.17f + std::sin(Pi * t) * (.69f + .19f * std::sin(float(i))));
            r.sparkle(tip, skin.light, .45f, int((1 - t) * 180), true);
            r.pole(p, tip, width * .92f, 0, skin.scales, 4, .72f);
        }
    }
}
} // namespace snakecraft::wild
