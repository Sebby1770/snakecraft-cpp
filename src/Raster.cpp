#include "Raster.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace snakecraft::wild {
namespace {
constexpr float Near = .24f;
constexpr int MaxSides = 32;
struct Angles {
    std::array<float, MaxSides + 1> x { }, z { };
    explicit Angles(int n = 1)
    {
        for (int i = 0; i <= n; ++i) {
            x[i] = std::cos(2 * Pi * i / n);
            z[i] = std::sin(2 * Pi * i / n);
        }
    }
};
const auto circle = [] {
    std::array<Angles, MaxSides + 1> tables;
    for (int n = 1; n <= MaxSides; ++n)
        tables[n] = Angles(n);
    return tables;
}();
Color rgb(Vec3 c)
{
    auto channel = [](float n) { return Uint32(std::clamp(n, 0.f, 255.f)); };
    return channel(c.x) << 16 | channel(c.y) << 8 | channel(c.z);
}
Vec3 channels(Color c)
{
    return { float((c >> 16) & 255), float((c >> 8) & 255), float(c & 255) };
}
float square(float x)
{
    return x * x;
}
}

Raster::Raster(Canvas& canvas)
    : shadows_(ShadowSize * ShadowSize)
    , ambient_(GridWidth * GridHeight)
    , resolved_(Width * Height)
    , canvas_(canvas)
    , frame_(canvas.streaming(Width, Height))
    , pixels_(Width * Height)
    , depth_(Width * Height)
    , shade_(Width * Height)
{
}

void Raster::setup(Vec3 from, Vec3 look, float fov)
{
    grade_ = 0;
    split_ = range_ = cosmos_ = sky_ = false;
    scale_ = 1;
    eye = from;
    aim = normalized(look - from);
    side = normalized(cross(aim, Up));
    if (length(side) < .5f) side = { 1, 0, 0 };
    up = cross(side, aim);
    focus_ = Height * .5f / std::tan(fov * Pi / 360.f);
    std::fill(depth_.begin(), depth_.end(), 0.f);
    std::fill(shade_.begin(), shade_.end(), 0);
    glows_.clear();
    lights_.clear();
    // Soft camera-side fill keeps faces readable while orbiting.
    key_ = normalized(up * .72f - side * .71f - aim * .52f);
}

void Raster::begin(Vec3 from, Vec3 look, float fov, float night, float sunfall)
{
    setup(from, look, fov);
    ocean_ = -1;
    darkness = night;
    dusk = sunfall;
    // Project long, oblique shadows at sundown.
    sun_ = normalized({ .47f, .96f - .38f * dusk, -.71f });
    mist_ = channels(mix(mix(0x8ce2f4, 0xff9279, dusk), 0x423c9e, night));
    horizon = mix(mix(0xfff3bc, 0xffd36f, dusk), 0x9b4bb5, night);
    Color sky = mix(mix(0x0857cf, 0x4935a2, dusk), 0x050932, night);
    Color mid = mix(mix(0x44d2ff, 0xff737f, dusk), 0x1b256e, night);
    const float skyline = Height * .5f + focus_ * aim.y / std::max(up.y, .01f);
    for (int y = 0; y < Height; ++y) {
        float high = clamp01((skyline - y) / (.36f * Height));
        auto c =
            high < .26f ? mix(horizon, mid, std::sqrt(high / .26f)) : mix(mid, sky, (high - .26f) / .74f);
        std::fill_n(pixels_.data() + y * Width, Width, rgba(c));
    }
}

namespace {
struct Water {
    Color deep, horizon, surface;
    Vec3 shaft;
    float darkness;
};
constexpr Water waters[] = {
    { 0x015586, 0x079cb5, 0x78ffe8, { .58f, 1.f, .94f }, .05f },
    { 0x082565, 0x10549e, 0x43d9fa, { .42f, .82f, 1.f }, .44f },
    { 0x100d42, 0x282686, 0x7072f7, { .39f, .51f, 1.f }, .78f },
};

// A seamless field of curved light filaments. Build the Voronoi cells once,
// then refract their edges with travelling waves rather than marching rays.
struct Ripples {
    std::array<float, 256 * 256> foam;
    std::array<float, 2048> wave;
    Ripples()
    {
        for (int i = 0; i < 2048; ++i)
            wave[i] = std::sin(i * (2 * Pi / 2048));
        for (int y = 0; y < 256; ++y) {
            for (int x = 0; x < 256; ++x) {
                float first = 1e4f, second = 1e4f;
                for (int j = y / 32 - 1; j <= y / 32 + 1; ++j) {
                    for (int i = x / 32 - 1; i <= x / 32 + 1; ++i) {
                        int seed = (i & 7) + 8 * (j & 7);
                        float a = 32 * i + 16 + 10 * sin(seed * 99);
                        float b = 32 * j + 16 + 10 * sin(seed * 145 + 59);
                        float d = square(a - x) + square(b - y);
                        second = std::min(second, std::max(first, d));
                        first = std::min(first, d);
                    }
                }
                float edge = std::sqrt(second) - std::sqrt(first);
                foam[y * 256 + x] = 1 / (1 + .22f * edge * edge);
            }
        }
    }
    // One cycle per tile, with eight phase samples per texel.
    float sin(float phase) const { return wave[int(std::floor(phase * 8)) & 2047]; }

    float sample(float x, float y, float t) const
    {
        float u = x + 7 * sin(y * 3 + t) + 3 * sin(x * 5 - y * 2 - t);
        float v = y + 6 * sin(x * 3 - t) + 3 * sin(y * 6 + x * 2 + t);
        int i = int(std::floor(u)), j = int(std::floor(v));
        auto row = [&](int k) {
            const float* r = &foam[(k & 255) * 256];
            return (1 - (u - i)) * r[i & 255] + (u - i) * r[(i + 1) & 255];
        };
        return (1 - (v - j)) * row(j) + (v - j) * row(j + 1);
    }
};
const Ripples& ripples()
{
    static const Ripples table;
    return table;
}
} // namespace

namespace {
struct Puff {
    Vec3 center;
    float size;
};

// Cumulus grows in families. Lower banks tile across the world, while the
// tall, faraway thunderheads form a broken ring around the islands.
struct CloudSea {
    std::vector<Puff> lower, upper;
    std::array<float, 128 * 128> noise;
    CloudSea()
    {
        Uint32 seed = 4689;
        auto rand = [&] {
            seed = 1664525u * seed + 1013904223u;
            return (seed >> 8) / 16777216.f;
        };
        for (auto& n : noise)
            n = rand() - .5f;
        auto heap = [&](auto& out, Vec3 p, float size) {
            out.push_back({ p, size });
            for (int i = 0; i < 16; ++i) {
                float u = rand() * 1.4f - .4f;
                Vec3 dir = forward(i * 2.4f + rand()) * std::sqrt(1 - u * u) + Up * u;
                float r = (.35f + .57f * rand()) * size;
                auto q = p + dir * (size - (.28f + .36f * rand()) * r);
                out.push_back({ q, r });
                for (int j = 0; j < 4; ++j) {
                    Vec3 offset = forward(rand() * 2 * Pi) * .79f;
                    auto d = normalized(dir + offset + Up * (rand() - .4f));
                    out.push_back({ q + d * (.84f * r), r * (.18f + .24f * rand()) });
                }
            }
        };
        for (int i = 0; i < 72; ++i) {
            float angle = i * 2 * Pi / 72;
            float size = 12 + rand() * 26;
            Vec3 p = forward(angle) * (320 + 135 * rand());
            p.y = -size + 27 * rand();
            heap(upper, p, size);
            if (std::abs(angle - .37f) > .28f && rand() > .75f) {
                p.y += 45 + 64 * rand();
                float rise = p.y;
                p.y = 0;
                if (size > 24.f) {
                    heap(upper, p + Up * (rise * .42f), size * 1.25f);
                    heap(upper, p + Up * rise, size * .89f);
                }
            }
        }
        for (int i = 0; i < 12; ++i) {
            for (int j = 0; j < 12; ++j) {
                Vec3 p { (i + rand() * .93f) * 32, -71 + 24 * rand(), (j + rand() * .93f) * 32 };
                float r = std::min(13 + 13 * rand(), (-16 - p.y) * .72f);
                heap(lower, p, r);
                lower.push_back({ p - Up * 35.f, 34.f });
            }
        }
        // Keep even the tallest billows safely below a diving camera.
        for (auto& b : lower)
            b.center.y = std::min(b.center.y, -16 - b.size);
    }

    float sample(float x, float z, int mask = 127) const
    {
        int i = int(std::floor(x)), j = int(std::floor(z));
        auto row = [&](int k) {
            const auto* r = &noise[128 * (k & mask)];
            return (1 - (x - i)) * r[i & mask] + (x - i) * r[(i + 1) & mask];
        };
        return (1 - (z - j)) * row(j) + (z - j) * row(j + 1);
    }
};

const CloudSea& cloudSea()
{
    static const CloudSea clouds;
    return clouds;
}
} // namespace

void Raster::beginRange(Vec3 from, Vec3 look, float fov, float night, float sunfall, float time, bool split)
{
    // The upper atmosphere moves with the sky. Keep its horizon fixed as the
    // camera climbs from river level over the highlands.
    atmosphere({ 0, 16, 0 }, look - from + Up * 16, fov, night, sunfall, time, true, split);
    for (auto& glow : glows_)
        glow.p += from - eye;
    eye = from;
    skyTime_ = time;
    slope_ = { sun_.x / sun_.y, 0, sun_.z / sun_.y };
    auto anchor = [&](float distance) {
        Vec3 p = eye + aim * distance;
        return p - slope_ * p.y;
    };
    close_.reset(anchor(11), 8);
    distant_.reset(anchor(93), 1.5f);
}

void Raster::beginSky(Vec3 from, Vec3 look, float fov, float night, float sunfall, float time)
{
    atmosphere(from, look, fov, night, sunfall, time, false, false);
}

void Raster::atmosphere(
    Vec3 from, Vec3 look, float fov, float night, float sunfall, float time, bool range, bool split)
{
    setup(from, look, fov);
    range_ = range;
    split_ = split;
    sky_ = true;
    ocean_ = -1;
    darkness = night;
    dusk = sunfall;
    auto tint = [&](Color noon, Color sunset, Color midnight) {
        return mix(mix(noon, sunset, dusk), midnight, night);
    };
    sun_ = normalized({ .54f, 1.29f - dusk * .53f, -.74f });
    mist_ = channels(tint(0x94ddfe, 0xff9d91, 0x554cca));
    horizon = tint(0xb5ebff, 0xffc24d, 0x8457c8);
    Vec3 zenith = channels(tint(0x144abb, 0x392080, 0x050733));
    Vec3 mid = channels(tint(0x3fb6fa, 0xc06593, 0x191d69));
    if (range) {
        sun_ = normalized({ .58f, 1.04f - .51f * dusk, -.91f });
        mist_ = channels(tint(0x65b4e9, 0xff8979, 0x5351b5));
        horizon = tint(0xbafafa, 0xffb759, 0x833ec4);
        zenith = channels(tint(0x192ca1, 0x261375, 0x050a2e));
        mid = channels(tint(0x1084e5, 0x9c3685, 0x162272));
    }
    Vec3 skyLine = channels(horizon);
    Vec3 sea = channels(tint(0x3081c9, 0x654489, 0x151c57));
    Vec3 cloud = channels(tint(0xe5f4fe, 0xffc49b, 0x969cec));
    Vec3 shadow = channels(tint(0x5695de, 0x683994, 0x1e1e5a));
    Vec3 edge = channels(tint(0xffefbf, 0xffdf79, 0x8cf1ff));
    if (range) {
        cloud = channels(tint(0xfffcf9, 0xffad88, 0x93abfe));
        shadow = channels(tint(0x416bc8, 0x4f288e, 0x1b1a64));
        edge = channels(tint(0xffe89d, 0xffd25a, 0x66eaff));
    }
    Vec3 sun = normalized({ .38f, .204f - .082f * dusk + .068f * night, -1 });

    const auto& clouds = cloudSea();
    // Rasterise the visible caps directly into a small floating point
    // buffer. Solve the perspective silhouette once per row. This gives
    // true parallax even when diving, with no volume marching per pixel.
    constexpr float cx = GridWidth * .5f - .5f, cy = GridHeight * .5f - .5f;
    static_assert(Width % 3 == 0 && Height % 3 == 0);
    float focus = focus_ / 3, scale = 1 / focus;
    std::fill(ambient_.begin(), ambient_.end(), LightSample { 999.f, 0 });
    // The guard band covers postprocessing taps and off-centre glow tests.
    // Allow two more low-resolution texels for the sky interpolator.
    const int border = std::max(0, margin() / 3 - 2);
    auto puff = [&](Vec3 v, float r) {
        Vec3 p { dot(v, side), dot(v, up), dot(v, aim) };
        if (p.z < -r || std::abs(p.x) > p.z * cx * scale + 2 * r || std::abs(p.y) > p.z * cy * scale + 2 * r)
            return;
        float l = dot(p, p) - r * r;
        float h = square(p.z) - square(r);
        int top = 0, bottom = GridHeight;
        if (h > .01f) {
            float b = r * std::sqrt(h + square(p.y));
            top = int(std::clamp(std::ceil(cy - (p.y * p.z + b) * focus / h), 0.f, float(GridHeight)));
            bottom =
                int(std::clamp(std::floor(cy - (p.y * p.z - b) * focus / h) + 1, 0.f, float(GridHeight)));
        }
        float k = l - p.x * p.x;
        float light = dot(v, sun_), ld = dot(side, sun_);
        for (int y = top; y < bottom; ++y) {
            float t = (cy - y) * scale;
            float b = p.z + p.y * t;
            float a = 1 + t * t;
            int x0 = 0, x1 = GridWidth;
            if (k > .01f) {
                float s = l * (b * b - k * a);
                if (s <= 0 || b <= 0) continue;
                float e = std::sqrt(s);
                x0 = int(std::clamp(std::ceil(cx + (p.x * b - e) * focus / k), 0.f, float(GridWidth)));
                x1 = int(std::clamp(std::floor(cx + (p.x * b + e) * focus / k) + 1, 0.f, float(GridWidth)));
            }
            auto* row = &ambient_[GridWidth * y];
            float l0 = dot(aim + up * t, sun_);
            for (int x = std::max(x0, border); x < std::min(x1, GridWidth - border); ++x) {
                float u = (x - cx) * scale;
                float w = b + p.x * u;
                float d = w * w - l * (a + u * u);
                if (d < 0 || w <= 0) continue;
                float q = std::sqrt(d);
                float z = l / (w + q);
                if (z < row[x].intensity) {
                    float lighting = (z * (l0 + ld * u) - light) / r;
                    float rim = square(clamp01(1 - q / r));
                    row[x] = { z, lighting + .48f * rim };
                }
            }
        }
    };
    for (const auto& b : clouds.upper)
        puff(b.center - Up * (eye.y * .68f), b.size);
    Vec3 flow { eye.x - time * .91f, eye.y, eye.z + time * .33f };
    for (const auto& b : clouds.lower) {
        auto v = b.center - flow;
        v.x -= 384 * std::floor(v.x / 384 + .5f);
        v.z -= 384 * std::floor(v.z / 384 + .5f);
        float dist = length(v);
        float fade = clamp01((187 - dist) * .035f);
        if (fade > 0 && b.size > .48f + dist * .006f) {
            v.y -= (1 - fade) * 41;
            puff(v, b.size);
        }
    }

    std::array<float, 1025> rays;
    for (int i = 0; i <= 1024; ++i) {
        float a = i / 256.f;
        float beam = clouds.sample(13 * a, time * .072f) + .71f * clouds.sample(66 * a, time * .056f)
            + .31f * clouds.sample(113 * a, time * .037f);
        rays[i] = clamp01((.3f + beam) * .68f);
    }
    rays[1024] = rays[0];
    auto blend = [](Vec3 a, Vec3 b, float f) { return a + (b - a) * clamp01(f); };
    for (int y = 0; y < GridHeight; ++y) {
        Vec3 base = aim + up * ((cy - y) * scale);
        for (int x = border; x < GridWidth - border; ++x) {
            Vec3 ray = base + side * ((x - cx) * scale);
            Vec3 dir = normalized(ray);
            float height = dir.y;
            float bright = clamp01(dot(dir, sun));
            float glow = square(square(square(bright)));
            Vec3 hue = height < 0
                ? blend(skyLine, sea, -height * 2.6f)
                : blend(blend(skyLine, mid, std::sqrt(height * 4.9f)), zenith, (height - .16f) * 1.46f);
            if (height > .12f) {
                float u = (100 * dir.x / height - time * .34f), v = (100 * dir.z / height - time * .15f);
                float wind = clouds.sample(.013f * u, .064f * v) + .48f * clouds.sample(.035f * u, .12f * v)
                    + .2f * clouds.sample(.074f * u, .34f * v);
                float wisps = clamp01((wind - .17f) * 2.3f) * clamp01((height - .12f) * 4);
                hue = blend(hue, cloud, wisps * .56f);
            }
            auto sample = ambient_[GridWidth * y + x];
            float z = sample.intensity;
            if (z < 999.f) {
                auto p = ray * z;
                bool high = z > 192;
                auto uv = high ? p * .37f : p + flow;
                float a = uv.x + .61f * uv.y, b = uv.z - .84f * uv.y;
                float noise = clouds.sample(.52f * a, .52f * b) + .44f * clouds.sample(1.23f * a, 1.23f * b);
                float h = high ? .56f + height * 1.38f : (p.y + eye.y + 57) * .015f;
                float l = sample.bloom;
                float intensity = clamp01((high ? .35f : .26f) + .41f * l + .5f * h + .15f * noise);
                intensity += .095f * clouds.sample(.18f * a, .18f * b);
                if (range) {
                    // Layer violet undersides and sunlit cream along the billow crests.
                    intensity = clamp01((intensity - .48f) * 1.34f + .44f);
                }
                auto col = blend(shadow, cloud, intensity);
                col = blend(col, edge, (intensity - .78f) * 2.55f);
                float fog =
                    high ? .13f + .79f * clamp01(.29f - 5 * height) : clamp01((length(p) - 64) * .0091f);
                if (range) {
                    col = blend(col, cloud, (intensity - .97f) * 19);
                    fog *= .66f;
                }
                hue = blend(col, hue, fog);
            }
            float strength = .24f * glow + .29f * square(square(glow));
            if (range) strength = .13f * glow + .48f * square(square(square(glow)));
            hue = blend(hue, edge, strength * (1 - .69f * night));
            float d = length(dir - sun);
            float radius = .057f + night * .015f;
            Vec3 local = dir - sun;
            if (d < .61f) {
                float angle = local.x / std::max(.001f, std::abs(local.x) + std::abs(local.y));
                if (local.y > 0) angle = 2 - angle;
                float index = std::clamp((angle + 1) * 256, 0.f, 1023.99f);
                int j = int(index);
                float beam = rays[j] + (rays[j + 1] - rays[j]) * (index - j);
                float shaft = beam * square(1 - d * 1.64f);
                hue = blend(hue, edge, shaft * (1 - .68f * night));
            }
            Vec3 disk = blend(Vec3 { 255, 255, 240 }, Vec3 { 192, 248, 255 }, night);
            if (night > .35f && d < radius) {
                float u = local.x / radius, v = local.y / radius;
                float s = clouds.sample(3 * u, 3 * v) + .42f * clouds.sample(6 * u, 6 * v)
                    + .14f * clouds.sample(15 * u, 15 * v);
                float water = clamp01(4 * s) * clamp01((radius - d) * 144);
                disk = blend(disk, Vec3 { 101, 139, 225 }, night * (.49f * water + .16f - .14f * v));
            }
            hue = blend(hue, disk, (radius - d) * focus);
            resolved_[y * GridWidth + x] = 0xff000000 | rgb(hue);
        }
    }
    // Expand to full resolution with separable integer linear interpolation.
    auto third = [](Uint32 a, Uint32 b) {
        return 0xff000000 | ((((a & 0xff00ff) * 171 + (b & 0xff00ff) * 85 + 0x800080) >> 8) & 0xff00ff)
            | ((((a & 0xff00) * 171 + (b & 0xff00) * 85 + 0x8000) >> 8) & 0xff00);
    };
    for (int y = 0; y < Height; ++y) {
        int u = y / 3, v = std::clamp(u + y % 3 - 1, 0, GridHeight - 1);
        auto* row = &pixels_[y * Width];
        auto last = third(resolved_[u * GridWidth + border], resolved_[v * GridWidth + border]);
        row[3 * border] = row[3 * border + 1] = last;
        for (int x = border + 1; x < GridWidth - border; ++x) {
            auto c = third(resolved_[u * GridWidth + x], resolved_[v * GridWidth + x]);
            row[3 * x - 1] = third(last, c);
            row[3 * x] = third(c, last);
            row[3 * x + 1] = c;
            last = c;
        }
        row[Width - 3 * border - 1] = last;
    }
    sparkle(eye + sun * 380, night > .5f ? 0x51d6ff : 0xffd260, 85, int(61 - 28 * night));
    if (night > .11f) {
        for (int i = 0; i < 850; ++i) {
            auto dir = normalized(forward(i * 2.4f) + Up * (.12f + std::fmod(1.7123f * i, 1.45f)));
            if (dot(dir, sun) > .995f) continue;
            sparkle(eye + dir * 430, i % 4 ? 0x98e9ff : Ivory, 2.f + (i % 7) * .53f,
                int(night * (157 + 68 * std::sin(i + time * 2))), i % 5 == 0);
        }
    }
}

namespace {
// The nebula and moons share the same light across an orbit. Build these once
// per visit, then animate the nearby starlight and meteor trails separately.
struct Galaxy {
    Color cloud, veil, planet, rim;
};
constexpr Galaxy galaxies[] {
    { 0x4357f5, 0xe658b4, 0xff9768, 0x57e4f7 },
    { 0x6c48e8, 0xe94b89, 0x8be2de, 0xffc862 },
    { 0x2050ee, 0x27cbeb, 0xb68aff, 0xa0f3ff },
    { 0x0561bb, 0x19deb4, 0xff88bc, 0x49f6c9 },
    { 0x97315b, 0xf46951, 0xfbd994, 0xff8673 },
    { 0x6d36d2, 0xee68fd, 0x74c4ff, 0xeda2ff },
    { 0xb93774, 0xff9036, 0xff8a34, 0xffd66a },
    { 0x19528c, 0x00e1ad, 0xff81aa, 0x68ffd5 },
    { 0x154592, 0xe45948, 0xffba54, 0xffc879 },
    { 0x6d5df9, 0x30ddff, 0xffb396, 0x91eaff },
    { 0x3436bb, 0xaf46fb, 0x80c6ff, 0x53cbff },
    { 0x703ad6, 0xff69a8, 0xff7f52, 0xffcf9e }
};

struct SkyNoise {
    std::array<float, 128 * 128> field;
    Uint32 seed = 323711;
    float random()
    {
        seed = 1664525u * seed + 1013904223u;
        return (seed >> 8) * (1.f / 16777216);
    }
    SkyNoise()
    {
        for (float& value : field) value = random() - .5f;
    }
    float noise(float x, float y) const
    {
        int i = int(std::floor(x)), j = int(std::floor(y));
        auto smooth = [](float u) { return u * u * (3 - 2 * u); };
        float u = smooth(x - i), v = smooth(y - j);
        auto row = [&](int k) {
            auto p = &field[(k & 127) * 128];
            return p[i & 127] * (1 - u) + p[(i + 1) & 127] * u;
        };
        return row(j) * (1 - v) + row(j + 1) * v;
    }
    float dust(float x, float y) const
    {
        float value = 0, gain = 1;
        for (int i = 0; i < 6; ++i) {
            value += noise(x, y) * gain;
            float u = 1.64f * x - 1.23f * y;
            y = 1.23f * x + 1.64f * y;
            x = u;
            gain *= .56f;
        }
        return value;
    }
};
}

void Raster::starfield(int world)
{
    SkyNoise sky;
    const auto& g = galaxies[world];
    Vec3 blue = channels(g.cloud), rose = channels(g.veil);
    stars_.resize(Width * Height);
    // Dust gathers on the turbulent edges of two overlapping spiral arms.
    // Evaluate the field at half resolution, leaving stars and rings crisp.
    constexpr int w = Width / 2 + 1, h = Height / 2 + 1;
    std::vector<Vec3> nebula(w * h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float u = x * .007f + world * 9.1f, v = y * .007f;
            float curl = sky.dust(u, v);
            float eddy = sky.dust(u * 1.63f + .8f * curl, v * 2.61f - .61f * curl);
            float plume = sky.dust(u * 3 + curl, v * 6 + 1.1f * eddy);
            float band = v + x * .0026f + .48f * curl - 2.53f;
            float density = 1 / (1 + 3.3f * band * band);
            float haze = density * clamp01(.68f + .39f * eddy + .3f * plume);
            float flame = clamp01(.35f + .57f * curl + .26f * plume);
            float ribbon = 1 / (1 + square(8 * (band + eddy * .39f)));
            float shape = .5f + .5f * std::sin(u * 2.4f + v + .97f * curl);
            Vec3 tint = blue + (rose - blue) * shape;
            Vec3 light = tint * ((.56f * haze + .48f * ribbon * flame) * (.97f + .27f * eddy));
            light += Vec3 { 88, 100, 136 } * (ribbon * flame * flame);
            nebula[y * w + x] = Vec3 { 6, 7, 31 } + blue * (.086f + .14f * flame) + light;
        }
    }
    for (int y = 0; y < Height; ++y) {
        const auto* row = nebula.data() + y / 2 * w;
        for (int x = 0; x < Width; ++x) {
            int left = x / 2, right = left + x % 2, next = (y % 2) * w;
            auto hue = (row[left] + row[right] + row[left + next] + row[right + next]) * .25f;
            stars_[y * Width + x] = rgba(rgb(hue));
        }
    }
    auto add = [&](int x, int y, Vec3 c) {
        auto& pixel = stars_[y * Width + x];
        pixel = rgba(rgb(channels(pixel) + c));
    };
    for (int i = 0; i < 2980; ++i) {
        int x = 11 + int(sky.random() * (Width - 22)), y = 11 + int(sky.random() * (Height - 22));
        float shine = square(sky.random());
        Vec3 tint = i % 7 ? Vec3 { 169, 210, 255 } : Vec3 { 255, 194, 138 };
        if (i % 11) {
            add(x, y, tint * (.08f + .62f * shine));
        } else {
            bool big = !(i % 77);
            for (int j = -10; j <= 10; ++j) {
                for (int k = -10; k <= 10; ++k) {
                    float falloff = 1 / (1 + .31f * (j * j + k * k));
                    if (big && (!k || !j)) falloff += .56f / (1 + .056f * (j * j + k * k));
                    add(x + k, y + j, tint * (big ? falloff : falloff * falloff * (.38f + .7f * shine)));
                }
            }
        }
    }

    // Orthographic projection of the far moons and the gas giant. The
    // near arc crosses the lit surface and the globe eclipses the far arc.
    auto moon = [&](int cx, int cy, int radius, Color color, bool rings) {
        Vec3 hue = channels(color);
        for (int y = std::max(0, cy - radius * 2); y < std::min(Height, cy + radius * 2); ++y) {
            for (int x = std::max(0, cx - radius * 3); x < std::min(Width, cx + radius * 3); ++x) {
                float u = (x - cx) / float(radius), v = (y - cy) / float(radius);
                float s = .94f * u - .341f * v, t = .341f * u + .94f * v;
                float d2 = u * u + v * v;
                auto& pixel = stars_[y * Width + x];
                Vec3 col = channels(pixel);
                if (d2 <= 1) {
                    float z = std::sqrt(1 - d2);
                    float day = clamp01(.51f - .70f * u - .76f * v + z * .13f);
                    float latitude = t - .23f * z + sky.noise(s * 5, t * 7) * .044f;
                    float cloud = rings ? sky.noise(s * .83f, latitude * 19) + .45f * sky.noise(s * 2, latitude * 46)
                                         : sky.dust(s * 3, t * 3);
                    float stripe = clamp01(.49f + .96f * cloud + .15f * latitude);
                    float rim = square(1 - z);
                    col = Vec3 { 37, 20, 83 } * (1 - day)
                        + (hue * (.67f + .27f * stripe) + Vec3 { 46, 79, 94 } * stripe) * day
                        + Vec3 { 70, 99, 169 } * (rim * (.5f + day));
                } else {
                    float edge = d2 - 1;
                    col += hue * (.34f / (1 + edge * 9) + .26f / (1 + edge * 48));
                }
                if (rings && (d2 > 1 || t > 0)) {
                    float r = std::sqrt(s * s + 18 * t * t);
                    if (r > 1.32f && r < 2.12f && (r < 1.77f || r > 1.84f)) {
                        float fade = clamp01(60 * std::min(r - 1.32f, 2.12f - r));
                        float dust = .68f + .17f * std::cos(31 * r) + .10f * std::cos(89 * r);
                        if (r > 1.95f) dust *= .53f;
                        col += (hue * .45f + Vec3 { 154, 166, 196 } - col) * (fade * dust);
                    }
                }
                pixel = rgba(rgb(col));
            }
        }
    };
    // A radial atmosphere edged with coronal streamers. The star is
    // eclipsed over Stormspire, leaving just the blue rim of light.
    auto sun = [&](int cx, int cy, int radius, Color color, bool eclipse) {
        Vec3 hue = channels(color);
        for (int y = std::max(0, cy - 4 * radius); y < std::min(Height, cy + 4 * radius); ++y)
            for (int x = std::max(0, cx - 4 * radius); x < std::min(Width, cx + 4 * radius); ++x) {
                float u = (x - cx) / float(radius), v = (y - cy) / float(radius);
                float d = std::sqrt(u * u + v * v);
                if (d > 4) continue;
                if (d < 1) {
                    float rim = 1 / (1 + square(48 * (1 - d)));
                    Vec3 body = eclipse ? Vec3 { 7, 8, 45 } + hue * (.07f * (1 - v))
                                        : Vec3 { 255, 249, 182 } + Vec3 { 0, 38, 57 } * (.5f - d - v);
                    stars_[y * Width + x] = rgba(rgb(body + hue * rim));
                } else {
                    float angle = std::atan2(v, u);
                    float ray = .44f + .24f * std::sin(15 * angle) + .17f * std::sin(47 * angle)
                        + .15f * std::sin(109 * angle);
                    float energy = 1.7f / (1 + square((d - 1) * 18))
                        + (.54f + ray) / (1 + square((d - 1) * (4 - 2.6f * ray)));
                    float flare = 1.f / (1 + 87 * v * v) + 1.f / (1 + 91 * u * u);
                    add(x, y, hue * ((energy + flare * .33f) * clamp01((4 - d) * .44f)));
                }
            }
    };
    moon(192, 265, 41, 0x8eaaff, false);
    if (world == 6 || world == 10 || world == 11) {
        sun(1330, 158, 62, g.planet, world == 10);
        if (world == 11) sun(1392, 232, 24, 0x79c7ff, false);
    } else if (world >= 6) {
        moon(1310, 164, 56, g.planet, true);
        moon(1404, 223, 14, 0xc6cfff, false);
    } else {
        moon(1236, 154, 69, g.planet, true);
        moon(1352, 219, 16, 0xc6cfff, false);
    }
    starfieldWorld_ = world;
}

void Raster::beginCosmos(Vec3 from, Vec3 look, float fov, int world, float time)
{
    setup(from, look, fov);
    sky_ = cosmos_ = true;
    ocean_ = -1;
    darkness = dusk = 0;
    world = std::clamp(world, 0, int(std::size(galaxies)) - 1);
    if (starfieldWorld_ != world) starfield(world);
    std::copy(stars_.begin(), stars_.end(), pixels_.begin());
    horizon = galaxies[world].rim;
    mist_ = channels(horizon);
    sun_ = normalized(up * .74f + Up * .53f - side * .68f - aim * .29f);
    if (sun_.y < .24f) sun_ = normalized({ -.61f, .89f, .37f });
    for (int i = 1; i < 53; ++i) {
        float x = std::fmod(i * 397.7f, float(Width));
        float y = std::fmod(i * 501.4f + std::sin(i * 1.62f) * 211.f, float(Height));
        if (std::hypot(x - (world >= 6 ? 1320 : 1236), y - 154) < 90 || std::hypot(x - 192, y - 265) < 50)
            continue;
        float gleam = .52f + .47f * std::sin(1.45f * time + i);
        auto ray = aim + (side * (x - Width * .5f) - up * (y - Height * .5f)) / focus_;
        sparkle(eye + ray * 80, i % 5 ? 0xadebff : Gold, (11 + 11 * gleam) * 80 / focus_, int(189 * gleam), true);
    }
    // A short shower of streaks. Deposit subpixel weights for smooth motion.
    for (int i = 0; i < 4; ++i) {
        float phase = std::fmod(time * .19f + i * .273f, 1.f);
        if (phase < 0 || phase > .34f) continue;
        float x = 301 + 409 * i - phase * 1530, y = 24 + 39 * (i % 3) + phase * 681;
        float fade = std::sin(phase * Pi / .34f);
        for (int k = 0; k < 142; ++k) {
            int u = int(x + k);
            float h = y - k * .445f;
            int v = int(h);
            if (u < 0 || u >= Width || h < 1 || v > Height - 3) continue;
            for (int j = -1; j <= 2; ++j) {
                auto& pixel = pixels_[(v + j) * Width + u];
                float gain = fade * square(1 - k / 142.f) * clamp01(1 - .62f * std::abs(v + j - h));
                pixel = rgba(rgb(channels(pixel) + Vec3 { 153, 215, 255 } * gain));
            }
        }
    }
}

void Raster::beginOcean(Vec3 from, Vec3 look, float fov, int zone, float time)
{
    setup(from, look, fov);
    ocean_ = std::clamp(zone, 0, 2);
    tide_ = time;
    const auto& water = waters[ocean_];
    horizon = water.horizon;
    mist_ = channels(horizon);
    darkness = water.darkness;
    dusk = 0;
    sun_ = normalized({ .51f, 1, -.61f });
    // The ceiling is a horizontal plane reflected in a travelling swell.
    // Fade out high frequencies at grazing angles to avoid distant shimmer.
    const auto& pattern = ripples();
    float height = std::max(.8f, 14 - eye.y);
    for (int y = 0; y < Height; ++y) {
        Vec3 ray = aim + up * ((Height * .5f - y) / focus_);
        auto* dst = pixels_.data() + y * Width;
        Color base = ray.y < 0 ? mix(horizon, water.deep, -ray.y * 2)
                               : mix(horizon, water.surface, ray.y * 1.45f);
        float distance = height / std::max(.01f, ray.y);
        if (distance >= 55 || ray.y <= 0) {
            std::fill_n(dst, Width, rgba(base));
            continue;
        }
        Vec3 step = side * (distance / focus_);
        Vec3 origin = eye + ray * distance - step * (Width * .5f);
        Vec3 hue = channels(base);
        float gain = clamp01((55 - distance) * .037f) * clamp01(ray.y * 8);
        for (int x = 0; x < Width; ++x) {
            Vec3 p = origin + step * x;
            float glint = pattern.sample(p.x * 11 + 6 * time, p.z * 17, time * 35);
            float swell = pattern.sin(20 * p.x + 57 * p.z - time * 56 + glint * 83);
            float fleck = pattern.sin(128 * p.z + 41 * p.x + time * 62 + 43 * swell);
            float bright = (67 + 53 * fleck) * glint + 31 * swell + 19 * fleck - 13;
            dst[x] = 0xff000000 | rgb(hue + water.shaft * (bright * gain));
        }
    }

    // Drifting plankton, anchored in the world so turns have parallax.
    for (int i = 0; i < 2200; ++i) {
        float a = i * 1.722f + time * .35f;
        Vec3 p { std::fmod(i * 29.753f, 80.f) - 40 + std::sin(a),
            std::fmod(i * 6.271f + .17f * time, 14.f), std::fmod(i * 13.479f, 80.f) - 40 + std::cos(a) };
        float d = dot(p - eye, aim);
        if (d < 1 || d > 22 || !visible(p, .12f)) continue;
        float glow = clamp01((22 - d) * .09f) * clamp01((d - 1) * .43f) * (.69f + .31f * std::sin(3 * a));
        sparkle(p, 0x94ffff, .042f, int(170 * glow));
        if (i % 5 == 0) sparkle(p, 0x6fffff, .29f, int(41 * glow));
    }
}

void Raster::aurora(float seconds)
{
    // Two curtains of light rise at different speeds, fixed in world space.
    const float skyline = Height * .5f + focus_ * aim.y / std::max(up.y, .01f);
    if (darkness <= .32f || skyline < 1) return;
    const float strength = clamp01((darkness - .32f) * 2.16f);
    const float yaw = std::atan2(aim.x, -aim.z);
    for (int x = 0; x < Width; ++x) {
        float theta = yaw + std::atan((x - Width * .5f) * up.y / focus_);
        for (int k = 0; k < 2; ++k) {
            float t = theta * (k ? 5 : 7) + seconds * (k ? -.112f : .14f) + 1.82f * k;
            float ripple = std::sin(t) + .37f * std::sin(3 * t + seconds * .34f) + .09f * std::sin(7 * t);
            float low = skyline - focus_ * ((k ? .235f : .149f) + .046f * ripple);
            float length = focus_ * (.197f + .056f * std::cos(2 * t));
            float flame =
                .79f + .13f * std::sin(theta * 157 + seconds * .63f) + .08f * std::sin(theta * 269 - seconds);
            Color light = mix(k ? 0x6163ff : 0x15ff92, k ? 0xec2eff : 0x00ccff,
                .5f + .48f * std::sin(theta * 5 + seconds * .23f));
            Vec3 core = channels(light);
            Vec3 tip = channels(k ? 0x582dce : 0x8259ff);
            float gain = strength * flame * (k ? .51f : .93f);
            for (int y = std::max(0, int(low - length)); y < std::min(Height, int(low + length * .19f));
                ++y) {
                float h = (low - y) / length;
                float weight = gain * square(clamp01(1 - std::max(h, -6 * h)));
                weight += gain * .18f * clamp01(1 - std::abs(h) * 36);
                auto& pixel = pixels_[x + y * Width];
                auto hue = core + (tip - core) * clamp01(h * 1.85f);
                auto src = channels(pixel);
                pixel = rgba(rgb(src + (hue - src * .68f) * weight));
            }
        }
    }
}

void Raster::modelScale(float scale)
{
    if (scale == scale_ || scale <= 0) return;
    eye *= scale_ / scale;
    scale_ = scale;
}

Vec3 Raster::camera(Vec3 p) const
{
    Vec3 v = (p - eye) * scale_;
    return { dot(v, side), dot(v, up), dot(v, aim) };
}

Vec3 Raster::screen(Vec3 v) const
{
    float inv = 1.f / v.z;
    return { Width * .5f + v.x * focus_ * inv, Height * .5f - v.y * focus_ * inv, inv };
}

Vec3 Raster::project(Vec3 p) const
{
    auto v = camera(p);
    return v.z >= Near ? screen(v) : Vec3 { -1, -1, -1 };
}

bool Raster::visible(Vec3 p, float radius) const
{
    auto v = camera(p);
    radius *= scale_;
    return v.z + radius > Near && std::abs(v.x) < v.z * Width * .5f / focus_ + 1.6f * radius
        && std::abs(v.y) < v.z * Height * .5f / focus_ + 1.3f * radius;
}

Vec3 Raster::lightSurface(Color base, Vec3 n, Vec3 p, float emission, float depth, bool polished) const
{
    const float sky = .5f + .5f * n.y;
    float diffuse = clamp01(.07f + .93f * dot(n, sun_));
    float fire = 0;
    for (auto pos : lights_) {
        Vec3 d = pos - p * scale_;
        float f = clamp01(1 - dot(d, d) / 53.f);
        fire += f * f * (.44f + .37f * darkness);
    }

    // Cool hemispheric skylight, warm direct sun and local bounce from fires.
    const auto albedo = channels(base);
    Vec3 factor { .34f + .21f * sky + .8f * diffuse, .36f + .31f * sky + .52f * diffuse,
        .54f + .32f * sky + .19f * diffuse };
    factor.x *= (1 + .28f * dusk * diffuse) * (1 - .73f * darkness);
    factor.y *= (1 - .16f * dusk) * (1 - .57f * darkness);
    factor.z *= (1 - .26f * dusk * diffuse) * (1 - .17f * darkness);
    Vec3 shine { 2 + 3 * darkness, 5 + 6 * darkness, 15 + 13 * darkness };
    if (range_) {
        // Blue sky, warm ground bounce and a directional golden key. Keep
        // saturated reds in shade and leave emissive materials independent.
        factor = { (.38f + .16f * sky + .89f * diffuse) * (1 + .31f * dusk * diffuse) * (1 - .71f * darkness),
            (.31f + .27f * sky + .69f * diffuse) * (1 - .14f * dusk) * (1 - .6f * darkness),
            (.48f + .34f * sky + .18f * diffuse) * (1 - .41f * dusk * diffuse) * (1 - .10f * darkness) };
        float edge = square(1 - clamp01(dot(n, normalized(eye - p))));
        shine = Vec3 { 7, 4, 14 } + Vec3 { 5, 8, 19 } * darkness;
        shine += Vec3 { 1, .74f, .34f } * (diffuse * (5 + 28 * edge) * (1 - darkness));
        shine += Vec3 { .16f, .59f, 1 } * (edge * sky * (9 + 22 * darkness));
    }
    if (polished && emission < .98f) {
        // Smooth ellipsoids and the snake's curved spine take a broad key
        // highlight and a thin reflected edge, even in a moonlit portrait.
        Vec3 view = normalized(eye - p);
        float rim = square(1 - clamp01(dot(n, view)));
        float key = clamp01(dot(n, key_));
        float highlight = clamp01(dot(n, normalized(key_ + view)));
        float specular = square(square(square(highlight)));
        float fill = .44f + .56f * clamp01((emission - .075f) / .46f);
        Vec3 studio { .46f + .23f * sky + .68f * key, .43f + .29f * sky + .53f * key,
            .58f + .21f * sky + .32f * key };
        factor += (studio - factor) * (fill * (.91f - .37f * darkness * (1 - fill)));
        shine += Vec3 { 1, .95f, .74f } * (11 * specular + 35 * square(square(specular)));
        Vec3 bounce = Vec3 { 1, .88f, .44f } + Vec3 { -.79f, .016f, .56f } * darkness;
        shine += Vec3 { .42f, .92f, 1 } * (rim * (12 + 81 * sky));
        shine += bounce * (diffuse * (9 + 107 * rim));
        if (range_) {
            float glint = square(square(specular));
            shine += Vec3 { 1, .93f, .82f } * (28 * glint + 45 * square(glint));
            shine += Vec3 { .37f, .78f, 1 } * (rim * (27 + 37 * darkness));
        }
        fire *= .32f;
        emission *= .12f;
    }
    factor += Vec3 { 1, .49f, .09f } * fire;
    shine += Vec3 { 33, 13, 2 } * fire;
    Vec3 surface { albedo.x * factor.x, albedo.y * factor.y, albedo.z * factor.z };
    surface += shine;
    surface += (albedo - surface) * emission;
    if (ocean_ >= 0) {
        // Red light is absorbed first. Distant silhouettes approach the
        // water colour at their height, but nearby shells retain their hue.
        float d = std::max(0.f, depth - 5);
        float fog = square(d) / (square(d) + 210) * (1 - .39f * emission);
        float high = clamp01((p.y - 5) * .1f);
        Vec3 water = mist_ + (channels(waters[ocean_].surface) - mist_) * (.35f * high);
        surface.x *= 1 - .5f * fog;
        return surface + (water - surface) * fog;
    }
    if (cosmos_) {
        // A coloured grazing reflection on the unlit limb of the globe.
        float grazing = 1 - clamp01(dot(n, normalized(eye - p)));
        return surface + mist_ * (square(grazing) * (.21f + .29f * (1 - diffuse)) * (1 - emission));
    }
    if (range_) {
        // Air over the continent is clear enough to see the next ridge.
        float d = std::max(0.f, depth - 12);
        // A cool veil over the valley floor leaves high ridges distinct.
        float low = clamp01((42 - p.y) / 42);
        float fog = d * (d + 65) / (d * (d + 65) + 66000.f);
        fog *= .77f + .15f * low + .08f * clamp01(d / 530);
        return surface + (mist_ - surface) * (fog * (1 - .38f * emission));
    }
    if (sky_) {
        // Keep the silhouettes of other islands readable across the archipelago.
        float t = std::max(0.f, depth - 9);
        float veil = t * (t + 25) / (t * (t + 25) + 10500.f);
        float low = clamp01((12 - p.y) * .037f);
        return surface + (mist_ - surface) * (veil * (.68f + .22f * low) * (1 - .64f * emission));
    }
    float t = std::max(0.f, depth - 6);
    float haze = t * (t + 17.f) / (t * (t + 17.f) + 905.f - 221 * darkness);
    float low = clamp01(.86f - .065f * p.y);
    return surface + (mist_ - surface) * (haze * (.52f + .35f * low) * (1 - .93f * emission));
}

// Alpha is free until the final resolve. Use it for the amount of sunlight
// the material receives, keeping self-lit windows and shaded normals luminous.
Uint32 Raster::receiver(Vec3 normal, float emission, bool polished) const
{
    if (!range_) return 0xff000000u;
    float direct = clamp01((dot(normal, sun_) - .08f) * 2.55f);
    float material = clamp01((.91f - emission) * 1.92f);
    return Uint32(direct * material * (polished ? 136 : 255)) << 24;
}

void Raster::face(Vec3 a, Vec3 b, Vec3 c, Color color, float emission)
{
    Vec3 n = cross(b - a, c - a);
    if (dot(n, eye - a) < 0) n = -n;
    auto p = (a + b + c) / 3;
    float distance = dot(p - eye, aim) * scale_;
    if (distance < -4) return;
    if (range_ && emission < .89f && distance < 225) castShadow(a, b, c);
    n = normalized(n);
    auto light = rgb(lightSurface(color, n, p, emission, distance, false));
    polygon(a, b, c, light | receiver(n, emission));
}

// Blend contrasting materials along shorelines and paths without smoothing
// the geometric facets of the landscape.
void Raster::tintedFace(Vec3 a, Vec3 b, Vec3 c, Color ca, Color cb, Color cc, float emission)
{
    Vec3 u = camera(a), v = camera(b), w = camera(c);
    if (std::min({ u.z, v.z, w.z }) < Near) {
        face(a, b, c, mix(mix(ca, cb, .5f), cc, 1.f / 3), emission);
        return;
    }
    auto n = normalized(cross(b - a, c - a));
    if (dot(n, eye - a) < 0) n = -n;
    if (range_ && emission < .89f && u.z < 225) castShadow(a, b, c);
    shaded(screen(u), screen(v), screen(w), lightSurface(ca, n, a, emission, u.z, false),
        lightSurface(cb, n, b, emission, v.z, false), lightSurface(cc, n, c, emission, w.z, false),
        receiver(n, emission));
}

void Raster::smoothFace(Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc, Color color, float emission)
{
    Vec3 u = camera(a), v = camera(b), w = camera(c);
    if (std::min({ u.z, v.z, w.z }) < Near) {
        face(a, b, c, color, emission);
        return;
    }
    if (range_ && emission < .89f && u.z < 225) castShadow(a, b, c);
    shaded(screen(u), screen(v), screen(w), lightSurface(color, na, a, emission, u.z, true),
        lightSurface(color, nb, b, emission, v.z, true), lightSurface(color, nc, c, emission, w.z, true),
        receiver((na + nb + nc) / 3, emission, true));
}

// Clip against the near plane before dividing by z. The other four planes
// are handled by the clamped scanline ranges in triangle().
void Raster::polygon(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity)
{
    Vec3 v[] = { camera(a), camera(b), camera(c) };
    if (v[0].z >= Near && v[1].z >= Near && v[2].z >= Near) {
        triangle(screen(v[0]), screen(v[1]), screen(v[2]), color, opacity);
        return;
    }
    Vec3 cut[4];
    int count = 0;
    Vec3 last = v[2];
    for (auto p : v) {
        if ((last.z < Near) != (p.z < Near)) {
            auto t = (Near - last.z) / (p.z - last.z);
            cut[count++] = screen(last + (p - last) * t);
        }
        if (p.z >= Near) cut[count++] = screen(p);
        last = p;
    }
    for (int i = 2; i < count; ++i)
        triangle(cut[0], cut[i - 1], cut[i], color, opacity);
}

namespace {
// Both flat and smoothly lit geometry share the same coverage and reciprocal depth.
template <int Width = ScreenW, int Height = ScreenH, class Span>
void scan(Vec3 a, Vec3 b, Vec3 c, int margin, Span draw)
{
    if (std::max({ a.x, b.x, c.x }) < margin || std::min({ a.x, b.x, c.x }) >= Width - margin) return;
    if (a.y > b.y) std::swap(a, b);
    if (a.y > c.y) std::swap(a, c);
    if (b.y > c.y) std::swap(b, c);
    if (c.y <= 0 || a.y >= Height || c.y - a.y < .0001f) return;
    int start = std::max(0, int(std::ceil(a.y - .5f)));
    int end = std::min(Height, int(std::ceil(c.y - .5f)));
    if (start >= end) return;
    const Vec3 edge = (c - a) / (c.y - a.y);
    const float w = b.x - a.x - (b.y - a.y) * edge.x;
    if (std::abs(w) < .0001f) return;
    const float dz = (b.z - a.z - (b.y - a.y) * edge.z) / w;
    auto half = [&](Vec3 v, Vec3 u, int first, int last) {
        if (first >= last || u.y <= v.y) return;
        auto slope = (u.x - v.x) / (u.y - v.y);
        for (int y = first; y < last; ++y) {
            float x1 = a.x + (y + .5f - a.y) * edge.x;
            float x2 = v.x + (y + .5f - v.y) * slope;
            int lo = std::max(margin, int(std::ceil(std::min(x1, x2) - .5f)));
            int hi = std::min(Width - margin, int(std::ceil(std::max(x1, x2) - .5f)));
            float z = a.z + (y + .5f - a.y) * edge.z;
            if (hi > lo) draw(y, lo, hi, z + (lo + .5f - x1) * dz, dz);
        }
    };
    int split = std::clamp(int(std::ceil(b.y - .5f)), start, end);
    half(a, b, start, split);
    half(b, c, split, end);
}

}

void Raster::SunMap::reset(Vec3 origin, float density)
{
    scale = density;
    x = MapSize * .5f - std::floor(origin.x * scale);
    z = MapSize * .5f - std::floor(origin.z * scale);
    height.assign(MapSize * MapSize, -100.f);
}

void Raster::SunMap::cast(Vec3 a, Vec3 b, Vec3 c)
{
    // A large majority of distant trees miss the close cascade entirely.
    // Reject whole rows before sorting vertices or calculating scan slopes.
    if (std::max({ a.z, b.z, c.z }) * scale + z <= 0 ||
        std::min({ a.z, b.z, c.z }) * scale + z >= MapSize)
        return;
    auto texel = [&](Vec3 p) { return Vec3 { p.x * scale + x, p.z * scale + z, p.y }; };
    // Keep the full light frustum. Casters outside a cropped camera
    // view can still project a shadow onto the visible ground.
    scan<MapSize, MapSize>(texel(a), texel(b), texel(c), 0, [&](int row, int lo, int hi, float h, float dh) {
        float* top = height.data() + row * MapSize;
        for (int i = lo; i < hi; ++i)
            top[i] = std::max(top[i], h + (i - lo) * dh);
    });
}

void Raster::castShadow(Vec3 a, Vec3 b, Vec3 c)
{
    // Shear by the light direction, retaining world height as depth.
    auto project = [&](Vec3 p) { return (p - slope_ * p.y) * scale_; };
    a = project(a);
    b = project(b);
    c = project(c);
    close_.cast(a, b, c);
    distant_.cast(a, b, c);
}

float Raster::SunMap::sample(Vec3 p) const
{
    float u = p.x * scale + x - .5f, v = p.z * scale + z - .5f;
    float border = std::min({ u, v, MapSize - 1 - u, MapSize - 1 - v });
    if (border <= 1) return 0;
    const auto* top = &height[int(v) * MapSize + int(u)];
    float fx = u - int(u), fz = v - int(v);
    // Filter comparisons, not heights, so a treetop cannot stretch to
    // the ground. A texel-sized bias suppresses self-shadowing on slopes.
    auto tap = [&](int i) { return clamp01((top[i] - p.y) * scale - .68f); };
    if (scale < 2) {
        // Distant canopies need a narrower kernel to retain thin trunks.
        float a = tap(0) * (1 - fx) + tap(1) * fx;
        float b = tap(MapSize) * (1 - fx) + tap(MapSize + 1) * fx;
        return (a + (b - a) * fz) * clamp01((border - 1) / 24);
    }
    auto row = [&](int i) {
        return (1 - fx) * (tap(i - 1) + tap(i)) + tap(i) + tap(i + 1) + fx * (tap(i + 1) + tap(i + 2));
    };
    float a = row(0), b = row(MapSize);
    float shadow = (1 - fz) * (row(-MapSize) + a) + a + b + fz * (b + row(2 * MapSize));
    return shadow * (1.f / 16) * clamp01((border - 1) / 24);
}

void Raster::triangle(Vec3 a, Vec3 b, Vec3 c, Color color, int opacity)
{
    const auto pixel = color;
    scan(a, b, c, margin(), [&](int y, int lo, int hi, float z, float dz) {
        int row = y * Width;
        if (opacity == 255) {
            for (int x = lo; x < hi; ++x) {
                float d = z + (x - lo) * dz;
                if (d > depth_[row + x]) {
                    depth_[row + x] = d;
                    pixels_[row + x] = pixel;
                }
            }
        } else {
            for (int x = lo; x < hi; ++x) {
                int prev = shade_[row + x];
                if (opacity > prev && z + (x - lo) * dz >= depth_[row + x]) {
                    pixels_[row + x] =
                        rgba(mix(pixels_[row + x], color, float(opacity - prev) / (255 - prev)));
                    shade_[row + x] = Uint8(opacity);
                }
            }
        }
    });
}

void Raster::shaded(Vec3 a, Vec3 b, Vec3 c, Vec3 ca, Vec3 cb, Vec3 cc, Uint32 receiver)
{
    Vec3 u = b - a, v = c - a;
    float det = u.x * v.y - u.y * v.x;
    if (std::abs(det) < .0001f) return;
    Vec3 dx = ((cb - ca) * v.y - (cc - ca) * u.y) / det;
    Vec3 dy = ((cc - ca) * u.x - (cb - ca) * v.x) / det;
    scan(a, b, c, margin(), [&](int y, int lo, int hi, float z, float dz) {
        int row = y * Width;
        Vec3 start = ca + dx * (lo + .5f - a.x) + dy * (y + .5f - a.y);
        for (int x = lo; x < hi; ++x) {
            float d = z + (x - lo) * dz;
            if (d > depth_[row + x]) {
                depth_[row + x] = d;
                pixels_[row + x] = receiver | rgb(start + dx * float(x - lo));
            }
        }
    });
}

void Raster::disc(Vec3 p, float rx, float rz, Color tint, int opacity)
{
    const auto& dirs = circle[12];
    rx *= 1.16f;
    rz *= 1.16f;
    Vec3 prev { };
    if (!sky_) p.y = ground(p.x, p.z) + .09f;
    const Vec3 center = project(p);
    Vec3 last;
    for (int i = 0; i <= 12; ++i) {
        Vec3 v = { p.x + rx * dirs.x[i], 0, p.z + rz * dirs.z[i] };
        v.y = sky_ ? p.y : ground(v.x, v.z) + .09f;
        auto next = project(v);
        if (i && center.z > 0 && last.z > 0 && next.z > 0) {
            // Fade towards the edge of the footprint using the projected
            // barycentric coordinate of the center of this triangle fan.
            Vec3 a = next - last, b = center - last;
            float area = a.x * b.y - a.y * b.x;
            if (std::abs(area) > .001f) {
                float dx = -a.y / area, dy = a.x / area;
                scan(center, last, next, margin(), [&](int y, int lo, int hi, float z, float dz) {
                    float start = .5f - last.x;
                    for (int x = lo; x < hi; ++x) {
                        int idx = y * Width + x;
                        if (z + (x - lo) * dz < depth_[idx]) continue;
                        float fade = clamp01(2.05f * (dx * (start + x) + dy * (y + .5f - last.y)));
                        int alpha = std::min(255, int(opacity * 1.2f * fade * fade * (3 - 2 * fade)));
                        int old = shade_[idx];
                        if (alpha <= old) continue;
                        pixels_[idx] = (pixels_[idx] & 0xff000000)
                            | mix(pixels_[idx], tint, float(alpha - old) / (255 - old));
                        shade_[idx] = Uint8(alpha);
                    }
                });
            }
        } else if (i)
            polygon(p, prev, v, tint, opacity);
        last = next;
        prev = v;
    }
}

void Raster::orb(Vec3 p, Vec3 size, Color color, int sides, int rings, float emission, float yaw)
{
    float radius = std::max({ size.x, size.y, size.z });
    if (!visible(p, radius)) return;
    // Avoid sub-pixel tessellation on distant details.
    float depth = dot(p - eye, aim);
    if (depth > 0 && radius * focus_ < depth * 5.f) {
        sides = std::min(sides, 5);
        rings = std::min(rings, 3);
    } else if (depth > 0 && radius * focus_ < depth * 10.f) {
        sides = std::min(sides, 8);
        rings = std::min(rings, 4);
    }
    sides = std::clamp(sides, 3, MaxSides);
    auto& dirs = circle[sides];
    Vec3 vx = right(yaw), vz = forward(yaw);
    Vec3 axisX = vx * size.x, axisZ = vz * size.z;
    Vec3 normalX = vx * (size.y * size.z), normalZ = vz * (size.x * size.y);
    bool smooth = sides >= 10 && rings >= 5 && emission < .98f;
    struct Vertex {
        Vec3 point, screen, color;
    };
    Vertex last[MaxSides + 1];
    auto draw = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
        auto normal = cross(b.point - a.point, c.point - a.point);
        bool hidden = dot(normal, eye - a.point) <= 0;
        bool lit = smooth && a.screen.z > 0 && b.screen.z > 0 && c.screen.z > 0;
        if (range_ && (hidden || lit) && emission < .89f && depth * scale_ < 225 && dot(normal, sun_) > 0)
            castShadow(a.point, b.point, c.point);
        if (hidden) return;
        if (lit)
            shaded(a.screen, b.screen, c.screen, a.color, b.color, c.color,
                receiver(normalized(normal), emission, true));
        else
            face(a.point, b.point, c.point, color, emission);
    };
    for (int j = 0; j <= rings; ++j) {
        float angle = Pi * (float(j) / rings - .5f);
        float rad = std::cos(angle);
        float sy = std::sin(angle);
        Vec3 axis = p + Up * (size.y * sy);
        Vertex prev, old;
        for (int i = 0; i <= sides; ++i) {
            Vertex v;
            float x = rad * dirs.x[i], z = rad * dirs.z[i];
            v.point = axis + axisX * x + axisZ * z;
            if (smooth) {
                v.screen = project(v.point);
                Vec3 n = normalized(normalX * x + normalZ * z + Up * (size.x * size.z * sy));
                v.color = lightSurface(color, n, v.point, emission, dot(v.point - eye, aim), true);
            }
            if (j && i) {
                if (j > 1) draw(old, last[i], v);
                if (j < rings) draw(old, v, prev);
            }
            if (j) old = last[i];
            prev = last[i] = v;
        }
    }
}

void Raster::pole(Vec3 a, Vec3 b, float ra, float rb, Color color, int sides, float emission)
{
    Vec3 span = b - a;
    if (!visible((a + b) * .5f, .5f * length(span) + std::max(ra, rb))) return;
    sides = std::clamp(sides, 3, MaxSides);
    auto& dirs = circle[sides];
    Vec3 axis = normalized(span);
    Vec3 x = normalized(cross(axis, std::abs(axis.y) > .9f ? Vec3 { 0, 0, 1 } : Up));
    Vec3 z = cross(axis, x), lo { }, hi { };
    const bool caster = range_ && emission < .89f && dot(a - eye, aim) * scale_ < 225;
    const bool lightAbove = caster && dot(axis, sun_) > 0;
    const bool base = ra > 0 && dot(axis, eye - a) < 0;
    const bool top = rb > 0 && dot(axis, eye - b) > 0;
    for (int i = 0; i <= sides; ++i) {
        auto delta = dirs.x[i] * x + dirs.z[i] * z;
        Vec3 v = a + ra * delta, u = b + rb * delta;
        if (i) {
            // Closed solids have consistent winding. Cull the hidden half and
            // the opposite cap before lighting, clipping and scan conversion.
            if (base)
                face(a, v, lo, color, emission);
            else if (caster && !lightAbove && ra > 0)
                castShadow(a, v, lo);
            if (top)
                face(b, hi, u, color, emission);
            else if (lightAbove && rb > 0)
                castShadow(b, hi, u);
            auto normal = cross(ra > 0 ? v - lo : u - hi, hi - lo);
            if (dot(normal, eye - lo) > 0) {
                if (ra > 0) face(lo, v, u, color, emission);
                if (rb > 0) face(lo, u, hi, color, emission);
            } else if (caster && dot(normal, sun_) > 0) {
                if (ra > 0) castShadow(lo, v, u);
                if (rb > 0) castShadow(lo, u, hi);
            }
        }
        lo = v;
        hi = u;
    }
}

void Raster::sparkle(Vec3 p, Color color, float radius, int brightness, bool star)
{
    glows_.push_back({ p * scale_, color, radius * scale_, brightness, star });
}

namespace {
// Preserve straight edges. Colour breaks along both axes mark the stair
// steps on a diagonal contour, where a small coverage blend is useful.
Uint32 smoothStep(const Uint32* pixel, int threshold)
{
    auto luma = [](Uint32 c) { return int(((c >> 8) & 255) * 2 + ((c >> 16) & 255) + (c & 255)); };
    const int center = luma(*pixel);
    const int top = luma(pixel[-ScreenW]) - center;
    const int bottom = luma(pixel[ScreenW]) - center;
    bool strongV = std::max(std::abs(top), std::abs(bottom)) >= threshold;
    const int west = luma(pixel[-1]) - center;
    const int east = luma(pixel[1]) - center;
    bool strongH = std::max(std::abs(west), std::abs(east)) >= threshold;
    bool up = std::abs(top) > std::abs(bottom);
    bool left = std::abs(west) > std::abs(east);
    bool same = ((up ? top : bottom) ^ (left ? west : east)) >= 0;
    Uint32 a = up ? pixel[-ScreenW] : pixel[ScreenW];
    Uint32 b = left ? pixel[-1] : pixel[1];
    auto avg = ((a ^ b) & 0xfefefefe) >> 1;
    avg += a & b;
    auto part = [](Uint32 p, Uint32 q, Uint32 mask) {
        return (((p & mask) * 5 + (q & mask) * 3) >> 3) & mask;
    };
    Uint32 blended = part(*pixel, avg, 0xff00ff) | part(*pixel, avg, 0x00ff00);
    return strongV && strongH && same ? blended : *pixel;
}
}

void Raster::resolve(bool split)
{
    const auto* clouds = range_ ? &cloudSea() : nullptr;
    const int firstColumn = split ? GridWidth / 4 - 2 : 0;
    const int lastColumn = GridWidth - firstColumn;
    // Project visible surfaces onto a world-aligned grid perpendicular to
    // the sunlight. Each column remembers the highest light blocker. Snapping
    // to whole texels keeps this shadow field stable through camera turns.
    constexpr float scale = 6.f;
    const float sx = sun_.x / sun_.y, sz = sun_.z / sun_.y;
    float altitude = sky_ ? eye.y + aim.y * 11 : 0;
    const float ox = ShadowSize * .5f - std::floor((eye.x + 11 * aim.x - altitude * sx) * scale);
    const float oz = ShadowSize * .5f - std::floor((eye.z + 11 * aim.z - altitude * sz) * scale);
    auto projectSun = [&](Vec3 v) {
        return Vec3 { scale * (v.x - v.y * sx), v.y, scale * (v.z - v.y * sz) };
    };
    Vec3 origin = projectSun(eye) + Vec3 { ox, 0, oz };
    Vec3 across = projectSun(side) * (3 / focus_), down = projectSun(-up) * (3 / focus_);
    Vec3 first = projectSun(aim) - across * (GridWidth * .5f - .5f) - down * (GridHeight * .5f - .5f);
    auto lightCoord = [&](int x, int y, float inv) { return origin + (first + across * x + down * y) / inv; };
    // Other scenes still estimate light blockers from the screen depth.
    if (!range_) {
        std::fill(shadows_.begin(), shadows_.end(), -100.f);
        for (int y = 0; y < GridHeight; ++y) {
            for (int x = 0; x < GridWidth; ++x) {
                float z = depth_[(3 * y + 1) * Width + 3 * x + 1];
                if (z < .027f) continue;
                auto p = lightCoord(x, y, z);
                if (p.x < 0 || p.z < 0 || p.x >= ShadowSize || p.z >= ShadowSize) continue;
                auto& blocker = shadows_[int(p.z) * ShadowSize + int(p.x)];
                blocker = std::max(blocker, p.y);
            }
        }
    }

    // Scattered sunlight passes through gaps between the trees. Sample along
    // radial sightlines towards the brightest distant light on a coarse grid.
    Vec3 source { };
    for (const auto& light : glows_)
        if (light.radius > 20 && dot(light.p - eye, aim) > 55) source = project(light.p) / 3.f;
    float edge = std::min({ source.x, source.y, GridWidth - source.x, GridHeight - source.y });
    float sunGain = source.z > 0 ? clamp01((edge + 28) * .025f) * (1.f + .29f * dusk - .65f * darkness) : 0;
    auto scatter = [&](int x, int y, float depth) {
        float dx = x - source.x, dy = y - source.y;
        float d2 = dx * dx + dy * dy;
        if (d2 > 54000.f || sunGain == 0) return 0.f;
        float distanceGain = square(clamp01(1 - d2 / 54000.f));
        float glow = 66.f / (1.f + d2 * .0013f);
        float light = 0;
        for (int i = 0; i < 12; ++i) {
            float u = .12f + .066f * i;
            int sx = std::clamp(int((x - u * dx) * 3), 0, Width - 1);
            int sy = std::clamp(int((y - u * dy) * 3), 0, Height - 1);
            float block = depth_[sy * Width + sx];
            light += clamp01(2.44f - block * 78.f);
        }
        float sun = square(light / 12);
        // Keep the moon's markings visible under the glow.
        float lunar = 1.f - darkness * (1.f - clamp01((d2 - 245) / 340));
        return lunar * sunGain * (sky_ ? .32f : 1.f) * distanceGain * (glow + 102 * sun)
            * clamp01(1.19f - depth * 4.2f);
    };

    // Project each view ray onto the plane perpendicular to the sun.
    // Rays sharing an azimuth there are lit by the same moving surface gaps.
    const auto* pattern = ocean_ >= 0 ? &ripples() : nullptr;
    auto shafts = [&](int x, int y, float inv) {
        Vec3 dir = first + across * x + down * y;
        float angle = dir.x / std::max(.001f, std::abs(dir.x) + std::abs(dir.z));
        if (dir.z > 0) angle = 2 - angle;
        float u = angle * 512 + (eye.x - eye.z) * .95f;
        float wave = pattern->sin(3 * u + tide_ * 13) + .83f * pattern->sin(5 * u - tide_ * 18);
        float broad = square(clamp01(.46f + .42f * wave));
        float detail = pattern->sin(17 * u - tide_ * 22) + pattern->sin(39 * u + tide_ * 31);
        // Merge narrow beams near the vanishing point when looking upward.
        float spread = clamp01((square(dir.x) + square(dir.z)) * .09f);
        float light = broad * (117 + 32 * detail * spread);
        float height = clamp01(.56f + dir.y * 1.02f);
        float fog = clamp01(1.22f - 6 * inv);
        return fog * height * (9 + light * spread + 89 * square(1 - spread)) * (1 - .45f * darkness);
    };

    // Angular distance from each sky ray to the planet's actual silhouette.
    // This follows the horizon during an orbit, including off-centre views.
    Vec3 centre = normalized(-eye);
    float limb = std::sqrt(clamp01(1 - 144.f / std::max(144.f, dot(eye, eye))));
    // Use opposite pairs of reciprocal-depth samples. Planes give zero
    // curvature, while a nearby tree trunk meeting the ground occludes light.
    // Evaluate this low-frequency lighting at one third of frame resolution.
    for (int y = 0; y < GridHeight; ++y) {
        for (int x = firstColumn; x < lastColumn; ++x) {
            int i = (3 * y + 1) * Width + 3 * x + 1;
            const float* z = &depth_[i];
            float center = *z, occlusion = 0;
            if (center > .025f && x > 6 && x < GridWidth - 7 && y > 6 && y < GridHeight - 7) {
                auto pair = [&](int offset, float weight) {
                    float a = (z[offset] - center) * weight, b = (z[-offset] - center) * weight;
                    float attenuation = clamp01(1 - .12f * std::max(std::abs(a), std::abs(b)));
                    return attenuation * clamp01(a + b - .085f);
                };
                float w = 1.f / (center * .011f + .001f);
                float contact =
                    pair(6, w) + pair(6 * Width, w) + pair(Width * 4 + 4, w) + pair(Width * 4 - 4, w);
                w *= .36f;
                float ambient =
                    pair(18, w) + pair(18 * Width, w) + pair(Width * 13 + 13, w) + pair(Width * 13 - 13, w);
                int margin = std::min({ x, y, GridWidth - 1 - x, GridHeight - 1 - y });
                float weight = clamp01((margin - 6) * .15f) * clamp01((center - .025f) * 36);
                occlusion = (contact * .063f + ambient * .059f) * weight;
                Vec3 p = lightCoord(x, y, center);
                if (!range_ && (sky_ || p.y < 4.6f) && p.x >= 2 && p.z >= 2 && p.x < ShadowSize - 2
                    && p.z < ShadowSize - 2) {
                    // Bilinear sampling softens contacts at the texel boundaries.
                    int ax = int(p.x - .5f), az = int(p.z - .5f);
                    float fx = p.x - ax - .5f, fz = p.z - az - .5f;
                    const auto* block = &shadows_[az * ShadowSize + ax];
                    auto tap = [&](int i) { return clamp01((block[i] - p.y - .26f) * 1.07f); };
                    auto ray = [&](int i) {
                        float a = tap(i) * (1 - fx) + tap(i + 1) * fx;
                        float b = tap(i + ShadowSize) * (1 - fx) + tap(i + ShadowSize + 1) * fx;
                        return a + (b - a) * fz;
                    };
                    float shadow =
                        ray(0) * .4f + (ray(1) + ray(-1) + ray(ShadowSize) + ray(-ShadowSize)) * .15f;
                    float fade = clamp01((center - .036f) * 22) * (sky_ ? 1.f : clamp01((4.6f - p.y) * .45f));
                    occlusion += shadow * fade * (.30f - .21f * darkness) * weight;
                }
            }
            if (range_ && center > 1.f / 550 && (pixels_[i] >> 24) != 0) {
                auto projected = lightCoord(x, y, center);
                Vec3 p { (projected.x - ox) / scale, projected.y, (projected.z - oz) / scale };
                float distance = 1 / center;
                float blend = clamp01((distance - 14) * .11f);
                float shadow = blend < 1 ? close_.sample(p) * (1 - blend) : 0;
                if (blend > 0 && distance < 218) shadow += distant_.sample(p) * blend;
                float strength = (.335f - .175f * darkness) * clamp01((218 - distance) * .014f);
                // Slow cloud banks drift through the valley. Both noise
                // periods tile across each 1200 m region of the wrapped map.
                float u = (p.x - skyTime_ * 1.5f) * (128.f / 1200);
                float v = (p.z + skyTime_ * .5f) * (128.f / 1200);
                float cover = clouds->sample(u * .25f, v * .25f, 31) + .45f * clouds->sample(u, v);
                float broken = (.21f - clamp01(.39f + cover) * .58f) * (1 - darkness);
                broken *= .29f * clamp01((550 - distance) * .004f);
                float sunlight = float(pixels_[i] >> 24) / 255;
                occlusion = occlusion * 1.23f + sunlight * (strength * shadow + broken * (1 - shadow));
            }
            float d2 =
                square((x - GridWidth * .5f) / GridWidth) + square((y - GridHeight * .5f) / GridHeight);
            float vignette = d2 * d2 * .66f;
            auto rgb = channels(pixels_[i]);
            float energy = std::max(0.f, (rgb.x + rgb.y - 432.f) * .35f) + scatter(x, y, center);
            float intensity = 1.045f - std::min(.48f, occlusion) - vignette;
            if (range_) {
                intensity = 1.015f - std::min(.55f, occlusion) - vignette * 1.19f;
                energy *= .78f;
            }
            if (pattern) {
                energy += shafts(x, y, center);
                if (center > .033f) {
                    Vec3 p = lightCoord(x, y, center);
                    float foam = pattern->sample((p.x - ox) * 2, (p.z - oz) * 2, 33 * tide_);
                    float gain = clamp01((center - .033f) * 27) * clamp01((5 - p.y) * .29f)
                        * (1 - .85f * darkness) * (1 - std::min(1.f, 3 * occlusion));
                    intensity += (.6f * foam - .14f) * gain;
                    energy += 21 * foam * gain;
                }
            }
            if (cosmos_ && center == 0) {
                auto ray = aim + (side * (3 * x + 1 - Width / 2) - up * (3 * y + 1 - Height / 2)) / focus_;
                float gap = std::max(0.f, limb - dot(centre, normalized(ray)));
                energy += 91 / (1 + square(gap * 165)) + 31 / (1 + square(gap * 26));
            }
            ambient_[y * GridWidth + x] = { intensity, energy };
        }
    }
    const Vec3 glow = cosmos_ ? mist_ / 255.f : ocean_ >= 0 ? waters[ocean_].shaft
                                 : Vec3 { 1 - darkness * .45f, .77f, .39f + darkness * .61f };
    // Filter the light grid independently of fine surface geometry.
    std::array<float, Width> values, blooms;
    std::array<LightSample, GridWidth + 2> row;
    for (int y = 0; y < Height; ++y) {
        int gy = y / 3;
        int next = std::clamp(gy + y % 3 - 1, 0, GridHeight - 1);
        int above = std::max(0, gy - 2), below = std::min(GridHeight - 1, gy + 2);
        for (int x = 0; x < GridWidth; ++x) {
            auto a = ambient_[gy * GridWidth + x];
            auto b = ambient_[next * GridWidth + x];
            auto c = ambient_[above * GridWidth + x];
            auto d = ambient_[below * GridWidth + x];
            row[x + 1] = { (5 * a.intensity + 3 * b.intensity + c.intensity + d.intensity) * .1f,
                (a.bloom + b.bloom + c.bloom + d.bloom) * .25f };
        }
        row[0] = row[1];
        row[GridWidth + 1] = row[GridWidth];
        for (int x = 0; x < GridWidth; ++x) {
            auto left = row[x], center = row[x + 1], right = row[x + 2];
            auto mix = [&](LightSample& a, LightSample& b, LightSample& c, int k) {
                values[3 * x + k] = (2 * a.intensity + 5 * b.intensity + c.intensity) * .125f;
                blooms[3 * x + k] = (2 * a.bloom + 3 * b.bloom + c.bloom) * .1f;
            };
            mix(left, center, right, 0);
            mix(right, center, left, 2);
            values[3 * x + 1] = (left.intensity + 6 * center.intensity + right.intensity) * .125f;
            blooms[3 * x + 1] = (left.bloom + 4 * center.bloom + right.bloom) * .1f;
        }
        int offset = y * Width;
        auto* src = pixels_.data() + offset;
        auto* dst = resolved_.data() + offset;
        auto illuminate = [&](Uint32 pixel, int x) {
            auto source = channels(pixel);
            float shade = 1.f - values[x];
            Vec3 tint { source.x * 1.22f, source.y, source.z * .62f - 22.f };
            return 0xff000000 | rgb(source - tint * shade + glow * blooms[x]);
        };
        if (y == 0 || y == Height - 1) {
            for (int x = split ? Width / 4 : 0; x < (split ? 3 * Width / 4 : Width); ++x)
                dst[x] = illuminate(src[x], x);
            continue;
        }
        dst[0] = illuminate(src[0], 0);
        dst[Width - 1] = illuminate(src[Width - 1], Width - 1);
        const int threshold = range_ ? 42 : 64;
        for (int x = split ? Width / 4 : 1; x < (split ? 3 * Width / 4 : Width - 1); ++x)
            dst[x] = illuminate(smoothStep(src + x, threshold), x);
    }
}

namespace {
Color film(Color pixel, int style)
{
    Vec3 c = channels(pixel);
    float y = dot(c, { .27f, .61f, .12f });
    if (style == 1) {
        // Honeyed highlights over a muted blue toe.
        return rgb({ 8 + c.x * .91f + y * .17f, 3 + c.y * .87f + y * .106f, 14 + c.z * .66f + y * .12f });
    }
    if (style == 2) {
        // Cool teal shadows with silver highlights.
        float silver = square(y / 255);
        return rgb({ 6 + c.x * .56f + 79 * silver, 12 + c.y * .74f + 54 * silver,
            30 + c.z * .76f + y * .24f });
    }
    if (style == 3) {
        // Lifted blacks, a steeper midtone and a soft paper white.
        float x = y / 255;
        return Uint32(13 + 233 * x * x * (3 - 2 * x)) * 0x010101;
    }
    return pixel;
}
} // namespace

void Raster::finish(int half)
{
    modelScale(1);
    const bool split = half == 1 || half == 2;
    resolve(split);
    if (range_ && grade_ != 0) {
        for (auto& pixel : resolved_)
            pixel = 0xff000000 | film(pixel, grade_);
    }
    const SDL_Rect crop { Width / 4, 0, Width / 2, Height };
    const SDL_Rect viewport { half == 1 ? 0 : Width / 2, 0, Width / 2, Height };
    int offset = split ? viewport.x - crop.x : 0;
    if (SDL_UpdateTexture(frame_.get(), split ? &crop : nullptr, resolved_.data() + (split ? crop.x : 0),
            Width * sizeof(Uint32)) != 0)
        throw std::runtime_error(SDL_GetError());
    if (split) canvas_.clip(&viewport);
    canvas_.blit(frame_.get(), { offset, 0, ScreenW, ScreenH });
    for (const auto& s : glows_) {
        auto pos = project(s.p);
        if (pos.z <= 0 || pos.x < margin() || pos.y < 0 || pos.x >= Width - margin() || pos.y >= Height)
            continue;
        if (depth_[int(pos.y) * Width + int(pos.x)] > pos.z * (1 + 1.3f * pos.z)) continue;
        int size = std::clamp(int(s.radius * pos.z * focus_), 2, 320);
        int x = int(pos.x) + offset;
        if (split && (x + size < viewport.x || x - size >= viewport.x + viewport.w)) continue;
        Color tint = range_ ? film(s.color, grade_) : s.color;
        canvas_.glow(x, int(pos.y), size, tint, s.brightness);
        if (s.star) {
            canvas_.sparkle(x, int(pos.y), std::max(2, size / 5), tint);
            if (range_ && grade_ == 3 && size >= 25) canvas_.fill({ x - 2, int(pos.y) - 2, 4, 4 }, 0xffffff);
        }
    }
    if (split) canvas_.clip(nullptr);
}
} // namespace snakecraft::wild
