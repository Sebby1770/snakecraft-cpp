#include "PlanetCode.hpp"
#include "Starcoil.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <random>
#include <string_view>

namespace snakecraft::wild {
namespace {
constexpr int Columns = 24, Rows = 11;
constexpr std::string_view Alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ"; // Omit I and O.
constexpr std::string_view Worlds = "123456789ABC";
static_assert(Worlds.size() == Planets.size());
constexpr auto Filename = "planet-maker.txt";
constexpr Vec3 North { 0, 1, 0 };

bool valid(const PlanetCode& course)
{
    if (course.world < 0 || course.world >= int(Planets.size())) return false;
    // Keep one angular clearance for every globe. A legal course can be
    // moved freely between the two sectors without losing any nests.
    for (int i = 0; i < int(course.cells.size()); ++i) {
        int cell = course.cells[i];
        if (cell < 0 || cell >= Columns * Rows) return false;
        Vec3 p = course.site(i);
        if (distance(p, North) * GlobeRadius < 5) return false;
        for (int j = 0; j < i; ++j)
            if (distance(p, course.site(j)) * GlobeRadius < 9) return false;
    }
    return true;
}

bool validTimes(const PlanetCode& course)
{
    for (float t : course.best)
        if (!std::isfinite(t) || t < 0 || t > 1.e6f) return false;
    return true;
}
} // namespace

Vec3 PlanetCode::normal(int cell)
{
    if (cell < 0 || cell >= Columns * Rows) return { };
    constexpr float step = 2 * Pi / Columns;
    float angle = step * (cell / Columns + 1);
    return North * std::cos(angle) + forward(step * (cell % Columns)) * std::sin(angle);
}

Vec3 PlanetCode::site(int index) const
{
    return index >= 0 && index < int(cells.size()) ? normal(cells[index]) : Vec3 { };
}

int PlanetCode::move(int cell, int dx, int dy)
{
    cell = std::clamp(cell, 0, Columns * Rows - 1);
    int col = (cell % Columns + dx % Columns + Columns) % Columns;
    int row = std::clamp(cell / Columns + std::clamp(dy, -Rows, Rows), 0, Rows - 1);
    return row * Columns + col;
}

bool PlanetCode::place(int index, int cell)
{
    if (index < 0 || index >= int(cells.size())) return false;
    auto next = *this;
    next.cells[index] = cell;
    if (!valid(next)) return false;
    if (cells[index] != cell) {
        cells[index] = cell;
        best[0] = best[1] = 0;
    }
    return true;
}

std::string PlanetCode::encode() const
{
    if (!valid(*this)) return { };
    std::string result(1, Worlds[world]);
    for (int cell : cells) {
        result += '-';
        result += Alphabet[cell % Columns];
        result += Alphabet[cell / Columns];
    }
    return result;
}

std::optional<PlanetCode> PlanetCode::parse(const std::string& text)
{
    std::string_view code(text);
    constexpr auto whitespace = " \t\r\n";
    auto start = code.find_first_not_of(whitespace);
    if (start == code.npos) return { };
    code = code.substr(start, code.find_last_not_of(whitespace) - start + 1);
    if (code.size() != 7 && code.size() != 10) return { };
    bool dashed = code.size() == 10;
    PlanetCode course;
    auto world = Worlds.find(code[0] >= 'a' && code[0] <= 'c' ? char(code[0] - 'a' + 'A') : code[0]);
    if (world == Worlds.npos) return { };
    course.world = int(world);
    auto letter = [](char c) {
        if (c >= 'a' && c <= 'z') c = char('A' + c - 'a');
        return Alphabet.find(c);
    };
    std::size_t pos = 1;
    for (int& cell : course.cells) {
        if (dashed && code[pos++] != '-') return { };
        auto col = letter(code[pos++]);
        auto row = letter(code[pos++]);
        if (col >= Columns || row >= Rows) return { };
        cell = int(row * Columns + col);
    }
    if (!valid(course)) return { };
    return course;
}

bool PlanetCode::save(const std::filesystem::path& dir) const
{
    auto code = encode();
    if (code.empty() || !validTimes(*this)) return false;
    auto scratch = dir / ("planet-maker-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(scratch);
    if (!out) return false;
    out.imbue(std::locale::classic());
    out << "PLANET 1 " << code << ' ' << std::setprecision(std::numeric_limits<float>::max_digits10)
        << best[0] << ' ' << best[1] << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(scratch, dir / Filename, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(scratch, ec);
    return false;
}

std::optional<PlanetCode> PlanetCode::load(const std::filesystem::path& dir)
{
    std::ifstream in(dir / Filename);
    in.imbue(std::locale::classic());
    std::string tag, code;
    int version;
    if (!(in >> tag >> version >> code) || tag != "PLANET" || version != 1) return { };
    auto course = parse(code);
    if (!course || !(in >> course->best[0] >> course->best[1]) || !validTimes(*course)) return { };
    in >> std::ws;
    if (!in.eof()) return { };
    return course;
}
} // namespace snakecraft::wild
