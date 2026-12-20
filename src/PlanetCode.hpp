#pragma once

#include "Terrain.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <string>

namespace snakecraft::wild {

struct PlanetCode {
    int world = 0;
    std::array<int, 3> cells { 48, 128, 208 };
    float best[2] { }; // Solo and co-op times stay local.

    Vec3 site(int index) const;
    // Row-major grid. Column zero is -Z, row zero is 15 degrees from north.
    static Vec3 normal(int cell);
    static int move(int cell, int dx, int dy);
    bool place(int index, int cell);

    std::string encode() const;
    static std::optional<PlanetCode> parse(const std::string& text);
    bool save(const std::filesystem::path& dir) const;
    static std::optional<PlanetCode> load(const std::filesystem::path& dir);
};

} // namespace snakecraft::wild
