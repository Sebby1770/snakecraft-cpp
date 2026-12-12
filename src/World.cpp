#include "World.hpp"
#include "Sprites.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace snakecraft {
namespace {

    constexpr SDL_Rect Arena { 28, 84, 1152, 648 };

    int angle(Direction d)
    {
        switch (d) {
        case Direction::Up:
            return 270;
        case Direction::Down:
            return 90;
        case Direction::Left:
            return 180;
        default:
            return 0;
        }
    }

    int shortDelta(int from, int to, int extent)
    {
        int delta = to - from;
        if (delta > extent / 2) delta -= extent;
        if (delta < -extent / 2) delta += extent;
        return delta;
    }

} // namespace

Sprite blockIcon(Tile t)
{
    switch (t) {
    case Tile::Wood:
        return Sprite::Wood;
    case Tile::Stone:
        return Sprite::Stone;
    case Tile::Sand:
        return Sprite::Sand;
    case Tile::Ore:
        return Sprite::Ore;
    default:
        return Sprite::Dirt;
    }
}

Sprite fruitIcon(FoodKind f)
{
    return f == FoodKind::Regular ? Sprite::Apple : f == FoodKind::Golden ? Sprite::Golden : Sprite::Poison;
}

World::World(Canvas& canvas)
    : c_(canvas)
{
    static_assert(art::stamps.size() == static_cast<int>(Sprite::Count));
    auto sheet = pixels(16, 16);
    for (size_t i = 0; i < art::stamps.size(); ++i) {
        const auto& stamp = art::stamps[i];
        for (int y = 0; y < 16; ++y) {
            auto row = reinterpret_cast<Uint32*>(static_cast<char*>(sheet->pixels) + y * sheet->pitch);
            for (int x = 0; x < 16; ++x) {
                char p = stamp.rows[y][x];
                row[x] = p == '.' ? 0 : rgba(stamp.colors[p - '0']);
            }
        }
        sprites_[i] = c_.texture(sheet.get());
    }
}

void World::icon(Sprite s, int x, int y, int size, double rotation, bool mirror)
{
    c_.blit(sprites_[static_cast<int>(s)].get(), { x - size / 2, y - size / 2, size, size }, rotation,
        mirror ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void World::reset()
{
    previous_.clear();
    effects_.clear();
    terrain_.reset();
    impact_ = -1;
}

SDL_Point World::center(Point p) const
{
    return { board_.x + p.x * cell_ + cell_ / 2, board_.y + p.y * cell_ + cell_ / 2 };
}

// Paint one low-resolution ground texture per seed. Decorations never obstruct movement.
void World::ground(const Game& game)
{
    cell_ = std::min(Arena.w / game.width(), Arena.h / game.height());
    int size = std::max(2, cell_ / 2);
    auto floor = pixels(size * game.width(), size * game.height());
    const int season = (game.valley() - 1) % 3;
    std::mt19937 rng(game.seed() + season);
    // Forest, cavern, and dunes at sunrise, in frost and in autumn.
    struct Palette {
        Color woods, grass, dark, stone, clay, sand;
    };
    constexpr Palette colors[] = { { 0x05423d, 0x4cb960, 0x151833, 0x484e84, 0x8e3f36, 0xe8a654 },
        { 0x0c5261, 0x70b3ab, 0x17193a, 0x5658a4, 0x47345a, 0xc18e88 },
        { 0x4b2c45, 0xcc633b, 0x241833, 0x783456, 0x702539, 0xdb703e } };
    const Palette& palette = colors[season];
    auto dot = [&](int x, int y, int w, int h, Color color) {
        SDL_Rect r { x, y, w, h };
        SDL_FillRect(floor.get(), &r, rgba(color));
    };
    for (int j = 0; j < game.height(); ++j) {
        for (int i = 0; i < game.width(); ++i) {
            const Biome zone = game.biomeAt({ i, j });
            const bool green = zone == Biome::Forest, sand = zone == Biome::Desert;
            const int x = i * size, y = j * size;
            // Broad pools of light break up the checkerboard.
            float wave = .07f * std::sin(.57 * i + .54 * j) + .06f * std::cos(.28 * i - .67 * j);
            float light = .46f + wave + .105f * ((i + j) % 2) + .016f * int(rng() % 5);
            if (!i || !j || i == game.width() - 1 || j == game.height() - 1) light -= .15f;
            const auto forest = mix(palette.woods, palette.grass, light);
            const auto cave = mix(palette.dark, palette.stone, light);
            const auto desert = mix(palette.clay, palette.sand, light);
            // Feather each border in pixel clusters. Every cell is still fully walkable.
            auto sample = [&](int px, int py, float jitter) {
                float u = float(px) / size, v = float(py) / size;
                float bank = .55f * std::sin(v * .66f) + .24f * std::sin(v * 1.8f) + jitter;
                float west = (u - game.width() / 3 + bank) / 2.8f + .5f;
                float east = (u - (game.width() * 2) / 3 - bank) / 2.8f + .5f;
                return mix(mix(forest, cave, west), desert, east);
            };
            Color tile = sample(x + size / 2, y + size / 2, 0);
            Color low = mix(tile, Ink, .22f);
            Color high = mix(tile, green ? 0xc9fc71 : sand ? 0xffed97 : 0x8e9bd6, .24f);
            dot(x, y, size, size, tile);
            if (std::abs(i - game.width() / 3) < 4 || std::abs(i - game.width() * 2 / 3) < 4) {
                for (int py = 0; py < size; py += 2) {
                    for (int px = 0; px < size; px += 2) {
                        Color fleck = sample(x + px, y + py, (int(rng() % 9) - 4) * .055f);
                        dot(x + px, y + py, std::min(2, size - px), std::min(2, size - py), fleck);
                    }
                }
            }
            dot(x, y + size - 1, size, 1, mix(tile, Ink, .08f));
            if (size < 10) continue;
            for (int k = 0; k < 3; ++k) {
                int a = x + 1 + rng() % (size - 5), b = y + 2 + rng() % (size - 4);
                dot(a, b, 1 + rng() % 3, 1, (rng() % 2 == 0) ? low : high);
            }
            int a = x + 4 + rng() % (size - 8), b = y + 4 + rng() % (size - 8);
            if (green && rng() % 2 == 0) {
                dot(a - 2, b, 6, 1, low);
                for (int k = -1; k <= 1; ++k) {
                    dot(a + k, b - 2, 1, 2, low);
                    dot(a + 2 * k, b - 3 + (k != 0), 1, 2, high);
                }
                if (rng() % 4 == 0) {
                    Color petals = rng() % 2 ? 0xffbc7f : 0xffdf9a;
                    dot(a - 1, b - 4, 3, 1, petals);
                    dot(a, b - 5, 1, 3, 0xfff3cc);
                    dot(a, b - 4, 1, 1, Gold);
                    dot(a + 4, b - 2, 1, 1, petals);
                }
            } else if (sand && rng() % 3 == 0) {
                dot(a - 4, b + 1, 4, 1, low);
                dot(a, b, 4, 1, low);
                dot(a + 1, b + 1, 4, 1, high);
                dot(a - 3, b + 2, 4, 1, high);
            } else if (!green && !sand && rng() % 3 == 0) {
                dot(a - 3, b, 5, 2, low);
                dot(a - 2, b - 1, 3, 1, high);
                dot(a + 3, b + 1, 2, 1, high);
                dot(a + 3, b + 2, 3, 1, low);
                if (rng() % 3 == 0) {
                    dot(a - 3, b - 2, 1, 2, low);
                    dot(a - 5, b - 3, 3, 1, low);
                    dot(a - 6, b - 5, 2, 2, low);
                    dot(a - 3, b - 3, 2, 1, high);
                    dot(a - 6, b - 6, 2, 1, high);
                }
            }
        }
    }
    terrain_ = c_.texture(floor.get());
}

void World::burst(Point at, Color color, double now, const std::string& label)
{
    effects_.push_back({ at, color, now, label });
}

void World::drawSnake(const Game& game, double time, double motion)
{
    const auto& body = game.snake();
    // Interpolate each segment along its actual last step, including across a portal.
    auto position = [&](size_t i) {
        SDL_Point p = center(body[i]);
        if (i < previous_.size()) {
            auto old = center(previous_[i]);
            p.x += int(std::round(shortDelta(p.x, old.x, board_.w) * (1 - motion)));
            p.y += int(std::round(shortDelta(p.y, old.y, board_.h) * (1 - motion)));
        }
        return p;
    };
    for (size_t n = body.size(); n > 0; --n) {
        const size_t i = n - 1;
        SDL_Point p = position(i);
        int dx = 0, dy = 0;
        if (i < previous_.size() && motion < 1) {
            if (std::abs(previous_[i].x - body[i].x) > 1) dx = body[i].x == 0 ? board_.w : -board_.w;
            if (std::abs(previous_[i].y - body[i].y) > 1) dy = body[i].y == 0 ? board_.h : -board_.h;
        }
        auto segment = [&](int x, int y) {
            int size = cell_;
            c_.fill({ x - cell_ / 3, y + cell_ / 4, 2 * cell_ / 3, cell_ / 5 }, Ink, 115);
            if (i == 0) {
                c_.glow(x, y, cell_ * 2, game.hasShield() ? Aqua : Lime, 80);
                int rot = angle(game.direction());
                if (std::fmod(time, 1.55) < .65) {
                    for (int j = 0; j < 5; ++j) {
                        int along = cell_ / 2 + j * 2;
                        int across = j > 2 ? 2 : 0;
                        for (int sign : { -1, 1 }) {
                            int tx = rot % 180 == 0 ? (rot == 0 ? 1 : -1) * along : sign * across;
                            int ty =
                                rot % 180 == 0 ? sign * across + cell_ / 6 : (rot == 90 ? 1 : -1) * along;
                            if (rot % 180 != 0) tx += (rot == 90 ? -1 : 1) * cell_ / 6;
                            c_.fill({ x + tx - 1, y + ty - 1, 3, 3 }, 0xff6573);
                        }
                    }
                }
                // A short scarf streams behind the head.
                for (int j = 0; j < 8; ++j) {
                    const int back = cell_ / 3 + 2 * j;
                    int side = -cell_ / 6 - j + int(2 * std::sin(time * 9 - j * .45));
                    int tx = rot % 180 == 0 ? (rot == 0 ? -back : back) : (rot == 90 ? -side : side);
                    int ty = rot % 180 == 0 ? side : (rot == 90 ? -back : back);
                    c_.fill({ x + tx - 3, y + ty - 3, 7, 7 }, 0x841438);
                    c_.fill({ x + tx - 3, y + ty - 3, 6, 4 }, 0xff3945);
                }
                icon(Sprite::Head, x, y, cell_ + 6, rot == 180 ? 0 : rot, rot == 180);
                if (game.hasShield()) {
                    for (int k = 0; k < 3; ++k) {
                        double a = time * 2.5 + k * 2.094;
                        c_.sparkle(
                            x + int(.7 * cell_ * std::cos(a)), y + int(.7 * cell_ * std::sin(a)), 4, Aqua);
                    }
                }
            } else {
                auto next = position(i - 1);
                int nx = shortDelta(p.x, next.x, board_.w), ny = shortDelta(p.y, next.y, board_.h);
                int rot = std::abs(nx) > std::abs(ny) ? (nx > 0 ? 0 : 180) : (ny > 0 ? 90 : 270);
                // An inner band bridges corners even on the half-beat.
                int band = std::max(2, cell_ * 3 / 5);
                if (std::abs(nx) + std::abs(ny) <= cell_ + 2) {
                    for (int step = 0; step <= 4; ++step) {
                        int bx = x + step * nx / 4 - band / 2, by = y + step * ny / 4 - band / 2;
                        c_.fill({ bx, by, band, band }, i == 1 && step < 3 ? 0xcd1c3b : 0x8ac527);
                    }
                }
                icon(n == body.size() ? Sprite::Tail : Sprite::Body, x, y, size, rot);
            }
        };
        segment(p.x, p.y);
        if (dx) segment(p.x + dx, p.y);
        if (dy) segment(p.x, p.y + dy);
    }
}

void World::draw(const Game& game, double time, double motion)
{
    if (!terrain_) ground(game);
    int shake = time - impact_ < .24 ? int(4 * std::sin(95 * time)) : 0;
    int w = game.width() * cell_, h = game.height() * cell_;
    board_ = { Arena.x + (Arena.w - w) / 2 + shake, Arena.y + (Arena.h - h) / 2, w, h };
    c_.panel(inset(board_, -10), Ink, game.wrapWorld() ? Aqua : 0x60868c);
    for (int x : { board_.x - 4, board_.x + w + 4 })
        for (int y : { board_.y - 4, board_.y + h + 4 })
            c_.box({ x - 5, y - 5, 10, 10 }, game.wrapWorld() ? Aqua : Gold, 2);
    c_.clip(&board_);
    c_.blit(terrain_.get(), board_);
    for (int y = 0; y < game.height(); ++y) {
        for (int x = 0; x < game.width(); ++x) {
            Tile tile = game.tileAt({ x, y });
            if (tile == Tile::Empty) continue;
            auto [cx, cy] = center({ x, y });
            int variant = (x * 137 + y * 37) % 5;
            c_.fill({ cx - cell_ / 2 + 3, cy + cell_ / 5, std::max(1, cell_ - 5), cell_ / 3 }, Ink, 115);
            if (tile == Tile::Ore) c_.glow(cx, cy, cell_ * 2, Aqua, 95);
            icon(blockIcon(tile), cx, cy - 1, cell_, 0, variant % 2);
            if (tile == Tile::Ore)
                c_.sparkle(cx + 6, cy - cell_ / 3, int(6 * std::sin(time * 3 + variant)), 0xdaffff);
        }
    }
    for (int k = 0; k < 23; ++k) {
        double f = time * .7 + k * 9.1;
        int x = board_.x + ((k * 373) % w) + int(std::sin(f) * 14);
        int y = board_.y + ((k * 197) % h) + int(std::cos(f) * 17);
        if (game.valley() % 3 == 2) y = board_.y + (k * 197 + int(29 * time)) % h;
        if (game.valley() % 3 == 0) y = board_.y + h - (k * 197 + int(42 * time)) % h;
        int a = int(97 + 95 * std::sin(k + time * 2.3));
        c_.glow(x, y, 10, game.valley() % 3 == 2 ? Aqua : Gold, a / 2);
        c_.fill({ x, y, 3, 3 }, game.valley() % 3 == 0 ? 0xff943e : Ivory, a);
    }
    auto [fx, fy] = center(game.food());
    Color hue = game.foodKind() == FoodKind::Regular ? 0xff5841
        : game.foodKind() == FoodKind::Golden        ? Gold
                                                     : 0xe452fe;
    c_.glow(fx, fy, cell_ * 2, hue, int(170 + 40 * std::sin(time * 4)));
    c_.fill({ fx - cell_ / 3, fy + cell_ / 3, 2 * cell_ / 3, 4 }, Ink, 140);
    icon(fruitIcon(game.foodKind()), fx, fy - 2 + int(2 * std::sin(4 * time)), cell_);
    c_.sparkle(fx - cell_ / 2, fy - 9, int(5 + 3 * std::sin(time * 5)), Ivory);
    c_.sparkle(fx + cell_ / 2, fy + 7, int(4 + 3 * std::cos(time * 5)), Gold);

    auto target = game.pointAhead();
    auto aim = center(target);
    Color reticle = game.tileAt(target) == Tile::Empty ? 0xdafa90 : Coral;
    for (int dx : { -1, 1 }) {
        for (int dy : { -1, 1 }) {
            int x = aim.x + dx * (cell_ / 2 - 3), y = aim.y + dy * (cell_ / 2 - 3);
            c_.fill({ x - (dx > 0 ? 6 : 0), y, 8, 2 }, reticle, 180);
            c_.fill({ x, y - (dy > 0 ? 6 : 0), 2, 8 }, reticle, 180);
        }
    }
    drawSnake(game, time, motion);
    std::erase_if(effects_, [&](const Burst& b) { return time - b.time > .7; });
    for (const auto& b : effects_) {
        auto [x, y] = center(b.at);
        double t = time - b.time;
        for (int i = 0; i < 13; ++i) {
            double a = i * 2.4, speed = 55 + 15 * (i % 5);
            int px = x + int(std::cos(a) * speed * t);
            int py = y + int((std::sin(a) * speed - 55) * t + 120 * t * t);
            c_.fill({ px, py, 3 + i % 4, 3 + i % 4 }, i % 3 == 0 ? Ivory : b.color, int(255 * (1 - t / .71)));
        }
        const auto margin = std::min(w / 2, 35);
        c_.text(b.label, std::clamp(x, board_.x + margin, board_.x + w - margin),
            y - board_.y > 80 ? y - 24 - int(t * 54) : y + 24 + int(t * 54), 32, b.color, Align::Center, 140,
            3);
    }
    c_.clip(nullptr);
}

} // namespace snakecraft
