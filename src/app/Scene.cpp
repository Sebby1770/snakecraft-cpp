#include "app/Scene.hpp"

#include "sim/Camera.hpp"
#include "sim/Frame.hpp"
#include "sim/Run.hpp"

#include <algorithm>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#include <cmath>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace snakecraft {
namespace {

const char* kTerrainVS = R"glsl(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
void main() {
    fragPos = vertexPosition;
    fragNormal = vertexNormal;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)glsl";

const char* kTerrainFS = R"glsl(
#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 fogColor;
uniform vec3 viewPos;
uniform float time;
uniform float elev;
uniform float texMix;
out vec4 finalColor;
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
void main() {
    float moisture = fragColor.r;
    float river = fragColor.b;
    vec3 mud = vec3(0.22, 0.13, 0.06);
    vec3 moss = vec3(0.10, 0.26, 0.07);
    vec3 litter = vec3(0.27, 0.17, 0.07);
    float patch = noise(fragPos.xz * 0.37);
    float mott = noise(fragPos.xz * 1.35);
    float fine = noise(fragPos.xz * 4.2);
    float mossAmt = smoothstep(0.28, 0.72, moisture * 0.55 + patch * 0.65);
    vec3 albedo = mix(mud, moss, mossAmt);
    albedo = mix(albedo, litter, smoothstep(0.42, 0.78, mott) * 0.55);
    albedo *= 0.84 + 0.26 * fine;
    vec3 detail = texture(texture0, fragPos.xz * 0.15).rgb;
    albedo = mix(albedo, detail, texMix);
    albedo = mix(albedo, vec3(0.03, 0.10, 0.09), river);
    vec3 N = normalize(fragNormal);
    float ndl = max(dot(N, normalize(sunDir)), 0.0);
    float ambient = 0.36 + 0.14 * clamp(elev, 0.0, 1.0);
    vec3 col = albedo * (ambient + ndl * sunColor);
    float shaft = sin(fragPos.x * 0.31 + fragPos.z * 0.17 + time * 0.22);
    shaft = smoothstep(0.40, 0.9, shaft * 0.5 + 0.5);
    shaft *= clamp(elev, 0.0, 1.0) * (1.0 - river);
    col += sunColor * shaft * 0.2;
    float dist = length(fragPos - viewPos);
    float fogAmt = exp(-dist * 0.028);
    col = mix(fogColor, col, clamp(fogAmt, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)glsl";

const char* kFoliageVS = R"glsl(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in mat4 instanceTransform;
uniform mat4 mvp;
uniform float time;
out vec2 fragTex;
out vec3 fragPos;
void main() {
    vec3 origin = vec3(instanceTransform[3]);
    float sway = sin(time * 1.65 + origin.x * 0.47 + origin.z * 0.31);
    sway *= 0.12 * smoothstep(0.04, 1.0, vertexPosition.y);
    vec3 local = vertexPosition + vec3(sway, 0.0, sway * 0.35);
    vec4 world = instanceTransform * vec4(local, 1.0);
    fragPos = world.xyz;
    fragTex = vertexTexCoord;
    gl_Position = mvp * world;
}
)glsl";

const char* kFoliageFS = R"glsl(
#version 330
in vec2 fragTex;
in vec3 fragPos;
uniform sampler2D texture0;
uniform vec3 tint;
uniform vec3 fogColor;
uniform vec3 viewPos;
uniform float elev;
out vec4 finalColor;
void main() {
    vec4 tex = texture(texture0, fragTex);
    if (tex.a < 0.45) discard;
    float light = 0.58 + 0.42 * clamp(elev, 0.0, 1.0);
    vec3 col = tex.rgb * tint * light;
    float fogAmt = exp(-length(fragPos - viewPos) * 0.026);
    col = mix(fogColor, col, clamp(fogAmt, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)glsl";

const char* kBarkVS = R"glsl(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in mat4 instanceTransform;
uniform mat4 mvp;
out vec2 fragTex;
out vec3 fragPos;
out vec3 fragNormal;
void main() {
    vec4 world = instanceTransform * vec4(vertexPosition, 1.0);
    fragPos = world.xyz;
    vec3 axisX = normalize(vec3(instanceTransform[0]));
    vec3 axisY = normalize(vec3(instanceTransform[1]));
    vec3 axisZ = normalize(vec3(instanceTransform[2]));
    fragNormal = normalize(axisX * vertexNormal.x + axisY * vertexNormal.y + axisZ * vertexNormal.z);
    fragTex = vertexTexCoord * vec2(1.0, 2.4);
    gl_Position = mvp * world;
}
)glsl";

const char* kBarkFS = R"glsl(
#version 330
in vec2 fragTex;
in vec3 fragPos;
in vec3 fragNormal;
uniform sampler2D texture0;
uniform vec3 sunDir;
uniform vec3 fogColor;
uniform vec3 viewPos;
uniform float elev;
out vec4 finalColor;
void main() {
    vec3 tex = texture(texture0, fragTex).rgb;
    float ndl = max(dot(normalize(fragNormal), normalize(sunDir)), 0.0);
    float light = 0.34 + 0.9 * ndl * (0.35 + 0.65 * clamp(elev, 0.0, 1.0));
    vec3 col = tex * light;
    float fogAmt = exp(-length(fragPos - viewPos) * 0.026);
    col = mix(fogColor, col, clamp(fogAmt, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)glsl";

const char* kSkyVS = R"glsl(
#version 330
in vec3 vertexPosition;
out float skyY;
void main() {
    skyY = vertexPosition.y;
    gl_Position = vec4(vertexPosition.xy, 1.0, 1.0);
}
)glsl";

const char* kSkyFS = R"glsl(
#version 330
in float skyY;
uniform vec3 zenith;
uniform vec3 horizon;
out vec4 finalColor;
void main() {
    float t = clamp(skyY * 0.5 + 0.5, 0.0, 1.0);
    t = smoothstep(0.02, 0.92, t);
    finalColor = vec4(mix(horizon, zenith, t), 1.0);
}
)glsl";

const char* kWaterVS = R"glsl(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
uniform float time;
out vec2 fragTex;
out vec3 fragPos;
void main() {
    vec3 p = vertexPosition;
    p.y += sin(p.x * 1.7 + time * 1.8) * 0.025 + cos(p.z * 1.4 - time * 1.3) * 0.02;
    fragPos = p;
    fragTex = vertexTexCoord + vec2(time * 0.05, time * 0.03);
    gl_Position = mvp * vec4(p, 1.0);
}
)glsl";

const char* kWaterFS = R"glsl(
#version 330
in vec2 fragTex;
in vec3 fragPos;
uniform vec3 fogColor;
uniform vec3 viewPos;
uniform vec3 sunColor;
uniform float time;
out vec4 finalColor;
void main() {
    float rip = sin(fragTex.x * 28.0 + time * 2.0) * sin(fragTex.y * 22.0 - time * 1.6);
    vec3 deep = vec3(0.02, 0.16, 0.15);
    vec3 foam = vec3(0.55, 0.70, 0.62);
    vec3 col = mix(deep, vec3(0.08, 0.38, 0.34), 0.5 + 0.5 * rip);
    float edge = smoothstep(0.0, 0.15, abs(rip));
    col = mix(col, foam, (1.0 - edge) * 0.18);
    col += sunColor * 0.08;
    float fogAmt = exp(-length(fragPos - viewPos) * 0.03);
    col = mix(fogColor, col, clamp(fogAmt, 0.0, 1.0));
    finalColor = vec4(col, 0.88);
}
)glsl";

const char* kSnakeVS = R"glsl(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 fragPos;
out vec3 fragNormal;
out vec2 fragTex;
void main() {
    fragPos = vertexPosition;
    fragNormal = vertexNormal;
    fragTex = vertexTexCoord;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)glsl";

const char* kSnakeFS = R"glsl(
#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec2 fragTex;
uniform sampler2D texture0;
uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 fogColor;
uniform float ripple;
out vec4 finalColor;
void main() {
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPos);
    float fres = pow(1.0 - max(dot(N, V), 0.0), 2.4);
    vec3 tex = texture(texture0, fragTex * vec2(4.0, 1.0)).rgb;
    vec3 scale = vec3(0.04, 0.28, 0.10);
    float bands = sin(fragTex.x * 70.0) * sin(fragTex.y * 18.0);
    scale *= 0.75 + 0.35 * (0.5 + 0.5 * bands);
    scale = mix(scale, tex, 0.55);
    vec3 gold = vec3(0.85, 0.62, 0.22);
    vec3 col = mix(scale, gold, fres);
    float ndl = max(dot(N, normalize(sunDir)), 0.0);
    col *= 0.35 + 0.9 * ndl * sunColor;
    float along = fragTex.x;
    float wave = exp(-pow((along - ripple) * 10.0, 2.0));
    col += vec3(0.45, 0.95, 0.45) * wave * step(0.001, ripple);
    float fogAmt = exp(-length(fragPos - viewPos) * 0.03);
    col = mix(fogColor, col, clamp(fogAmt, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)glsl";

Mesh uploadMesh(const std::vector<float>& vertices, const std::vector<float>& normals,
    const std::vector<float>& texcoords, const std::vector<unsigned char>& colors,
    const std::vector<unsigned short>& indices)
{
    Mesh mesh {};
    mesh.vertexCount = static_cast<int>(vertices.size() / 3);
    mesh.triangleCount = static_cast<int>(indices.size() / 3);
    mesh.vertices = static_cast<float*>(MemAlloc(vertices.size() * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(normals.size() * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(texcoords.size() * sizeof(float)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(indices.size() * sizeof(unsigned short)));
    for (std::size_t i = 0; i < vertices.size(); ++i) mesh.vertices[i] = vertices[i];
    for (std::size_t i = 0; i < normals.size(); ++i) mesh.normals[i] = normals[i];
    for (std::size_t i = 0; i < texcoords.size(); ++i) mesh.texcoords[i] = texcoords[i];
    for (std::size_t i = 0; i < indices.size(); ++i) mesh.indices[i] = indices[i];
    if (!colors.empty()) {
        mesh.colors = static_cast<unsigned char*>(MemAlloc(colors.size()));
        for (std::size_t i = 0; i < colors.size(); ++i) mesh.colors[i] = colors[i];
    }
    UploadMesh(&mesh, false);
    return mesh;
}

Mesh makeCrossCard(float width, float height)
{
    const float hw = width * 0.5f;
    const std::vector<float> vertices = {
        -hw, 0, 0, hw, 0, 0, hw, height, 0, -hw, height, 0,
        0, 0, -hw, 0, 0, hw, 0, height, hw, 0, height, -hw,
    };
    const std::vector<float> normals = {
        0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1,
        1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0,
    };
    const std::vector<float> tex = {
        0, 0, 1, 0, 1, 1, 0, 1,
        0, 0, 1, 0, 1, 1, 0, 1,
    };
    const std::vector<unsigned short> idx = {
        0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7,
        0, 2, 1, 0, 3, 2, 4, 6, 5, 4, 7, 6,
    };
    return uploadMesh(vertices, normals, tex, {}, idx);
}

Mesh makeTrunk()
{
    constexpr int sides = 6;
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> tex;
    std::vector<unsigned short> indices;
    for (int ring = 0; ring < 2; ++ring) {
        const float y = ring ? 1.f : 0.f;
        const float radius = ring ? 0.08f : 0.22f;
        for (int s = 0; s < sides; ++s) {
            const float ang = static_cast<float>(s) / static_cast<float>(sides) * PI * 2.f;
            const float cx = std::cos(ang);
            const float cz = std::sin(ang);
            vertices.insert(vertices.end(), { cx * radius, y, cz * radius });
            const float nx = cx;
            const float nz = cz;
            const float len = std::sqrt(nx * nx + nz * nz + 0.04f);
            normals.insert(normals.end(), { nx / len, 0.2f / len, nz / len });
            tex.insert(tex.end(), { static_cast<float>(s) / static_cast<float>(sides), y });
        }
    }
    for (int s = 0; s < sides; ++s) {
        const int sn = (s + 1) % sides;
        const unsigned short a = static_cast<unsigned short>(s);
        const unsigned short b = static_cast<unsigned short>(sn);
        const unsigned short c = static_cast<unsigned short>(sides + s);
        const unsigned short d = static_cast<unsigned short>(sides + sn);
        indices.insert(indices.end(), { a, c, b, b, c, d });
    }
    return uploadMesh(vertices, normals, tex, {}, indices);
}

Mesh makeSkyTriangle()
{
    // One triangle covering NDC. The shader ignores raylib's mvp and writes z = 1.
    const std::vector<float> vertices = { -1.f, -1.f, 0.f, 3.f, -1.f, 0.f, -1.f, 3.f, 0.f };
    const std::vector<float> normals = { 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f };
    const std::vector<float> tex = { 0.f, 0.f, 1.f, 0.f, 0.f, 1.f };
    const std::vector<unsigned short> indices = { 0, 1, 2 };
    return uploadMesh(vertices, normals, tex, {}, indices);
}

Texture loadImageTex(const std::string& path, bool repeat)
{
    Image image = LoadImage(path.c_str());
    if (image.data == nullptr) {
        return Texture {};
    }
    ImageFlipVertical(&image);
    Texture texture = LoadTextureFromImage(image);
    UnloadImage(image);
    if (texture.id != 0) {
        if (repeat) GenTextureMipmaps(&texture);
        SetTextureFilter(texture, repeat ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(texture, repeat ? TEXTURE_WRAP_REPEAT : TEXTURE_WRAP_CLAMP);
    }
    return texture;
}

Texture makeLeafTexture()
{
    Image image = GenImageColor(64, 128, Color { 0, 0, 0, 0 });
    ImageDrawRectangle(&image, 29, 8, 6, 112, Color { 18, 70, 24, 255 });
    ImageDrawCircle(&image, 32, 36, 16, Color { 34, 120, 38, 230 });
    ImageDrawCircle(&image, 24, 58, 12, Color { 24, 100, 32, 220 });
    ImageDrawCircle(&image, 40, 70, 13, Color { 40, 130, 46, 220 });
    ImageDrawCircle(&image, 32, 96, 14, Color { 20, 90, 28, 230 });
    Texture texture = LoadTextureFromImage(image);
    UnloadImage(image);
    return texture;
}

void replaceAlbedo(Material& material, Texture texture)
{
    // The 1x1 white map from LoadMaterialDefault is shared. Unloading it
    // breaks every other sampler on macOS.
    material.maps[MATERIAL_MAP_ALBEDO].texture = texture;
}

Sound makeTone(float freq, float seconds, float decay)
{
    Wave wave {};
    wave.sampleRate = 22050;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.frameCount = static_cast<unsigned int>(22050.f * seconds);
    wave.data = MemAlloc(wave.frameCount * sizeof(short));
    auto* samples = static_cast<short*>(wave.data);
    for (unsigned int i = 0; i < wave.frameCount; ++i) {
        const float t = static_cast<float>(i) / 22050.f;
        const float env = std::exp(-t * decay);
        samples[i] = static_cast<short>(std::sin(t * freq * 6.28318f) * env * 14000.f);
    }
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

Vector3 sunDirection(float tod)
{
    const float ang = (tod - 0.25f) * PI;
    const float elev = std::sin(ang);
    const float az = std::cos(ang);
    return Vector3Normalize(Vector3 { az, std::max(elev, 0.08f), 0.25f });
}

Vector3 sunTint(float tod)
{
    if (tod > 0.68f && tod < 0.86f) {
        return Vector3 { 1.0f, 0.62f, 0.32f };
    }
    if (tod >= 0.86f || tod < 0.18f) {
        return Vector3 { 0.45f, 0.55f, 0.85f };
    }
    return Vector3 { 1.0f, 0.97f, 0.86f };
}

Vector3 fogTint(float tod)
{
    if (tod > 0.68f && tod < 0.86f) {
        return Vector3 { 0.45f, 0.24f, 0.14f };
    }
    if (tod >= 0.86f || tod < 0.18f) {
        return Vector3 { 0.03f, 0.05f, 0.08f };
    }
    return Vector3 { 0.55f, 0.72f, 0.62f };
}

Color skyColor(float tod)
{
    if (tod > 0.68f && tod < 0.86f) {
        return Color { 92, 48, 32, 255 };
    }
    if (tod >= 0.86f || tod < 0.18f) {
        return Color { 8, 12, 20, 255 };
    }
    return Color { 126, 176, 196, 255 };
}

void skyBands(float tod, Vector3& zenith, Vector3& horizon)
{
    if (tod > 0.68f && tod < 0.86f) {
        zenith = Vector3 { 0.62f, 0.26f, 0.18f };
        horizon = Vector3 { 0.98f, 0.55f, 0.16f };
        return;
    }
    if (tod >= 0.86f || tod < 0.18f) {
        zenith = Vector3 { 0.015f, 0.03f, 0.10f };
        horizon = Vector3 { 0.04f, 0.07f, 0.16f };
        return;
    }
    zenith = Vector3 { 0.22f, 0.52f, 0.72f };
    horizon = Vector3 { 0.50f, 0.78f, 0.58f };
}

void setVec3(Shader shader, int loc, Vector3 value)
{
    if (loc < 0) {
        return;
    }
    float v[3] = { value.x, value.y, value.z };
    SetShaderValue(shader, loc, v, SHADER_UNIFORM_VEC3);
}

void setFloat(Shader shader, int loc, float value)
{
    if (loc < 0) {
        return;
    }
    SetShaderValue(shader, loc, &value, SHADER_UNIFORM_FLOAT);
}

} // namespace

struct Scene::Gpu {
    Shader terrain {};
    Shader foliage {};
    Shader water {};
    Shader snake {};
    Material terrainMat {};
    Material foliageMat {};
    Material waterMat {};
    Material snakeMat {};
    Mesh terrainMesh {};
    Mesh waterMesh {};
    Mesh cardMesh {};
    Mesh canopyMesh {};
    Mesh trunkMesh {};
    Mesh skyTri {};
    Mesh snakeMesh {};
    Material fernMat {};
    Material crownMat {};
    Material barkMat {};
    Material skyMat {};
    Shader bark {};
    Shader sky {};
    bool terrainReady = false;
    bool snakeReady = false;
    Texture leaf {};
    bool audio = false;
    Sound bite {};
    Sound hurt {};
    Sound chime {};
    unsigned worldSeed = 0;
    struct Card {
        float x = 0.f;
        float z = 0.f;
        float w = 1.f;
        float h = 1.f;
        float yaw = 0.f;
    };
    struct Tree {
        float x = 0.f;
        float z = 0.f;
        float trunkH = 2.4f;
        float yaw = 0.f;
        float crownW = 1.5f;
        float crownH = 1.1f;
    };
    std::vector<Card> grassCards;
    std::vector<Card> fernCards;
    std::vector<Tree> trees;
    std::vector<Matrix> grass;
    std::vector<Matrix> ferns;
    std::vector<Matrix> canopy;
    std::vector<Matrix> crowns;
    std::vector<Matrix> trunks;
    std::vector<Vector3> flies;
    float groundMix = 0.f;
    int tSunDir = -1, tSunColor = -1, tFog = -1, tView = -1, tTime = -1, tElev = -1, tTexMix = -1;
    int bSun = -1, bFog = -1, bView = -1, bElev = -1;
    int skyZenith = -1, skyHorizon = -1;
    int fTime = -1, fTint = -1, fFog = -1, fView = -1, fElev = -1;
    int wTime = -1, wFog = -1, wView = -1, wSun = -1;
    int sView = -1, sSunDir = -1, sSunColor = -1, sFog = -1, sRipple = -1;
    float lastRipple = 0.f;
    float lastYaw = 0.f;
    int lastHp = 5;
    int lastBank = 0;
    bool shot = false;
};

Scene::Scene()
    : gpu_(new Gpu)
{
}

Scene::~Scene()
{
    if (gpu_->snakeReady) {
        UnloadMesh(gpu_->snakeMesh);
    }
    if (gpu_->terrainReady) {
        UnloadMesh(gpu_->terrainMesh);
        UnloadMesh(gpu_->waterMesh);
        UnloadMesh(gpu_->cardMesh);
        UnloadMesh(gpu_->trunkMesh);
        UnloadMesh(gpu_->skyTri);
        if (gpu_->canopyMesh.vaoId != 0) UnloadMesh(gpu_->canopyMesh);
        gpu_->fernMat.shader.id = rlGetShaderIdDefault();
        gpu_->crownMat.shader.id = rlGetShaderIdDefault();
        UnloadMaterial(gpu_->terrainMat);
        UnloadMaterial(gpu_->foliageMat);
        UnloadMaterial(gpu_->fernMat);
        UnloadMaterial(gpu_->crownMat);
        UnloadMaterial(gpu_->barkMat);
        UnloadMaterial(gpu_->skyMat);
        UnloadMaterial(gpu_->waterMat);
        UnloadMaterial(gpu_->snakeMat);
    }
    if (gpu_->audio) {
        UnloadSound(gpu_->bite);
        UnloadSound(gpu_->hurt);
        UnloadSound(gpu_->chime);
        CloseAudioDevice();
    }
    delete gpu_;
}

void Scene::draw(const Run& run, float drawTime, bool wheel, bool paused, float orbit, int bestScore)
{
    Gpu& gpu = *gpu_;
    if (!gpu.terrainReady) {
        const Jungle& jungle = run.jungle();
        constexpr int n = 140;
        const float half = Jungle::kHalf;
        const float step = (half * 2.f) / static_cast<float>(n - 1);
        std::vector<float> vertices;
        std::vector<float> normals;
        std::vector<float> tex;
        std::vector<unsigned char> colors;
        std::vector<unsigned short> indices;
        vertices.reserve(static_cast<std::size_t>(n * n * 3));
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                const float x = -half + step * static_cast<float>(i);
                const float z = -half + step * static_cast<float>(j);
                const float y = jungle.height(x, z);
                const float dhdx = (jungle.height(x + step, z) - jungle.height(x - step, z)) / (2.f * step);
                const float dhdz = (jungle.height(x, z + step) - jungle.height(x, z - step)) / (2.f * step);
                const Vector3 normal = Vector3Normalize(Vector3 { -dhdx, 1.f, -dhdz });
                vertices.insert(vertices.end(), { x, y, z });
                normals.insert(normals.end(), { normal.x, normal.y, normal.z });
                tex.insert(tex.end(), { x * 0.05f, z * 0.05f });
                const unsigned char moisture = static_cast<unsigned char>(jungle.moisture(x, z) * 255.f);
                const unsigned char river = jungle.inRiver(x, z) ? 255 : 0;
                colors.insert(colors.end(), { moisture, 0, river, 255 });
            }
        }
        for (int j = 0; j < n - 1; ++j) {
            for (int i = 0; i < n - 1; ++i) {
                const unsigned short a = static_cast<unsigned short>(j * n + i);
                const unsigned short b = static_cast<unsigned short>(a + 1);
                const unsigned short c = static_cast<unsigned short>(a + n);
                const unsigned short d = static_cast<unsigned short>(c + 1);
                indices.insert(indices.end(), { a, c, b, b, c, d });
            }
        }
        gpu.terrainMesh = uploadMesh(vertices, normals, tex, colors, indices);

        std::vector<float> wv, wn, wt;
        std::vector<unsigned short> wi;
        constexpr int wx = 70;
        constexpr int wz = 10;
        const float z0 = Jungle::kRiverZ - Jungle::kRiverHalfWidth;
        const float z1 = Jungle::kRiverZ + Jungle::kRiverHalfWidth;
        for (int j = 0; j <= wz; ++j) {
            for (int i = 0; i <= wx; ++i) {
                const float x = -36.f + 72.f * (static_cast<float>(i) / wx);
                const float z = z0 + (z1 - z0) * (static_cast<float>(j) / wz);
                wv.insert(wv.end(), { x, 0.22f, z });
                wn.insert(wn.end(), { 0.f, 1.f, 0.f });
                wt.insert(wt.end(), { static_cast<float>(i) / 6.f, static_cast<float>(j) / 2.f });
            }
        }
        for (int j = 0; j < wz; ++j) {
            for (int i = 0; i < wx; ++i) {
                const unsigned short a = static_cast<unsigned short>(j * (wx + 1) + i);
                const unsigned short b = static_cast<unsigned short>(a + 1);
                const unsigned short c = static_cast<unsigned short>(a + (wx + 1));
                const unsigned short d = static_cast<unsigned short>(c + 1);
                wi.insert(wi.end(), { a, c, b, b, c, d });
            }
        }
        gpu.waterMesh = uploadMesh(wv, wn, wt, {}, wi);
        gpu.cardMesh = makeCrossCard(1.f, 1.f);
        gpu.trunkMesh = makeTrunk();
        gpu.skyTri = makeSkyTriangle();

        std::mt19937 rng(run.seed());
        std::uniform_real_distribution<float> spread(-36.f, 36.f);
        std::uniform_real_distribution<float> unit(0.f, 1.f);
        auto accept = [&](float x, float z, float clear) {
            if (jungle.inRiver(x, z)) return false;
            const Vec2 nest = jungle.nest();
            const float dx = x - nest.x;
            const float dz = z - nest.z;
            return dx * dx + dz * dz > clear * clear;
        };
        auto placeCard = [&](std::vector<Gpu::Card>& dst, float x, float z, float w, float h, float yaw) {
            dst.push_back(Gpu::Card { x, z, w, h, yaw });
        };
        for (int i = 0; i < 1700; ++i) {
            const float x = spread(rng);
            const float z = spread(rng);
            if (!accept(x, z, 1.6f)) continue;
            placeCard(gpu.grassCards, x, z, 0.42f + unit(rng) * 0.28f, 0.28f + unit(rng) * 0.22f, unit(rng) * 6.28f);
        }
        for (int i = 0; i < 280; ++i) {
            const float x = spread(rng);
            const float z = spread(rng);
            if (!accept(x, z, 2.2f)) continue;
            placeCard(gpu.fernCards, x, z, 0.5f + unit(rng) * 0.2f, 0.55f + unit(rng) * 0.25f, unit(rng) * 6.28f);
        }
        auto placeTree = [&](float x, float z) {
            const Vec2 nest = jungle.nest();
            const float dx = x - nest.x;
            const float dz = z - nest.z;
            if (dx * dx + dz * dz > 6.5f * 6.5f) return;
            if (jungle.inRiver(x, z)) return;
            const float ground = jungle.height(x, z);
            const float nestGround = jungle.height(nest.x, nest.z);
            if (ground > nestGround + 1.1f) return;
            Gpu::Tree tree;
            tree.x = x;
            tree.z = z;
            tree.trunkH = 1.45f + unit(rng) * 0.4f;
            tree.yaw = unit(rng) * 6.28f;
            tree.crownW = 1.05f + unit(rng) * 0.3f;
            tree.crownH = 0.75f + unit(rng) * 0.2f;
            gpu.trees.push_back(tree);
        };
        {
            const Vec2 nest = jungle.nest();
            for (int i = 0; i < 18; ++i) {
                const float a = -1.15f + 2.3f * (static_cast<float>(i) / 17.f);
                if (std::fabs(a) < 0.38f) continue;
                const float r = 2.4f + unit(rng) * 1.6f;
                const float x = nest.x + std::sin(a) * r;
                const float z = nest.z - std::cos(a) * r;
                if (jungle.inRiver(x, z)) continue;
                placeCard(gpu.fernCards, x, z, 0.5f + unit(rng) * 0.18f, 0.55f + unit(rng) * 0.22f, a);
            }
            for (int i = 0; i < 16; ++i) {
                const float a = -0.85f + 1.7f * (static_cast<float>(i) / 15.f);
                if (std::fabs(a) < 0.22f) continue;
                const float r = 1.9f + unit(rng) * 2.4f;
                const float x = nest.x + std::sin(a) * r;
                const float z = nest.z - std::cos(a) * r;
                if (jungle.inRiver(x, z)) continue;
                placeCard(gpu.grassCards, x, z, 0.38f + unit(rng) * 0.2f, 0.26f + unit(rng) * 0.18f, a);
            }
            placeCard(gpu.fernCards, nest.x - 1.7f, nest.z - 0.5f, 0.62f, 0.7f, 0.4f);
            placeCard(gpu.fernCards, nest.x - 1.15f, nest.z + 1.15f, 0.55f, 0.62f, 1.2f);
            placeCard(gpu.grassCards, nest.x - 0.85f, nest.z - 1.35f, 0.4f, 0.32f, 0.2f);
            placeTree(nest.x - 2.3f, nest.z + 0.5f);
            placeTree(nest.x + 2.5f, nest.z + 0.2f);
            placeTree(nest.x - 3.1f, nest.z - 1.3f);
            placeTree(nest.x + 3.0f, nest.z - 1.0f);
        }
        {
            const Vec2 nest = jungle.nest();
            for (int i = 0; i < 28; ++i) {
                const float a = unit(rng) * 6.28f;
                const float r = 1.4f + unit(rng) * 5.5f;
                const float x = nest.x + std::sin(a) * r;
                const float z = nest.z - std::cos(a) * r;
                const float y = jungle.height(x, z) + 0.35f + unit(rng) * 1.1f;
                gpu.flies.push_back(Vector3 { x, y, z });
            }
        }

        gpu.terrain = LoadShaderFromMemory(kTerrainVS, kTerrainFS);
        gpu.foliage = LoadShaderFromMemory(kFoliageVS, kFoliageFS);
        gpu.water = LoadShaderFromMemory(kWaterVS, kWaterFS);
        gpu.snake = LoadShaderFromMemory(kSnakeVS, kSnakeFS);
        gpu.bark = LoadShaderFromMemory(kBarkVS, kBarkFS);
        gpu.sky = LoadShaderFromMemory(kSkyVS, kSkyFS);
        gpu.terrainMat = LoadMaterialDefault();
        gpu.foliageMat = LoadMaterialDefault();
        gpu.waterMat = LoadMaterialDefault();
        gpu.snakeMat = LoadMaterialDefault();
        gpu.fernMat = LoadMaterialDefault();
        gpu.crownMat = LoadMaterialDefault();
        gpu.barkMat = LoadMaterialDefault();
        gpu.skyMat = LoadMaterialDefault();
        gpu.terrainMat.shader = gpu.terrain;
        gpu.foliageMat.shader = gpu.foliage;
        gpu.waterMat.shader = gpu.water;
        gpu.snakeMat.shader = gpu.snake;
        gpu.fernMat.shader = gpu.foliage;
        gpu.crownMat.shader = gpu.foliage;
        gpu.barkMat.shader = gpu.bark;
        gpu.skyMat.shader = gpu.sky;
        auto take = [&](const char* name, bool repeat) {
            const std::string path = std::string(SNAKECRAFT_ASSET_DIR) + "/" + name;
            if (!FileExists(path.c_str())) return Texture {};
            return loadImageTex(path, repeat);
        };
        Texture ground = take("ground.jpg", true);
        Texture grass = take("grass.png", false);
        Texture fern = take("fern.png", false);
        Texture crown = take("canopy.png", false);
        Texture barkTex = take("bark.jpg", true);
        if (grass.id == 0) grass = makeLeafTexture();
        if (fern.id == 0) fern = makeLeafTexture();
        if (crown.id == 0) crown = makeLeafTexture();
        gpu.leaf = grass;
        if (ground.id != 0) {
            replaceAlbedo(gpu.terrainMat, ground);
            gpu.groundMix = 0.74f;
        }
        replaceAlbedo(gpu.foliageMat, grass);
        replaceAlbedo(gpu.fernMat, fern);
        replaceAlbedo(gpu.crownMat, crown);
        if (barkTex.id != 0) replaceAlbedo(gpu.barkMat, barkTex);
        const std::string scalePath = std::string(SNAKECRAFT_ASSET_DIR) + "/scales.jpg";
        if (FileExists(scalePath.c_str())) {
            Texture scales = LoadTexture(scalePath.c_str());
            if (scales.id != 0) {
                replaceAlbedo(gpu.snakeMat, scales);
            }
        }
        gpu.tSunDir = GetShaderLocation(gpu.terrain, "sunDir");
        gpu.tSunColor = GetShaderLocation(gpu.terrain, "sunColor");
        gpu.tFog = GetShaderLocation(gpu.terrain, "fogColor");
        gpu.tView = GetShaderLocation(gpu.terrain, "viewPos");
        gpu.tTime = GetShaderLocation(gpu.terrain, "time");
        gpu.tElev = GetShaderLocation(gpu.terrain, "elev");
        gpu.tTexMix = GetShaderLocation(gpu.terrain, "texMix");
        gpu.terrain.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(gpu.terrain, "texture0");
        gpu.foliage.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib(gpu.foliage, "instanceTransform");
        gpu.foliage.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(gpu.foliage, "texture0");
        gpu.bark.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib(gpu.bark, "instanceTransform");
        gpu.bark.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(gpu.bark, "texture0");
        gpu.bSun = GetShaderLocation(gpu.bark, "sunDir");
        gpu.bFog = GetShaderLocation(gpu.bark, "fogColor");
        gpu.bView = GetShaderLocation(gpu.bark, "viewPos");
        gpu.bElev = GetShaderLocation(gpu.bark, "elev");
        gpu.skyZenith = GetShaderLocation(gpu.sky, "zenith");
        gpu.skyHorizon = GetShaderLocation(gpu.sky, "horizon");
        gpu.fTime = GetShaderLocation(gpu.foliage, "time");
        gpu.fTint = GetShaderLocation(gpu.foliage, "tint");
        gpu.fFog = GetShaderLocation(gpu.foliage, "fogColor");
        gpu.fView = GetShaderLocation(gpu.foliage, "viewPos");
        gpu.fElev = GetShaderLocation(gpu.foliage, "elev");
        gpu.wTime = GetShaderLocation(gpu.water, "time");
        gpu.wFog = GetShaderLocation(gpu.water, "fogColor");
        gpu.wView = GetShaderLocation(gpu.water, "viewPos");
        gpu.wSun = GetShaderLocation(gpu.water, "sunColor");
        gpu.sView = GetShaderLocation(gpu.snake, "viewPos");
        gpu.sSunDir = GetShaderLocation(gpu.snake, "sunDir");
        gpu.sSunColor = GetShaderLocation(gpu.snake, "sunColor");
        gpu.sFog = GetShaderLocation(gpu.snake, "fogColor");
        gpu.sRipple = GetShaderLocation(gpu.snake, "ripple");
        InitAudioDevice();
        gpu.audio = IsAudioDeviceReady();
        if (gpu.audio) {
            gpu.bite = makeTone(540.f, 0.12f, 18.f);
            gpu.hurt = makeTone(140.f, 0.2f, 8.f);
            gpu.chime = makeTone(720.f, 0.18f, 10.f);
        }
        gpu.worldSeed = run.seed();
        gpu.terrainReady = true;
        gpu.lastHp = run.hp();
        gpu.lastBank = run.bank();
    }

    const float tod = run.timeOfDay();
    const float elev = std::max(0.f, std::sin((tod - 0.25f) * PI));
    const Vector3 sunDir = sunDirection(tod);
    const Vector3 sunCol = sunTint(tod);
    const Vector3 fog = fogTint(tod);
    const float viewYaw = run.snake().yaw() + (paused ? orbit : 0.f);
    const CameraPose pose = cameraPose(run.snake(), run.jungle(), paused ? orbit : 0.f);
    const Vec3 facing = forwardFromYaw(run.snake().yaw());
    const Vec3 viewForward = forwardFromYaw(viewYaw);
    const float hx = run.snake().x();
    const float hz = run.snake().z();
    const float hy = run.jungle().height(hx, hz) + 0.08f;
    const Vector3 head { hx, hy, hz };
    const Vector3 forward { facing.x, 0.f, facing.z };
    const Vector3 right { -viewForward.z, 0.f, viewForward.x };
    const float yawNow = run.snake().yaw();
    const float yawDelta = yawNow - gpu.lastYaw;
    gpu.lastYaw = yawNow;
    const float roll = paused ? 0.f : std::clamp(yawDelta * 8.f, -0.18f, 0.18f);
    Camera3D camera {};
    camera.position = Vector3 { pose.eye.x, pose.eye.y, pose.eye.z };
    camera.target = Vector3 { pose.look.x, pose.look.y, pose.look.z };
    camera.up = Vector3Normalize(Vector3 { right.x * roll, 1.f, right.z * roll });
    camera.fovy = 52.f;
    camera.projection = CAMERA_PERSPECTIVE;
    const Vector3 eye = camera.position;

    gpu.grass.clear();
    gpu.ferns.clear();
    gpu.trunks.clear();
    gpu.crowns.clear();
    const float sx = run.snake().x();
    const float sz = run.snake().z();
    auto nearSnake = [&](float x, float z) {
        const float dx = x - sx;
        const float dz = z - sz;
        if (dx * dx + dz * dz > 64.f) return false;
        const float ex = x - pose.eye.x;
        const float ez = z - pose.eye.z;
        return ex * ex + ez * ez > 0.85f * 0.85f;
    };
    auto cardMatrix = [&](const Gpu::Card& card) {
        const float y = run.jungle().height(card.x, card.z);
        return MatrixMultiply(MatrixTranslate(card.x, y, card.z),
            MatrixMultiply(MatrixRotateY(card.yaw), MatrixScale(card.w, card.h, card.w)));
    };
    const float snakeGround = run.jungle().height(sx, sz);
    auto onNearGround = [&](float x, float z, float top) {
        if (!nearSnake(x, z)) return false;
        const float dx = x - sx;
        const float dz = z - sz;
        const float base = run.jungle().height(x, z);
        if (dx * dx + dz * dz > 9.f && base + top > snakeGround + 1.35f) return false;
        return true;
    };
    for (const Gpu::Card& card : gpu.grassCards) {
        if (onNearGround(card.x, card.z, card.h)) gpu.grass.push_back(cardMatrix(card));
    }
    for (const Gpu::Card& card : gpu.fernCards) {
        if (onNearGround(card.x, card.z, card.h)) gpu.ferns.push_back(cardMatrix(card));
    }
    for (const Gpu::Tree& tree : gpu.trees) {
        if (!onNearGround(tree.x, tree.z, tree.trunkH * 0.66f)) continue;
        const float tex = tree.x - pose.eye.x;
        const float tez = tree.z - pose.eye.z;
        if (tex * tex + tez * tez < 2.6f * 2.6f) continue;
        const float y = run.jungle().height(tree.x, tree.z);
        gpu.trunks.push_back(MatrixMultiply(MatrixTranslate(tree.x, y, tree.z),
            MatrixMultiply(MatrixRotateY(tree.yaw), MatrixScale(1.f, tree.trunkH, 1.f))));
        for (int k = 0; k < 3; ++k) {
            const float lift = tree.trunkH * (0.66f + 0.08f * static_cast<float>(k));
            const float shrink = 1.f - 0.12f * static_cast<float>(k);
            gpu.crowns.push_back(MatrixMultiply(MatrixTranslate(tree.x, y + lift, tree.z),
                MatrixMultiply(MatrixRotateY(tree.yaw + static_cast<float>(k) * 1.05f),
                    MatrixScale(tree.crownW * shrink, tree.crownH, tree.crownW * shrink))));
        }
    }

    if (gpu.audio) {
        if (run.ripple() > 0.f && gpu.lastRipple <= 0.f) PlaySound(gpu.bite);
        if (run.hp() < gpu.lastHp) PlaySound(gpu.hurt);
        if (run.bank() > gpu.lastBank) PlaySound(gpu.chime);
        gpu.lastRipple = run.ripple();
        gpu.lastHp = run.hp();
        gpu.lastBank = run.bank();
    }

    BeginDrawing();
    ClearBackground(skyColor(tod));
    if (gpu.sky.id != 0) {
        Vector3 zenith {};
        Vector3 horizon {};
        skyBands(tod, zenith, horizon);
        setVec3(gpu.sky, gpu.skyZenith, zenith);
        setVec3(gpu.sky, gpu.skyHorizon, horizon);
        rlDisableDepthTest();
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        DrawMesh(gpu.skyTri, gpu.skyMat, MatrixIdentity());
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
        rlEnableDepthTest();
    }
    BeginMode3D(camera);


    setVec3(gpu.terrain, gpu.tSunDir, sunDir);
    setVec3(gpu.terrain, gpu.tSunColor, sunCol);
    setVec3(gpu.terrain, gpu.tFog, fog);
    setVec3(gpu.terrain, gpu.tView, eye);
    setFloat(gpu.terrain, gpu.tTime, drawTime);
    setFloat(gpu.terrain, gpu.tElev, elev);
    setFloat(gpu.terrain, gpu.tTexMix, gpu.groundMix);
    DrawMesh(gpu.terrainMesh, gpu.terrainMat, MatrixIdentity());

    setFloat(gpu.water, gpu.wTime, drawTime);
    setVec3(gpu.water, gpu.wFog, fog);
    setVec3(gpu.water, gpu.wView, eye);
    setVec3(gpu.water, gpu.wSun, sunCol);
    DrawMesh(gpu.waterMesh, gpu.waterMat, MatrixIdentity());

    setFloat(gpu.foliage, gpu.fTime, drawTime);
    setVec3(gpu.foliage, gpu.fFog, fog);
    setVec3(gpu.foliage, gpu.fView, eye);
    setFloat(gpu.foliage, gpu.fElev, elev);
    setVec3(gpu.foliage, gpu.fTint, Vector3 { 0.92f, 1.0f, 0.82f });
    if (!gpu.grass.empty()) {
        DrawMeshInstanced(gpu.cardMesh, gpu.foliageMat, gpu.grass.data(), static_cast<int>(gpu.grass.size()));
    }
    setVec3(gpu.foliage, gpu.fTint, Vector3 { 0.78f, 0.95f, 0.72f });
    if (!gpu.ferns.empty()) {
        DrawMeshInstanced(gpu.cardMesh, gpu.fernMat, gpu.ferns.data(), static_cast<int>(gpu.ferns.size()));
    }
    setVec3(gpu.bark, gpu.bSun, sunDir);
    setVec3(gpu.bark, gpu.bFog, fog);
    setVec3(gpu.bark, gpu.bView, eye);
    setFloat(gpu.bark, gpu.bElev, elev);
    if (!gpu.trunks.empty()) {
        DrawMeshInstanced(gpu.trunkMesh, gpu.barkMat, gpu.trunks.data(), static_cast<int>(gpu.trunks.size()));
    }
    setVec3(gpu.foliage, gpu.fTint, Vector3 { 0.62f, 0.78f, 0.55f });
    if (!gpu.crowns.empty()) {
        DrawMeshInstanced(gpu.cardMesh, gpu.crownMat, gpu.crowns.data(), static_cast<int>(gpu.crowns.size()));
    }

    const Vec2 nest = run.jungle().nest();
    const float nestY = run.jungle().height(nest.x, nest.z);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) / 6.f * 6.28318f + 0.4f;
        const float rad = 0.95f + static_cast<float>(i % 3) * 0.08f;
        const float sr = 0.11f + static_cast<float>(i % 2) * 0.05f;
        DrawSphere(Vector3 { nest.x + std::cos(a) * rad, nestY + sr * 0.7f, nest.z + std::sin(a) * rad },
            sr, Color { static_cast<unsigned char>(90 + i * 8), static_cast<unsigned char>(78 + i * 4), 60, 255 });
    }

    const Color preyColors[4] = {
        { 180, 140, 40, 255 },
        { 70, 160, 60, 255 },
        { 230, 220, 190, 255 },
        { 255, 120, 40, 255 },
    };
    for (const Prey& prey : run.prey()) {
        if (!prey.alive) continue;
        const float y = run.jungle().height(prey.x, prey.z) + 0.08f;
        const float pdx = prey.x - hx;
        const float pdz = prey.z - hz;
        const bool show = run.preyReveal() || (pdx * pdx + pdz * pdz) < 64.f;
        if (!show) continue;
        DrawSphere(Vector3 { prey.x, y, prey.z }, 0.09f + 0.02f * static_cast<float>(prey.kind), preyColors[prey.kind & 3]);
    }

    if (run.rival().hp > 0.f) {
        const float y = run.jungle().height(run.rival().x, run.rival().z) + 0.1f;
        DrawSphere(Vector3 { run.rival().x, y, run.rival().z }, 0.16f, Color { 90, 30, 24, 255 });
    }
    DrawCylinder(Vector3 { run.ants().x, 0.05f, run.ants().z }, run.antRadius(), run.antRadius(), 0.04f, 16,
        Color { 28, 18, 12, 180 });

    for (int i = 0; i < run.jungle().thornCount(); ++i) {
        const Vec2 t = run.jungle().thorn(i);
        const float y = run.jungle().height(t.x, t.z);
        DrawCylinder(Vector3 { t.x, y, t.z }, 0.9f, 0.2f, 0.7f, 7, Color { 40, 70, 30, 255 });
    }

    if (run.telegraph() > 0.f) {
        const float grown = 1.f - run.telegraph() / 1.15f;
        const float radius = 0.3f + grown * 1.5f;
        const float y = run.jungle().height(run.hornbillX(), run.hornbillZ()) + 0.05f;
        DrawCylinder(Vector3 { run.hornbillX(), y, run.hornbillZ() }, radius, radius * 0.2f, 0.04f, 20,
            Color { 10, 10, 10, 140 });
    }

    const auto& body = run.snake().body();
    if (body.size() >= 2) {
        if (gpu.snakeReady) {
            UnloadMesh(gpu.snakeMesh);
            gpu.snakeReady = false;
        }
        constexpr int sides = 8;
        std::vector<float> vertices;
        std::vector<float> normals;
        std::vector<float> tex;
        std::vector<unsigned short> indices;
        const int rings = static_cast<int>(body.size());
        for (int i = 0; i < rings; ++i) {
            const int prev = std::max(0, i - 1);
            const int next = std::min(rings - 1, i + 1);
            Vector3 dir { body[static_cast<std::size_t>(next)].x - body[static_cast<std::size_t>(prev)].x, 0.f,
                body[static_cast<std::size_t>(next)].z - body[static_cast<std::size_t>(prev)].z };
            if (Vector3Length(dir) < 1e-4f) dir = Vector3 { 0.f, 0.f, -1.f };
            dir = Vector3Normalize(dir);
            const Vector3 side = Vector3Normalize(Vector3CrossProduct(dir, Vector3 { 0.f, 1.f, 0.f }));
            const Vector3 up = Vector3CrossProduct(side, dir);
            const float along = static_cast<float>(i) / static_cast<float>(rings - 1);
            float radius = 0.034f + along * 0.036f;
            if (along > 0.8f) radius += (along - 0.8f) * 0.07f;
            const float y = run.jungle().height(body[static_cast<std::size_t>(i)].x, body[static_cast<std::size_t>(i)].z) + radius;
            const Vector3 center { body[static_cast<std::size_t>(i)].x, y, body[static_cast<std::size_t>(i)].z };
            for (int s = 0; s < sides; ++s) {
                const float ang = static_cast<float>(s) / static_cast<float>(sides) * PI * 2.f;
                const Vector3 offset = Vector3Add(Vector3Scale(side, std::cos(ang) * radius), Vector3Scale(up, std::sin(ang) * radius));
                const Vector3 p = Vector3Add(center, offset);
                const Vector3 n = Vector3Normalize(offset);
                vertices.insert(vertices.end(), { p.x, p.y, p.z });
                normals.insert(normals.end(), { n.x, n.y, n.z });
                tex.insert(tex.end(), { along, static_cast<float>(s) / static_cast<float>(sides) });
            }
        }
        for (int i = 0; i < rings - 1; ++i) {
            for (int s = 0; s < sides; ++s) {
                const int sn = (s + 1) % sides;
                const unsigned short a = static_cast<unsigned short>(i * sides + s);
                const unsigned short b = static_cast<unsigned short>(i * sides + sn);
                const unsigned short c = static_cast<unsigned short>((i + 1) * sides + s);
                const unsigned short d = static_cast<unsigned short>((i + 1) * sides + sn);
                indices.insert(indices.end(), { a, c, b, b, c, d });
            }
        }
        gpu.snakeMesh = uploadMesh(vertices, normals, tex, {}, indices);
        gpu.snakeReady = true;
        for (int i = 0; i < rings; i += 2) {
            const float y = run.jungle().height(body[static_cast<std::size_t>(i)].x, body[static_cast<std::size_t>(i)].z) + 0.03f;
            DrawCylinder(Vector3 { body[static_cast<std::size_t>(i)].x, y, body[static_cast<std::size_t>(i)].z },
                0.06f, 0.06f, 0.015f, 6, Color { 0, 0, 0, 70 });
        }
        setVec3(gpu.snake, gpu.sView, eye);
        setVec3(gpu.snake, gpu.sSunDir, sunDir);
        setVec3(gpu.snake, gpu.sSunColor, sunCol);
        setVec3(gpu.snake, gpu.sFog, fog);
        setFloat(gpu.snake, gpu.sRipple, run.ripple());
        DrawMesh(gpu.snakeMesh, gpu.snakeMat, MatrixIdentity());
        Vector3 eyeOffset = Vector3Add(head, Vector3Scale(forward, 0.09f));
        eyeOffset.y += 0.03f;
        const Vector3 eyeSide = Vector3Scale(right, 0.038f);
        const Vector3 pupil = Vector3Scale(forward, 0.014f);
        DrawSphere(Vector3Add(eyeOffset, eyeSide), 0.02f, Color { 236, 228, 186, 255 });
        DrawSphere(Vector3Subtract(eyeOffset, eyeSide), 0.02f, Color { 236, 228, 186, 255 });
        DrawSphere(Vector3Add(Vector3Add(eyeOffset, eyeSide), pupil), 0.009f, Color { 18, 14, 10, 255 });
        DrawSphere(Vector3Add(Vector3Subtract(eyeOffset, eyeSide), pupil), 0.009f, Color { 18, 14, 10, 255 });
    }

    if (tod > 0.62f || tod < 0.16f) {
        for (const Vector3& fly : gpu.flies) {
            const float dx = fly.x - hx;
            const float dz = fly.z - hz;
            if (dx * dx + dz * dz > 64.f) continue;
            const float ex = fly.x - eye.x;
            const float ez = fly.z - eye.z;
            if (ex * ex + ez * ez < 1.6f * 1.6f) continue;
            const float bob = 0.08f * std::sin(drawTime * 2.f + fly.x);
            DrawSphere(Vector3 { fly.x, fly.y + bob, fly.z }, 0.03f, Color { 255, 214, 90, 230 });
        }
    }

    EndMode3D();

    const int width = GetScreenWidth();
    DrawRectangle(18, 18, 340, 86, Color { 8, 12, 8, 150 });
    DrawText(TextFormat("biomass %d    bank %d    tier %d", run.carried(), run.bank(), run.tier()), 30, 28, 20, RAYWHITE);
    DrawText(TextFormat("hp %d    score %d    best %d    %s", run.hp(), run.score(), bestScore,
            run.nearNest() ? "at the nest" : "in the litter"),
        30, 54, 18, Color { 210, 220, 190, 255 });
    DrawText("WASD steer   Space lunge   E bank   Tab upgrades   P pause", 30, 78, 14, Color { 180, 190, 160, 255 });

    if (run.antsOnCompass()) {
        DrawText("tremor: ants are on the compass", 30, 112, 16, Color { 230, 180, 80, 255 });
        const float dx = run.ants().x - hx;
        const float dz = run.ants().z - hz;
        DrawLine(width - 80, 80, width - 80 + static_cast<int>(dx), 80 + static_cast<int>(dz), ORANGE);
    }

    if (wheel) {
        DrawRectangle(0, 0, width, GetScreenHeight(), Color { 0, 0, 0, 90 });
        DrawRectangle(width / 2 - 220, 80, 440, 520, Color { 12, 18, 12, 220 });
        DrawText("Upgrade at the nest", width / 2 - 190, 96, 22, RAYWHITE);
        for (int i = 0; i < static_cast<int>(Upgrade::Count); ++i) {
            const auto id = static_cast<Upgrade>(i);
            const bool have = run.owned(id);
            const bool can = run.canBuy(id);
            Color color = have ? Color { 120, 210, 120, 255 } : (can ? RAYWHITE : Color { 130, 130, 130, 255 });
            const char* key = "1234567890-=";
            DrawText(TextFormat("%c  %s   %d", key[i], upgradeName(id), upgradeCost(id)),
                width / 2 - 190, 136 + i * 34, 20, color);
        }
    }

    if (paused) {
        DrawText("paused", width / 2 - 40, 24, 24, RAYWHITE);
    }
    if (run.dead()) {
        DrawRectangle(0, 0, width, GetScreenHeight(), Color { 0, 0, 0, 120 });
        DrawText("The litter takes you back", width / 2 - 180, GetScreenHeight() / 2 - 20, 28, RAYWHITE);
        DrawText("R starts another run. The nest remembers.", width / 2 - 210, GetScreenHeight() / 2 + 20, 20, Color { 220, 210, 180, 255 });
    }
    if (std::getenv("SNAKECRAFT_SMOKE") != nullptr && !gpu.shot && drawTime > 0.35f) {
        rlDrawRenderBatchActive();
        const char* shotName = std::getenv("SNAKECRAFT_SHOT");
        TakeScreenshot(shotName != nullptr && shotName[0] != '\0' ? shotName : "snakecraft-smoke.png");
        gpu.shot = true;
    }
    EndDrawing();
}

} // namespace snakecraft
