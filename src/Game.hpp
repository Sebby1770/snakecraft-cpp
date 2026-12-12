#pragma once

#include <cstddef>
#include <deque>
#include <random>
#include <string>
#include <vector>

namespace snakecraft {

struct Point {
    int x = 0;
    int y = 0;

    friend bool operator==(const Point& lhs, const Point& rhs) = default;
};

enum class Tile {
    Empty,
    Dirt,
    Stone,
    Wood,
    Sand,
    Ore
};

enum class Biome {
    Forest,
    Cave,
    Desert
};

enum class Direction {
    Up,
    Down,
    Left,
    Right
};

enum class FoodKind {
    Regular,
    Golden,
    Poison
};

enum class Action {
    None,
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Mine,
    Build,
    CraftShield,
    CycleBlock,
    Pause,
    Restart,
    SaveGame,
    LoadGame,
    ToggleWrap,
    Undo,
    Quit
};

struct Inventory {
    int dirt = 0;
    int stone = 0;
    int wood = 0;
    int sand = 0;
    int ore = 0;

    [[nodiscard]] int count(Tile tile) const;
    void add(Tile tile);
    [[nodiscard]] bool spend(Tile tile);
};

class Game {
public:
    Game(int width = 42, int height = 22, unsigned int seed = std::random_device{}());

    void reset();
    void handle(Action action);
    bool tick();

    [[nodiscard]] std::string render() const;
    [[nodiscard]] bool isGameOver() const;
    [[nodiscard]] bool isQuitRequested() const;
    [[nodiscard]] bool isPaused() const;
    [[nodiscard]] int score() const;
    [[nodiscard]] int minedBlocks() const;
    [[nodiscard]] int builtBlocks() const;
    [[nodiscard]] int width() const;
    [[nodiscard]] int height() const;
    [[nodiscard]] std::size_t snakeLength() const;
    [[nodiscard]] Point snakeHead() const;
    [[nodiscard]] Point food() const;
    [[nodiscard]] FoodKind foodKind() const;
    [[nodiscard]] bool wrapWorld() const;
    [[nodiscard]] int combo() const;
    [[nodiscard]] int bestCombo() const;
    [[nodiscard]] int foodsEaten() const;
    [[nodiscard]] int lives() const;
    [[nodiscard]] bool hasShield() const;
    [[nodiscard]] std::string questTitle() const;
    [[nodiscard]] int questProgress() const;
    [[nodiscard]] int questTarget() const;
    [[nodiscard]] int questsCompleted() const;
    [[nodiscard]] int valley() const { return questsCompleted_ / 3 + 1; }
    [[nodiscard]] std::string valleyName() const;
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] Point pointAhead() const;
    [[nodiscard]] Direction direction() const;
    [[nodiscard]] Direction pendingDirection() const;
    [[nodiscard]] Tile selectedBlock() const;
    [[nodiscard]] const Inventory& inventory() const;
    [[nodiscard]] const std::deque<Point>& snake() const;
    [[nodiscard]] const std::string& message() const;
    [[nodiscard]] int ticks() const;
    [[nodiscard]] unsigned int seed() const;
    [[nodiscard]] Tile tileAt(Point point) const;
    [[nodiscard]] Biome biomeAt(Point point) const;
    [[nodiscard]] bool containsSnake(Point point) const;

    bool mineAhead();
    bool buildAhead();

    void setTile(Point point, Tile tile);
    void setFood(Point point);
    void setFoodKind(FoodKind kind);
    void setWrapWorld(bool enabled);
    bool undo();
    void setSnake(const std::deque<Point>& snake);
    void syncBiomesFromColumns();
    void restoreState(
        int score,
        int minedBlocks,
        int builtBlocks,
        int ticks,
        Inventory inventory,
        Direction direction,
        Direction pendingDirection,
        Tile selectedBlock);

private:
    friend class SaveManager;

    enum class QuestEvent { Eat, Mine, Move };
    struct Quest {
        QuestEvent goal;
        int target;
        const char* title;
    };
    [[nodiscard]] const Quest& currentQuest() const;
    void advanceQuest(QuestEvent event);
    void craftShield();

    [[nodiscard]] bool inside(Point point) const;
    [[nodiscard]] bool isBlocked(Point point) const;
    [[nodiscard]] bool isOpposite(Direction next) const;
    [[nodiscard]] Point advance(Point point, Direction direction) const;
    [[nodiscard]] int index(Point point) const;

    void generateWorld();
    void carveSafeArea(Point center);
    void spawnFood();
    void spawnSnake();
    bool loseLife(const std::string& reason);
    void cycleSelectedBlock();
    void pushUndo();
    [[nodiscard]] int foodScore() const;
    void setMessage(std::string message);
    [[nodiscard]] Biome biomeForColumn(int x) const;
    [[nodiscard]] Tile rollTerrainTile(Biome biome, int roll) const;

    [[nodiscard]] char tileGlyph(Tile tile) const;
    [[nodiscard]] std::string tileName(Tile tile) const;
    [[nodiscard]] std::string biomeName(Biome biome) const;
    [[nodiscard]] std::string directionName() const;

    int width_;
    int height_;
    std::vector<Tile> world_;
    std::vector<Biome> biomes_;
    std::deque<Point> snake_;
    Direction direction_ = Direction::Right;
    Direction pendingDirection_ = Direction::Right;
    Point food_;
    FoodKind foodKind_ = FoodKind::Regular;
    bool wrapWorld_ = false;
    int combo_ = 0;
    int bestCombo_ = 0;
    int foodsEaten_ = 0;
    int poisonsCleared_ = 0;
    int questsCompleted_ = 0;
    int questProgress_ = 0;
    int lives_ = 3;
    bool shield_ = false;
    struct UndoFrame {
        std::mt19937 rng;
        std::vector<Tile> world;
        std::deque<Point> snake;
        Point food;
        FoodKind foodKind = FoodKind::Regular;
        Direction direction = Direction::Right;
        Direction pendingDirection = Direction::Right;
        Inventory inventory;
        Tile selectedBlock = Tile::Dirt;
        int score = 0;
        int minedBlocks = 0;
        int builtBlocks = 0;
        int ticks = 0;
        int combo = 0;
        int bestCombo = 0;
        int foodsEaten = 0;
        int poisonsCleared = 0;
        int questsCompleted = 0;
        int questProgress = 0;
        int lives = 3;
        bool shield = false;
        bool wrapWorld = false;
        bool gameOver = false;
    };
    std::deque<UndoFrame> undoStack_;
    std::mt19937 rng_;
    unsigned int seed_;
    Inventory inventory_;
    Tile selectedBlock_ = Tile::Dirt;
    int score_ = 0;
    int minedBlocks_ = 0;
    int builtBlocks_ = 0;
    int ticks_ = 0;
    bool paused_ = false;
    bool gameOver_ = false;
    bool quitRequested_ = false;
    std::string message_;
};

} // namespace snakecraft
