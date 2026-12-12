#pragma once

#include "Game.hpp"
#include "Graphics.hpp"
#include <array>
#include <vector>

namespace snakecraft {

enum class Sprite {
    Dirt,
    Stone,
    Wood,
    Sand,
    Ore,
    Apple,
    Golden,
    Poison,
    Head,
    Body,
    Tail,
    Heart,
    Trophy,
    Shield,
    Star,
    Scroll,
    Gear,
    Note,
    Pause,
    Count
};

Sprite blockIcon(Tile tile);
Sprite fruitIcon(FoodKind food);

class World {
public:
    explicit World(Canvas& canvas);
    void icon(Sprite sprite, int x, int y, int size, double angle = 0, bool mirror = false);
    void draw(const Game& game, double time, double motion);
    void burst(Point p, Color color, double time, const std::string& label = "");
    void reset();
    void moved(const std::deque<Point>& from) { previous_ = from; }
    void shake(double now) { impact_ = now; }

private:
    void ground(const Game& game);
    void drawSnake(const Game& game, double time, double motion);
    SDL_Point center(Point p) const;

    Canvas& c_;
    Texture terrain_;
    int cell_ = 36;
    SDL_Rect board_ { };
    std::array<Texture, static_cast<int>(Sprite::Count)> sprites_;
    struct Burst {
        Point at;
        Color color;
        double time;
        std::string label;
    };
    std::vector<Burst> effects_;
    std::deque<Point> previous_;
    double impact_ = -1;
};

} // namespace snakecraft
