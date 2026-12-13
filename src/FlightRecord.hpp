#pragma once

#include "SkyRush.hpp"
#include <filesystem>

namespace snakecraft::wild {

// One local best per course. Store positions rather than inputs so an update
// to the flight physics cannot turn a recorded run into a different route.
struct FlightRecord {
    static constexpr int SampleRate = 15;
    float seconds = 0;
    std::vector<float> splits;
    std::vector<Vec3> samples;
    void sample(Vec3 before, Vec3 after, float endTime);
    Vec3 position(float time) const;
    bool save(const std::filesystem::path& directory, int course) const;
    static FlightRecord load(const std::filesystem::path& directory, int course);
};

} // namespace snakecraft::wild
