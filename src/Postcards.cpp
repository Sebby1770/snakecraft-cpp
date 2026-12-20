#include "Postcards.hpp"

#include <algorithm>
#include <cmath>

namespace snakecraft::wild {
namespace {
    // Each small landscape is painted once, at the resolution of a pixel-art tile.
    // This keeps the navigation strip independent of the cost of the 3D scenes.
    struct Painting {
        static constexpr int W = 96, H = 48;
        Surface bitmap = pixels(W, H);

        void box(int x, int y, int w, int h, Color c)
        {
            SDL_Rect bounds { x, y, w, h };
            SDL_FillRect(bitmap.get(), &bounds, rgba(c));
        }
        void dot(int x, int y, Color c) { box(x, y, 1, 1, c); }
        void oval(int x, int y, int w, int h, Color c)
        {
            for (int j = -h; j <= h; ++j) {
                int dx = int(w * std::sqrt(1.f - float(j * j) / (h * h)) + .35f);
                box(x - dx, y + j, dx * 2 + 1, 1, c);
            }
        }
        void peak(int x, int base, int w, int h, Color c)
        {
            for (int j = 0; j <= h; ++j) {
                int dx = j * w / h;
                box(x - dx, base - h + j, dx * 2 + 1, 1, c);
            }
        }
        void star(int x, int y, Color c)
        {
            box(x - 2, y, 5, 1, c);
            box(x, y - 2, 1, 5, c);
            dot(x, y, 0xffffff);
        }
        void sky(Color top, Color bottom, bool stars = true)
        {
            for (int y = 0; y < H; ++y)
                box(0, y, W, 1, mix(top, bottom, y / 47.f));
            if (stars)
                for (int i = 0; i < 47; ++i)
                    dot((i * 73) % W, (i * 31 + i * i) % 43, i % 3 ? 0xa0c4ff : 0xffffdc);
        }
        void galaxy()
        {
            sky(0x1e1d66, 0x953eb4);
            oval(47, 23, 20, 20, 0xaafdf6);
            oval(47, 23, 19, 19, 0x5444b3);
            oval(44, 20, 16, 16, 0x17c5d7);
            oval(44, 18, 14, 13, 0x52f0de);
            oval(42, 13, 10, 5, 0xc6ffab);
            oval(36, 17, 5, 4, 0x89e579);
            oval(53, 27, 8, 4, 0x52b682);
            for (int i = -41; i <= 41; ++i) {
                int height = int(7 * std::sqrt(1.f - float(i * i) / 1681));
                int y = 23 - i / 4;
                if (std::abs(i) >= 19) box(47 + i, y - height, 1, 2, 0xe998ff);
                box(47 + i, y + height, 1, 4, 0xfd865e);
                box(47 + i, y + height, 1, 2, 0xffefab);
            }
            star(21, 12, Gold);
            star(79, 31, Ivory);
            oval(73, 7, 3, 3, 0xff9a62);
            oval(72, 6, 2, 2, 0xffdb83);
        }
        void keep()
        {
            sky(0x3674de, 0xb5fff8, false);
            oval(26, 17, 10, 10, 0xffef99);
            for (int i = 0; i < 7; ++i) {
                int x = i * 17, y = 34 + int(6 * std::sin(i * 2.f));
                oval(x, y, 12, 8, 0xdaf1ff);
                oval(x, y + 5, 16, 8, 0xaab9ff);
            }
            for (int i = 0; i < 18; ++i) {
                int w = 24 - i - (i % 4);
                box(49 - w, 30 + i, w * 2, 1, i < 4 ? 0x328c75 : 0x423a78);
            }
            oval(49, 30, 26, 5, 0xa1df51);
            for (int i : { -1, 1, 0 }) {
                int x = 49 + i * 11, y = i ? 21 : 14;
                box(x - 5, y, 11, 31 - y, 0xffe5bd);
                box(x + 1, y, 5, 31 - y, 0xb487a2);
                box(x - 2, y + 2, 3, 5, 0x5f497b);
                peak(x, y, 7, 10, 0xb22e55);
                peak(x - 2, y - 1, 4, 8, 0xff5c4e);
            }
            box(47, 26, 5, 6, 0x503655);
            box(49, 1, 1, 6, Ink);
            box(50, 1, 7, 3, Gold);
            box(40, 34, 4, 14, 0x79ecff);
            box(40, 34, 2, 14, 0xe9ffff);
        }
        void reef()
        {
            sky(0x25f6fa, 0x0a216e, false);
            for (int j = 0; j < 34; ++j)
                for (int i : { 0, 6, 12, 24 })
                    box(47 + i - j / 2, j, i == 0 ? 5 : 2, 1, mix(0x92ffff, 0x106aa0, j / 33.f));
            for (int i = 0; i < 9; ++i) {
                int x = i * 13 - 3, y = 34 + int(9 * std::sin(.55f * i));
                oval(x, y + 14, 13, 15, 0x172463);
                for (int j = -1; j < 2; ++j) {
                    int base = x + j * 4;
                    Color tint = j > 0 ? 0xff9d71 : i % 2 ? 0xff516e : 0xf983ca;
                    box(base, y - 5 + j, 3, 9, tint);
                    oval(base + 1, y - 5 + j, 1, 2, tint);
                    box(base - 2, y - 2, 4, 2, tint);
                }
            }
            for (int i = 0; i < 3; ++i) {
                int x = 26 + i * 16, y = i == 1 ? 14 : 20;
                oval(x, y, 5, 3, 0xffbd36);
                box(x - 2, y - 3, 2, 7, Ivory);
                box(x + 5, y - 2, 3, 5, 0xff8847);
                dot(x - 3, y, Ink);
            }
        }
        void whale()
        {
            sky(0x321672, 0xf58fd6);
            oval(72, 15, 11, 11, 0xffe8b8);
            for (int i = 0; i < 7; ++i)
                oval(16 * i, 45 - i % 3 * 2, 14, 6, 0x8485ee);
            for (int i = 0; i < 50; ++i) {
                int y = 23 - int(9 * std::pow(i / 49.f, 4));
                int h = i < 15 ? int(std::sqrt(225.f - (i - 15) * (i - 15))) : 15 - (i - 15) * 2 / 5;
                box(19 + i, y - h, 1, 2 * h, 0x5bbdff);
                box(19 + i, y, 1, h, 0x4864cd);
                box(19 + i, y + h / 3, 1, h * 2 / 3, 0xffeaff);
            }
            oval(64, 12, 5, 4, 0x61b7ff);
            oval(72, 11, 5, 5, 0x61b7ff);
            oval(30, 22, 3, 3, Ink);
            dot(29, 21, Ivory);
            oval(45, 30, 5, 7, 0x374aa9);
            for (int i : { 11, 53, 81 }) {
                int y = i == 53 ? 7 : 21;
                oval(i, y, 2, 1, Gold);
                box(i + 2, y - 6, 1, 7, Gold);
                box(i + 3, y - 6, 3, 2, Gold);
            }
        }
        void camp(bool cabin)
        {
            sky(cabin ? 0x4956bd : 0xfe665d, 0xffce71);
            oval(65, 17, 10, 10, Ivory);
            for (int i = 0; i < 7; ++i)
                peak(i * 17, 33, 19, 15 + i % 3 * 4, 0x9a5572);
            box(0, 32, W, 16, 0x153c47);
            for (int i : { 3, 12, 19, 72, 84, 93 }) {
                int y = 19 + i % 4 * 4;
                for (int j = 0; j < 3; ++j)
                    peak(i, y + 6 * j, 7 + j, 16, j == 2 ? 0x113740 : 0x177262);
                box(i - 1, y + 12, 3, 10, 0x163a42);
            }
            if (cabin) {
                box(26, 22, 27, 15, 0x974549);
                box(31, 25, 6, 6, Gold);
                box(41, 26, 6, 11, 0x512440);
                peak(39, 22, 18, 13, 0x40234a);
            } else {
                peak(36, 36, 16, 21, 0xff8d35);
                peak(40, 36, 12, 21, Gold);
                peak(43, 36, 6, 14, 0x512440);
            }
            oval(59, 40, 10, 2, 0x9b513e);
            peak(59, 38, 6, 15, 0xff7241);
            peak(60, 38, 4, 9, Gold);
            star(56, 24, Gold);
        }
        void race()
        {
            sky(0x5a2abe, 0xff859d);
            for (int i = 0; i < 9; ++i) {
                int y = 28 + (i * 23) % 16;
                oval(i * 13, y, 13, 7, 0xffd5ce);
                oval(i * 13, y + 4, 13, 5, 0xff95ae);
            }
            for (int i = 0; i < 3; ++i) {
                int x = 16 + i * 19, y = 14 + 3 * i;
                for (int j = 0; j < 100; ++j) {
                    float a = j * .06283f;
                    box(x + int((6 + i * 3) * std::cos(a)), y + int((8 + i * 4) * std::sin(a)), 3, 3,
                        j > 44 ? Gold : 0xfe6629);
                }
                star(x - 3, y - 6 - i * 4, Ivory);
            }
            box(72, 5, 2, 37, 0x401c5e);
            for (int x = 0; x < 5; ++x)
                for (int y = 0; y < 4; ++y)
                    box(74 + x * 4, 5 + y * 4 + x / 2, 4, 4, (x + y) % 2 ? 0x361d62 : Ivory);
        }
        void classic()
        {
            sky(0x242051, 0x134c50, false);
            for (int i = 0; i < W; i += 8)
                for (int j = 0; j < H; j += 8)
                    dot(i, j, 0x5489ae);
            for (int i = 0; i < 11; ++i) {
                int x = 10 + (i < 4 ? i : i < 6 ? 3 : i - 3) * 7;
                int y = i < 4 ? 32 : i < 6 ? 32 - (i - 3) * 7 : 11;
                box(x, y, 6, 6, Lime);
                box(x, y, 6, 2, 0xedff9b);
                if (i == 10) box(x + 3, y + 2, 2, 2, Ink);
            }
            oval(75, 28, 7, 8, 0xff353d);
            oval(82, 28, 7, 8, 0xef2448);
            box(78, 14, 2, 8, 0x924b37);
            oval(83, 16, 4, 2, Lime);
            box(72, 23, 3, 4, Ivory);
        }
    };
} // namespace

Texture postcard(Canvas& c, SceneArt art)
{
    Painting p;
    switch (art) {
    case SceneArt::Galaxy: p.galaxy(); break;
    case SceneArt::Keep: p.keep(); break;
    case SceneArt::Reef: p.reef(); break;
    case SceneArt::Whale: p.whale(); break;
    case SceneArt::Camp: p.camp(false); break;
    case SceneArt::Race: p.race(); break;
    case SceneArt::Classic: p.classic(); break;
    case SceneArt::Cabin: p.camp(true); break;
    }
    auto texture = c.texture(p.bitmap.get());
    SDL_SetTextureScaleMode(texture.get(), SDL_ScaleModeNearest);
    return texture;
}
} // namespace snakecraft::wild
