#pragma once

#include <SDL.h>
#include <SDL_ttf.h>

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace snakecraft {

constexpr int ScreenW = 1440;
constexpr int ScreenH = 810;
using Color = Uint32;
constexpr Color Ink = 0x071523, Night = 0x102839, Slate = 0x1a4051, Line = 0x396274;
constexpr Color Ivory = 0xfff4d6, Mist = 0xa6c8c9, Gold = 0xffd363, Lime = 0xb7ed59;
constexpr Color Aqua = 0x62eced, Coral = 0xff847c;

struct Destroy {
    void operator()(SDL_Window* w) const { SDL_DestroyWindow(w); }
    void operator()(SDL_Renderer* r) const { SDL_DestroyRenderer(r); }
    void operator()(SDL_Texture* t) const { SDL_DestroyTexture(t); }
    void operator()(SDL_Surface* s) const { SDL_FreeSurface(s); }
    void operator()(TTF_Font* f) const { TTF_CloseFont(f); }
};
template <class T> using Owned = std::unique_ptr<T, Destroy>;
using Texture = Owned<SDL_Texture>;
using Surface = Owned<SDL_Surface>;

enum class Align { Left, Center, Right };

class Canvas {
public:
    Canvas(SDL_Renderer* renderer, std::filesystem::path assets);
    void fill(SDL_Rect rect, Color color, int opacity = 255);
    void circle(int x, int y, int radius, Color color, int opacity = 255);
    void box(SDL_Rect rect, Color color, int cut = 4);
    void facet(SDL_Rect r, Color top, Color bottom, int cut = 10, int alpha = 255);
    void line(int x1, int y1, int x2, int y2, Color color, int alpha = 255);
    void panel(SDL_Rect rect, Color color = Night, Color rim = Line);
    void blit(SDL_Texture* image, SDL_Rect rect, double angle = 0, SDL_RendererFlip flip = SDL_FLIP_NONE);
    Texture texture(SDL_Surface* surface);
    Texture streaming(int width, int height);
    bool savePhoto(const std::filesystem::path& path, const std::function<void()>& draw);
    void glow(int x, int y, int radius, Color color, int opacity);
    void sparkle(int x, int y, int size, Color color);
    int text(const std::string& str, int x, int y, int size, Color color = Ivory, Align align = Align::Left,
        int maxWidth = ScreenW, int shadow = 0);
    void logo(int x, int y, int unit, bool stacked, bool aurora = false);
    void backdrop(double seconds);
    void clip(const SDL_Rect* rect);

private:
    SDL_Renderer* renderer_;
    std::filesystem::path assets_;
    Texture landscape_, halo_;
    std::map<int, Owned<TTF_Font>> fonts_;
    std::map<std::pair<int, std::string>, Texture> labels_;
};

SDL_Rect inset(SDL_Rect r, int n);
Surface pixels(int width, int height);
Color mix(Color a, Color b, float blend);
Uint32 rgba(Color color, Uint8 opacity = 255);

} // namespace snakecraft
