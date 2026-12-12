#include "SaveManager.hpp"

#include <cstdlib>
#include <deque>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace snakecraft {
namespace {

constexpr std::string_view kMagic = "SNAKECRAFT2";
constexpr std::string_view kLegacyMagic = "SNAKECRAFT1";

// These token tables follow the Tile and Direction enum order in Game.hpp.
constexpr std::string_view kTiles = ".dswao";
constexpr std::string_view kDirections = "UDLR";

bool supportedBoard(int width, int height)
{
    return width >= 24 && width <= 256 && height >= 12 && height <= 128;
}

bool validCount(int value)
{
    // Leave room for subsequent scoring and the food + poison cycle.
    return value >= 0 && value <= 1'000'000'000;
}

bool readRandomState(std::istream& in, std::mt19937& engine)
{
    // Local saves use the native library's engine format. libc++ writes just
    // the 624 words, while libstdc++ appends a cursor. Some readers accept
    // arbitrary 64-bit values for both, so check their bounds first.
    std::string line;
    if (!std::getline(in >> std::ws, line)) {
        return false;
    }
    std::istringstream words(line);
    bool nonzero = false;
    for (std::size_t i = 0; i < std::mt19937::state_size; ++i) {
        long long value;
        if (!(words >> value) || value < 0 || value > static_cast<long long>(std::mt19937::max())) {
            return false;
        }
        // The recurrence discards the low bits of its oldest word.
        nonzero |= (i == 0 ? value >> std::mt19937::mask_bits : value) != 0;
    }
    if (!nonzero) {
        return false;
    }
    if (!(words >> std::ws).eof()) {
        int cursor;
        if (!(words >> cursor) || cursor < 0 || cursor > static_cast<int>(std::mt19937::state_size)) {
            return false;
        }
    }
    std::istringstream native(line);
    return (native >> engine) && (native >> std::ws).eof();
}

bool readSnake(std::istream& in, Game& game)
{
    std::string line;
    if (!(in >> line)) {
        return false;
    }

    std::istringstream segments(line);
    std::deque<Point> snake;
    std::vector<bool> occupied(static_cast<std::size_t>(game.width() * game.height()));
    while (segments.peek() != std::char_traits<char>::eof()) {
        Point p;
        char comma, delimiter;
        if (!(segments >> p.x >> comma >> p.y >> delimiter) || comma != ',' || delimiter != ';'
            || game.tileAt(p) != Tile::Empty || p == game.food()) {
            return false;
        }

        // tileAt also considers cells outside the board solid.
        const auto index = static_cast<std::size_t>(p.y * game.width() + p.x);
        if (occupied[index]) {
            return false;
        }
        occupied[index] = true;
        if (!snake.empty()) {
            // The body may still straddle an edge after wrap is toggled off.
            const int dx = std::abs(p.x - snake.back().x);
            const int dy = std::abs(p.y - snake.back().y);
            if (!(dy == 0 && (dx == 1 || dx == game.width() - 1))
                && !(dx == 0 && (dy == 1 || dy == game.height() - 1))) {
                return false;
            }
        }
        snake.push_back(p);
    }
    if (snake.size() < 3) {
        return false;
    }
    game.setSnake(snake);
    return true;
}

bool replaceSave(const std::filesystem::path& path, const std::string& data)
{
    // Close before renaming so a failed flush cannot destroy a working save.
    auto temporary = path;
    temporary += ".tmp." + std::to_string(std::random_device{}());
    std::ofstream out(temporary, std::ios::binary);
    if (!out) {
        return false;
    }
    out << data;
    out.close();
    std::error_code error;
    if (out) {
        std::filesystem::rename(temporary, path, error);
        if (!error) {
            return true;
        }
    }
    std::filesystem::remove(temporary, error);
    return false;
}

} // namespace

SaveManager::SaveManager(std::filesystem::path path)
    : path_(std::move(path))
{
}

bool SaveManager::save(const Game& game) const
{
    if (game.isGameOver() || !supportedBoard(game.width(), game.height())) {
        return false;
    }

    std::ostringstream out;
    out << kMagic << '\n'
        << game.width() << ' ' << game.height() << ' ' << game.seed() << '\n'
        << game.score() << ' ' << game.minedBlocks() << ' ' << game.builtBlocks() << ' ' << game.ticks() << '\n'
        << kDirections[static_cast<unsigned>(game.direction())] << ' '
        << kDirections[static_cast<unsigned>(game.pendingDirection())] << ' '
        << kTiles[static_cast<unsigned>(game.selectedBlock())] << '\n'
        << game.inventory().dirt << ' ' << game.inventory().stone << ' ' << game.inventory().wood << ' '
        << game.inventory().sand << ' ' << game.inventory().ore << '\n'
        << game.food().x << ' ' << game.food().y << '\n';

    for (int y = 0; y < game.height(); ++y) {
        for (int x = 0; x < game.width(); ++x) {
            out << kTiles[static_cast<unsigned>(game.tileAt({ x, y }))];
        }
        out << '\n';
    }

    for (const auto& segment : game.snake()) {
        out << segment.x << ',' << segment.y << ';';
    }
    out << '\n' << static_cast<int>(game.foodKind()) << ' ' << game.wrapWorld() << ' '
        << game.lives() << ' ' << game.combo() << ' ' << game.bestCombo() << ' '
        << game.foodsEaten() << ' ' << game.poisonsCleared_ << ' ' << game.hasShield() << ' '
        << game.questsCompleted() << ' ' << game.questProgress() << '\n'
        << game.rng_ << "\nEND\n";

    return out && replaceSave(path_, out.str());
}

std::optional<Game> SaveManager::load() const
{
    // Bound input before parsing any strings or allocating a world.
    std::error_code error;
    if (std::filesystem::file_size(path_, error) > 512 * 1024 || error) {
        return std::nullopt;
    }
    std::ifstream file(path_);
    std::string magic;
    int width, height;
    long long seed;
    if (!(file >> magic >> width >> height >> seed)
        || (magic != kMagic && magic != kLegacyMagic)
        || !supportedBoard(width, height)
        || seed < 0 || seed > std::numeric_limits<unsigned int>::max()) {
        return std::nullopt;
    }

    Game game(width, height, static_cast<unsigned int>(seed));
    char direction, pending, selected;
    auto& items = game.inventory_;
    if (!(file >> game.score_ >> game.minedBlocks_ >> game.builtBlocks_ >> game.ticks_
            >> direction >> pending >> selected
            >> items.dirt >> items.stone >> items.wood >> items.sand >> items.ore
            >> game.food_.x >> game.food_.y)
        || !validCount(game.score_) || !validCount(game.minedBlocks_)
        || !validCount(game.builtBlocks_) || !validCount(game.ticks_)
        || !validCount(items.dirt) || !validCount(items.stone) || !validCount(items.wood)
        || !validCount(items.sand) || !validCount(items.ore)
        || kDirections.find(direction) == std::string_view::npos
        || kDirections.find(pending) == std::string_view::npos
        || kTiles.find(selected) == std::string_view::npos || selected == '.' || selected == 'o') {
        return std::nullopt;
    }

    game.direction_ = static_cast<Direction>(kDirections.find(direction));
    game.pendingDirection_ = static_cast<Direction>(kDirections.find(pending));
    game.selectedBlock_ = static_cast<Tile>(kTiles.find(selected));
    if (game.isOpposite(game.pendingDirection_)) {
        return std::nullopt;
    }
    for (int y = 0; y < height; ++y) {
        std::string row;
        if (!(file >> row) || row.size() != static_cast<std::size_t>(width)) {
            return std::nullopt;
        }
        for (int x = 0; x < width; ++x) {
            const auto tile = kTiles.find(row[static_cast<std::size_t>(x)]);
            if (tile == std::string_view::npos) {
                return std::nullopt;
            }
            game.setTile({ x, y }, static_cast<Tile>(tile));
        }
    }
    if (game.tileAt(game.food_) != Tile::Empty || !readSnake(file, game)) {
        return std::nullopt;
    }

    // Older saves lack progression and RNG state. Keep the seeded defaults.
    if (magic == kMagic) {
        int kind;
        std::string end;
        if (!(file >> kind >> game.wrapWorld_ >> game.lives_ >> game.combo_ >> game.bestCombo_
                >> game.foodsEaten_ >> game.poisonsCleared_ >> game.shield_
                >> game.questsCompleted_ >> game.questProgress_)
            || !readRandomState(file, game.rng_) || !(file >> end) || end != "END"
            || kind < 0 || kind > static_cast<int>(FoodKind::Poison)
            || game.lives_ < 1 || game.lives_ > 3 || game.combo_ < 0
            || game.bestCombo_ < game.combo_ || game.bestCombo_ > 1'000'000
            || !validCount(game.foodsEaten_) || !validCount(game.poisonsCleared_)
            || !validCount(game.questsCompleted_)
            || game.questProgress_ < 0 || game.questProgress_ >= game.questTarget()) {
            return std::nullopt;
        }
        game.foodKind_ = static_cast<FoodKind>(kind);
    }

    if (!(file >> std::ws).eof()) {
        return std::nullopt;
    }
    game.message_ = "Game loaded.";
    return game;
}

bool SaveManager::exists() const
{
    std::error_code error;
    return std::filesystem::is_regular_file(path_, error);
}

const std::filesystem::path& SaveManager::path() const
{
    return path_;
}

} // namespace snakecraft
