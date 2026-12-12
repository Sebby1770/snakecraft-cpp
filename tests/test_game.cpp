#include "Game.hpp"
#include "SaveManager.hpp"
#include "ScoreStore.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>

namespace {

void require(bool condition, const std::string& message)
{
    if (!condition) {
        std::cerr << "test failed: " << message << '\n';
        std::exit(1);
    }
}

std::filesystem::path testPath()
{
    return std::filesystem::temp_directory_path()
        / ("snakecraft-test-" + std::to_string(std::random_device{}()));
}

snakecraft::Point inFrontOf(const snakecraft::Game& game)
{
    const snakecraft::Point head = game.snakeHead();

    switch (game.direction()) {
    case snakecraft::Direction::Up:
        return { head.x, head.y - 1 };
    case snakecraft::Direction::Down:
        return { head.x, head.y + 1 };
    case snakecraft::Direction::Left:
        return { head.x - 1, head.y };
    case snakecraft::Direction::Right:
        return { head.x + 1, head.y };
    }

    return head;
}

void clearsPath(snakecraft::Game& game, int steps)
{
    auto point = game.snakeHead();
    for (int i = 0; i < steps; ++i) {
        ++point.x;
        game.setTile(point, snakecraft::Tile::Empty);
    }
}

void bite(snakecraft::Game& game)
{
    game.setFood(game.pointAhead());
    require(game.tick(), "bite advances the snake");
}

void hitBlock(snakecraft::Game& game)
{
    game.setFood({ 1, 1 });
    game.setTile(game.pointAhead(), snakecraft::Tile::Stone);
    require(!game.tick(), "terrain blocks movement");
}

void testOpening()
{
    using namespace snakecraft;
    for (unsigned int seed = 0; seed < 32; ++seed) {
        Game game(24, 12, seed);
        int ore = 0;
        for (int y = 0; y < game.height(); ++y) {
            for (int x = 0; x < game.width(); ++x) {
                ore += game.tileAt({ x, y }) == Tile::Ore;
            }
        }
        require(ore >= 2, "every seed offers ore to craft shields");
        require(game.snakeLength() == 5, "five starting segments");
        for (int step = 0; step < 4; ++step) {
            require(game.tick(), "opening lane is safe");
        }
        require(game.score() == 10 && game.questProgress() == 1, "opening bite is guaranteed");
    }
}

void testShieldAndAim()
{
    using namespace snakecraft;
    Game game(32, 18, 107);
    game.handle(Action::CraftShield);
    require(!game.hasShield() && !game.canUndo(), "crafting requires ore");
    bite(game);
    game.handle(Action::MoveUp);
    const Point target { game.snakeHead().x, game.snakeHead().y - 1 };
    require(game.pointAhead() == target, "aim follows a pending turn");
    game.setFood({ 1, 1 });
    game.setTile(target, Tile::Dirt);
    require(game.mineAhead() && game.buildAhead(), "mine and build follow the turn");
    require(game.tileAt(target) == Tile::Dirt, "built onto the intended cell");
    for (int i = 0; i < 2; ++i) {
        game.setTile(target, Tile::Ore);
        require(game.mineAhead(), "collect ore");
    }
    game.handle(Action::Pause);
    game.handle(Action::CraftShield);
    require(!game.hasShield(), "paused crafting has no effect");
    game.handle(Action::Pause);
    game.handle(Action::CraftShield);
    game.handle(Action::CraftShield);
    require(game.hasShield() && game.inventory().ore == 1, "shield costs one ore and cannot stack");
    require(game.undo() && !game.hasShield() && game.inventory().ore == 2, "undo refunds crafting");
    game.handle(Action::CraftShield);
    hitBlock(game);
    require(!game.hasShield() && game.lives() == 3 && game.combo() == 1, "shield protects lives and combo");
    require(game.undo() && game.hasShield(), "undo restores a broken shield");
    hitBlock(game);
    hitBlock(game);
    require(game.lives() == 2 && game.combo() == 0, "second hit costs a heart");
}

void testQuests()
{
    using namespace snakecraft;
    Game game(32, 18, 500);
    hitBlock(game);
    game.setFoodKind(FoodKind::Poison);
    bite(game);
    require(game.questProgress() == 0, "poison never advances an apple quest");
    bite(game);
    bite(game);
    bite(game);
    const auto nextFood = game.food();
    require(game.lives() == 3 && game.score() == 86, "quest restores a heart and grants 50 points");
    require(game.questsCompleted() == 1 && game.questProgress() == 0 && game.questTarget() == 5,
        "a new quest starts from zero");
    require(game.undo() && game.questProgress() == 2 && game.lives() == 2 && game.score() == 22,
        "undo rolls back the quest and its reward");
    require(game.tick() && game.food() == nextFood, "replaying a bite repeats the RNG draw");
    game.setFood({ 1, 1 });
    for (int i = 0; i < 5; ++i) {
        game.setTile(game.pointAhead(), Tile::Stone);
        require(game.mineAhead(), "stone counts toward mining quest");
    }
    require(game.lives() == 3 && game.score() == 151 && game.questsCompleted() == 2, "max three hearts");
    game.setWrapWorld(true);
    for (int x = 0; x < game.width(); ++x) {
        game.setTile({ x, game.snakeHead().y }, Tile::Empty);
    }
    bite(game);
    require(game.questProgress() == 1, "a bite counts as a movement step");
    game.setFood({ 1, 1 });
    for (int i = 1; i < 40; ++i) {
        require(game.tick(), "cross an open, wrapping lane");
    }
    require(game.questsCompleted() == 3 && game.questTitle() == "Eat 5 apples", "quest cycle advances");
    require(game.valley() == 2 && game.valleyName() == "Frost Hollow", "third quest opens next valley");
    for (Point segment : game.snake()) {
        require(game.tileAt(segment) == Tile::Empty, "new valley does not obstruct the snake");
    }
    require(game.tileAt(game.food()) == Tile::Empty, "valley does not bury the apple");
    const auto newValley = game.render();
    require(game.undo() && game.valley() == 1, "rewinding restores the first valley");
    require(game.tick() && game.render() == newValley, "replaying generates identical terrain");
    require(!game.mineAhead(), "empty tile cannot be mined");
    for (int i = 0; i < 24; ++i) {
        require(game.undo(), "failed mining leaves the full rewind history available");
    }
    require(!game.canUndo(), "rewind history is bounded");
}

void testSaveAndPoison()
{
    using namespace snakecraft;
    const auto path = testPath();
    SaveManager saves(path);
    Game game(32, 18, 311);
    for (int i = 0; i < 4; ++i) {
        bite(game);
    }
    hitBlock(game);
    bite(game);
    bite(game);
    require(game.foodKind() == FoodKind::Poison, "seventh apple is poison");
    game.setFood(game.pointAhead());
    require(game.mineAhead() && game.foodKind() == FoodKind::Regular, "mining skips poison");
    require(game.combo() == 2 && game.foodsEaten() == 6 && game.minedBlocks() == 0,
        "purging poison preserves combo and counters");
    const auto afterPurge = game.food();
    require(game.undo() && game.foodKind() == FoodKind::Poison, "undo restores poison");
    require(game.mineAhead() && game.food() == afterPurge, "purge replay is deterministic");

    bite(game);
    game.setFood({ 1, 1 });
    game.setTile(game.pointAhead(), Tile::Ore);
    require(game.mineAhead(), "mine an ore block");
    game.handle(Action::CraftShield);
    game.handle(Action::ToggleWrap);
    game.handle(Action::MoveUp);
    game.setFood(game.pointAhead());
    require(saves.save(game), "write active run");
    auto loaded = saves.load();
    require(loaded && loaded->lives() == 2 && loaded->hasShield() && loaded->wrapWorld(),
        "save retains health, shield and wrap");
    require(loaded->combo() == 3 && loaded->bestCombo() == 4 && loaded->foodsEaten() == 7,
        "save retains streaks and bite count");
    require(loaded->questsCompleted() == 1 && loaded->questProgress() == 1, "save retains quest progress");
    require(loaded->pendingDirection() == Direction::Up && loaded->snake() == game.snake(), "pending turn restored");
    require(loaded->tick() && game.tick() && loaded->food() == game.food(), "saved RNG resumes exactly");
    require(loaded->foodKind() == FoodKind::Golden, "purged poison counts toward the next golden apple");
    require(saves.save(*loaded), "replace earlier save");
    hitBlock(*loaded);
    hitBlock(*loaded);
    hitBlock(*loaded);
    require(loaded->isGameOver() && !saves.save(*loaded), "dead run cannot overwrite a save");
    require(loaded->undo() && loaded->lives() == 1 && !loaded->isGameOver(), "undo revives after death");
    loaded = saves.load();
    require(loaded && loaded->foodKind() == FoodKind::Golden, "saved food kind survives");

    std::string board = "SNAKECRAFT1\n24 12 19\n42 2 1 25\nR U d\n1 0 0 0 0\n2 3\n";
    for (int row = 0; row < 12; ++row) {
        board += std::string(24, '.') + '\n';
    }
    std::ofstream(path) << board << "12,6;11,6;10,6;\n";
    loaded = saves.load();
    require(loaded && loaded->score() == 42 && loaded->lives() == 3 && !loaded->hasShield(),
        "legacy save receives sensible defaults");
    for (const auto& broken : { std::string("SNAKECRAFT2\n2147483647 1000 1\n"), board,
             board + "2,3;1,3;0,3;", board + "12,6;12,6;10,6;", board + "12,6;11,6;bad,6;" }) {
        std::ofstream(path) << broken;
        require(!saves.load(), "invalid saves must fail gracefully");
    }
    std::filesystem::remove(path);
}

} // namespace

int main()
{
    testOpening();
    testShieldAndAim();
    testQuests();
    testSaveAndPoison();

    {
        snakecraft::Game game(30, 16, 42);
        game.setFood({ 1, 1 });

        const snakecraft::Point front = inFrontOf(game);
        game.setTile(front, snakecraft::Tile::Dirt);

        require(game.mineAhead(), "mining a dirt block should succeed");
        require(game.tileAt(front) == snakecraft::Tile::Empty, "mined tile should become empty");
        require(game.inventory().dirt == 1, "dirt should be added to inventory");
        require(game.minedBlocks() == 1, "mined block counter should increment");

        require(game.buildAhead(), "building with mined dirt should succeed");
        require(game.tileAt(front) == snakecraft::Tile::Dirt, "built tile should contain dirt");
        require(game.inventory().dirt == 0, "built dirt should be spent");
        require(game.builtBlocks() == 1, "built block counter should increment");

        game.tick();
        require(game.lives() == 2, "first collision should spend a life");
        require(!game.isGameOver(), "the run continues until lives are gone");
    }

    {
        snakecraft::Game game(30, 16, 7);
        clearsPath(game, 3);

        const auto lengthBefore = game.snakeLength();
        const auto front = inFrontOf(game);
        game.setFood(front);

        require(game.tick(), "moving into food should advance the game");
        require(game.score() == 10, "food should add score");
        require(game.snakeLength() == lengthBefore + 1, "food should grow the snake");
    }

    {
        snakecraft::Game game(30, 16, 99);
        game.handle(snakecraft::Action::MoveLeft);
        game.tick();
        require(game.direction() == snakecraft::Direction::Right, "direct reversal should be ignored");

        game.handle(snakecraft::Action::Pause);
        require(game.isPaused(), "pause action should pause the game");
        const auto headBefore = game.snakeHead();
        game.tick();
        require(game.snakeHead() == headBefore, "paused game should not move");
    }

    {
        snakecraft::Game game(30, 16, 55);
        const snakecraft::Point front = inFrontOf(game);
        game.setTile(front, snakecraft::Tile::Ore);

        require(game.mineAhead(), "mining ore should succeed");
        require(game.inventory().ore == 1, "ore should be added to inventory");
        require(game.score() == 8, "ore should award eight points");

        game.restoreState(
            game.score(),
            game.minedBlocks(),
            game.builtBlocks(),
            game.ticks(),
            game.inventory(),
            game.direction(),
            game.pendingDirection(),
            snakecraft::Tile::Ore);
        require(!game.buildAhead(), "ore should not be placeable");
    }

    {
        snakecraft::Game game(30, 16, 12);
        require(game.biomeAt({ 2, 4 }) == snakecraft::Biome::Forest, "left side should be forest");
        require(game.biomeAt({ 15, 4 }) == snakecraft::Biome::Cave, "middle should be cave");
        require(game.biomeAt({ 25, 4 }) == snakecraft::Biome::Desert, "right side should be desert");
    }

    {
        const auto savePath = testPath();

        snakecraft::Game original(24, 14, 88);
        original.handle(snakecraft::Action::MoveUp);
        clearsPath(original, 4);

        snakecraft::SaveManager saves(savePath);
        require(saves.save(original), "save should succeed");

        const auto loaded = saves.load();
        require(loaded.has_value(), "load should succeed");
        require(loaded->score() == original.score(), "loaded score should match");
        require(loaded->snakeLength() == original.snakeLength(), "loaded snake length should match");
        require(loaded->tileAt(inFrontOf(original)) == original.tileAt(inFrontOf(original)), "loaded world should match");

        std::filesystem::remove(savePath);
    }

    {
        const auto scorePath = testPath();

        snakecraft::ScoreStore scores(scorePath.string());
        require(scores.tryAdd(42, 6, 2, 1), "first score should be recorded");
        require(scores.bestScore() == 42, "best score should update");
        require(!scores.tryAdd(30, 5, 1, 0), "lower score should not become best");
        require(scores.bestScore() == 42, "best score should remain highest");

        std::filesystem::remove(scorePath);
    }

    {
        snakecraft::Game game(30, 16, 3);
        game.setWrapWorld(true);
        game.setSnake({ { 29, 8 }, { 28, 8 }, { 27, 8 } });
        game.handle(snakecraft::Action::MoveRight);
        for (int x = 0; x < 30; ++x) {
            game.setTile({ x, 8 }, snakecraft::Tile::Empty);
        }
        game.setFood({ 1, 1 });
        require(game.tick(), "wrap move should stay alive");
        require(game.snakeHead().x == 0, "head should wrap to the left edge");
        require(!game.isGameOver(), "wrap should not count as an edge death");
    }

    {
        snakecraft::Game game(30, 16, 11);
        clearsPath(game, 6);
        auto front = inFrontOf(game);
        game.setFood(front);
        game.setFoodKind(snakecraft::FoodKind::Regular);
        require(game.tick(), "first food tick");
        require(game.combo() == 1, "first bite starts combo");
        require(game.score() == 10, "first regular food is 10");

        front = inFrontOf(game);
        game.setTile(front, snakecraft::Tile::Empty);
        game.setFood(front);
        game.setFoodKind(snakecraft::FoodKind::Golden);
        require(game.tick(), "golden food tick");
        require(game.combo() == 2, "combo should increment");
        require(game.score() == 37, "golden plus combo bonus should score 25+2");
    }

    {
        snakecraft::Game game(30, 16, 19);
        clearsPath(game, 4);
        const auto before = game.snakeHead();
        require(game.tick(), "first step should move");
        require(game.snakeHead() != before, "head should advance");
        require(game.undo(), "undo should rewind the step");
        require(game.snakeHead() == before, "undo should restore the previous head");
    }

    {
        snakecraft::Game game(30, 16, 21);
        clearsPath(game, 4);
        const auto length = game.snakeLength();
        const auto front = inFrontOf(game);
        game.setFood(front);
        game.setFoodKind(snakecraft::FoodKind::Poison);
        require(game.tick(), "poison tick should not end the run");
        require(game.combo() == 0, "poison should break combo");
        require(game.snakeLength() <= length, "poison should not grow the snake");
    }

    {
        snakecraft::Game game(30, 16, 23);
        require(game.lives() == 3, "new games start with three lives");
        game.setWrapWorld(false);
        game.setSnake({ { 0, 8 }, { 1, 8 }, { 2, 8 } });
        game.handle(snakecraft::Action::MoveLeft);
        game.tick();
        require(game.lives() == 2, "edge hit spends a life");
        require(!game.isGameOver(), "two lives remain");
    }

    std::cout << "all core mechanics passed\n";
    return 0;
}
