#include "Graphics.hpp"
#include <SDL_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace snakecraft {

SDL_Rect inset(SDL_Rect r, int n)
{
    return { r.x + n, r.y + n, r.w - 2 * n, r.h - 2 * n };
}

Surface pixels(int width, int height)
{
    Surface surface(SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888));
    if (!surface) throw std::runtime_error(SDL_GetError());
    return surface;
}

Uint32 rgba(Color color, Uint8 opacity)
{
    return (Uint32(opacity) << 24) | color;
}

Color mix(Color a, Color b, float blend)
{
    blend = std::clamp(blend, 0.f, 1.f);
    Color result = 0;
    for (int shift : { 0, 8, 16 }) {
        int lo = (a >> shift) & 255, hi = (b >> shift) & 255;
        result |= static_cast<Color>(lo + (hi - lo) * blend) << shift;
    }
    return result;
}

Canvas::Canvas(SDL_Renderer* renderer, std::filesystem::path assets)
    : renderer_(renderer)
    , assets_(std::move(assets))
{
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    landscape_.reset(IMG_LoadTexture(renderer_, (assets_ / "valley.png").string().c_str()));
    if (!landscape_) throw std::runtime_error(IMG_GetError());

    auto radial = pixels(96, 96);
    for (int y = 0; y < 96; ++y) {
        auto row = reinterpret_cast<Uint32*>(static_cast<char*>(radial->pixels) + y * radial->pitch);
        for (int x = 0; x < 96; ++x) {
            const float f = std::max(0.f, 1.f - std::hypot(x - 47.5f, y - 47.5f) / 48.f);
            row[x] = rgba(0xffffff, static_cast<Uint8>(255 * f * f));
        }
    }
    halo_ = texture(radial.get());
    SDL_SetTextureBlendMode(halo_.get(), SDL_BLENDMODE_ADD);
}

void Canvas::fill(SDL_Rect r, Color c, int opacity)
{
    SDL_SetRenderDrawColor(renderer_, c >> 16, c >> 8, c, opacity);
    SDL_RenderFillRect(renderer_, &r);
}

void Canvas::circle(int x, int y, int radius, Color color, int opacity)
{
    for (int j = -radius; j <= radius; ++j) {
        int d = int(std::sqrt(float(radius * radius - j * j)));
        fill({ x - d, y + j, 2 * d + 1, 1 }, color, opacity);
    }
}

void Canvas::box(SDL_Rect r, Color color, int cut)
{
    cut = std::min({ cut, r.w / 2, r.h / 2 });
    fill({ r.x + cut, r.y, r.w - 2 * cut, r.h }, color);
    fill({ r.x, r.y + cut, r.w, r.h - 2 * cut }, color);
}

void Canvas::panel(SDL_Rect r, Color color, Color rim)
{
    box({ r.x, r.y + 5, r.w, r.h }, Ink, 8);
    box(r, Ink, 8);
    box(inset(r, 3), rim, 6);
    box(inset(r, 6), color, 4);
    fill({ r.x + 12, r.y + 6, r.w - 24, 2 }, mix(color, rim, .4f));
}

void Canvas::blit(SDL_Texture* image, SDL_Rect r, double angle, SDL_RendererFlip flip)
{
    SDL_RenderCopyEx(renderer_, image, nullptr, &r, angle, nullptr, flip);
}

void Canvas::clip(const SDL_Rect* rect)
{
    SDL_RenderSetClipRect(renderer_, rect);
}

Texture Canvas::texture(SDL_Surface* surface)
{
    Texture t(SDL_CreateTextureFromSurface(renderer_, surface));
    if (!t) throw std::runtime_error(SDL_GetError());
    return t;
}

Texture Canvas::streaming(int width, int height)
{
    Texture t(SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height));
    if (!t) throw std::runtime_error(SDL_GetError());
    SDL_SetTextureScaleMode(t.get(), SDL_ScaleModeLinear);
    return t;
}

bool Canvas::savePhoto(const std::filesystem::path& path, const std::function<void()>& draw)
{
    // Render at the game's native size so Retina scaling, letterboxing and
    // window dimensions never crop the photo. Capture before compositing UI.
    auto image = pixels(ScreenW, ScreenH);
    Texture target(SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
        ScreenW, ScreenH));
    auto* previous = SDL_GetRenderTarget(renderer_);
    if (!target || SDL_SetRenderTarget(renderer_, target.get()) != 0) return false;
    draw();
    bool ok = SDL_RenderReadPixels(renderer_, nullptr, SDL_PIXELFORMAT_ARGB8888, image->pixels, image->pitch) == 0;
    if (SDL_SetRenderTarget(renderer_, previous) != 0) throw std::runtime_error(SDL_GetError());
    return ok && IMG_SavePNG(image.get(), path.string().c_str()) == 0;
}

void Canvas::glow(int x, int y, int radius, Color c, int opacity)
{
    SDL_SetTextureColorMod(halo_.get(), c >> 16, c >> 8, c);
    SDL_SetTextureAlphaMod(halo_.get(), opacity);
    blit(halo_.get(), { x - radius, y - radius, 2 * radius, 2 * radius });
}

void Canvas::sparkle(int x, int y, int s, Color c)
{
    if (s < 1) return;
    fill({ x - s, y - 1, s * 2, 2 }, c);
    fill({ x - 1, y - s, 2, s * 2 }, c);
    if (s >= 5) fill({ x - 2, y - 2, 4, 4 }, 0xfffddf);
}

// Cache white glyph runs. Color, position and shadows can change every frame.
int Canvas::text(
    const std::string& str, int x, int y, int size, Color c, Align align, int maxWidth, int shadow)
{
    if (str.empty()) return 0;
    auto& font = fonts_[size];
    if (!font) {
        font.reset(TTF_OpenFont((assets_ / "Jersey10-Regular.ttf").string().c_str(), size));
        if (!font) throw std::runtime_error(TTF_GetError());
        TTF_SetFontHinting(font.get(), TTF_HINTING_LIGHT);
    }
    if (labels_.size() > 384) labels_.clear();
    auto& label = labels_[{ size, str }];
    if (!label) {
        Surface image(TTF_RenderUTF8_Blended(font.get(), str.c_str(), { 255, 255, 255, 255 }));
        if (!image) throw std::runtime_error(TTF_GetError());
        label = texture(image.get());
    }
    int w, h;
    SDL_QueryTexture(label.get(), nullptr, nullptr, &w, &h);
    if (w > maxWidth) {
        h = h * maxWidth / w;
        w = maxWidth;
    }
    if (align == Align::Center) x -= w / 2;
    if (align == Align::Right) x -= w;
    if (shadow) {
        SDL_SetTextureColorMod(label.get(), 5, 16, 25);
        blit(label.get(), { x, y - h / 2 + shadow, w, h });
    }
    SDL_SetTextureColorMod(label.get(), c >> 16, c >> 8, c);
    blit(label.get(), { x, y - h / 2, w, h });
    return w;
}

// A seven-column, hand-lettered face. Each row is a bit mask from left to right.
void Canvas::logo(int x, int y, int u, bool stacked)
{
    static constexpr std::array<std::array<int, 9>, 10> glyphs {
        { { 62, 127, 99, 96, 62, 3, 99, 127, 62 }, // S
            { 99, 115, 115, 123, 127, 111, 103, 103, 99 }, { 28, 62, 119, 99, 99, 127, 127, 99, 99 },
            { 99, 103, 110, 124, 120, 124, 110, 103, 99 }, { 127, 127, 96, 96, 126, 96, 96, 127, 127 },
            { 62, 127, 99, 96, 96, 96, 99, 127, 62 }, { 126, 127, 99, 99, 127, 124, 110, 103, 99 },
            { 28, 62, 119, 99, 99, 127, 127, 99, 99 }, { 127, 127, 96, 96, 126, 126, 96, 96, 96 },
            { 127, 127, 28, 28, 28, 28, 28, 28, 28 } }
    };
    for (int pass = 0; pass < 4; ++pass) {
        for (int i = 0; i < 10; ++i) {
            const int left = x + (stacked ? i % 5 : i) * 8 * u;
            const int top = y + (stacked ? i / 5 : 0) * 12 * u;
            bool green = i < 5;
            for (int r = 0; r < 9; ++r) {
                const int mask = glyphs[i][r];
                for (int col = 0; col < 7; ++col) {
                    if (!(mask & (64 >> col))) continue;
                    SDL_Rect rect { left + col * u, top + r * u, u, u };
                    int bevel = std::max(1, u / 3);
                    if (pass == 0) {
                        rect.h += 2 * u;
                        fill(inset(rect, -(u / 2 + bevel)), Ink);
                    } else if (pass == 1) {
                        rect.y += u + bevel;
                        fill(inset(rect, -bevel), green ? 0x145934 : 0x873926);
                    } else if (pass == 2) {
                        rect.y += bevel * 2;
                        fill(rect, green ? 0x48ab38 : 0xe68326);
                    } else {
                        auto color = mix(green ? 0xe6ff88 : 0xfff8cb, green ? 0x84df36 : 0xffbb37, r / 8.f);
                        fill(rect, color);
                        if (r == 0 || !(glyphs[i][r - 1] & (64 >> col)))
                            fill({ rect.x, rect.y, u, bevel }, green ? 0xf6ffd0 : 0xfffdeb);
                    }
                }
            }
        }
    }
}

void Canvas::backdrop(double time)
{
    blit(landscape_.get(), { 0, 0, ScreenW, ScreenH });
    for (int i = 0; i < 35; ++i) {
        double phase = time * (.45 + .09 * (i % 4)) + i * 17.7;
        int x = (i * 229 + 41) % ScreenW + int(21 * std::sin(phase));
        int y = (i * 431 + 130) % ScreenH + int(35 * std::cos(.67 * phase));
        int light = int(125 + 120 * std::sin(2 * phase));
        glow(x, y, 14, Gold, light * 2 / 3);
        fill({ x - 2, y - 2, 4, 4 }, 0xfff394, light);
    }
    for (int i = 0; i < 3; ++i)
        sparkle(820 + i * 50, i == 0 ? 275 : (i == 1 ? 240 : 345), int(8 + 7 * std::cos(4 * time + i * 2)),
            0xfffa9e);
}

} // namespace snakecraft
