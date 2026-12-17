#pragma once

#include "Skyhold.hpp"

namespace snakecraft::wild {

struct PostRoute {
    const char* name;
    int stops;
    std::array<int, 8> isles;
    float gold, silver, limit;
};

// Alternate pickups and deliveries, always bringing the last letter home.
inline constexpr std::array<PostRoute, 3> PostRoutes { { { "Orchard Run", 4, { 1, 2, 4, 0 }, 18, 24, 43 },
    { "Lantern Loop", 6, { 4, 5, 6, 7, 2, 0 }, 22, 30, 54 },
    { "Midnight Express", 8, { 8, 9, 3, 1, 7, 6, 5, 0 }, 35, 47, 78 } } };

enum class PostState { Flying, Finished, Timeout };

struct SkyPost {
    static constexpr float RingRadius = 3, StormRadius = 4, StopRadius = 4;
    explicit SkyPost(int route = 0);
    Skyhold flight;
    int route, done = 0, boosts = 0, strikes = 0;
    PostState state = PostState::Flying;
    Vec3 ring, storm, direction;
    bool ringActive = false, stormActive = false;

    bool carrying() const { return done % 2 != 0; }
    Vec3 destination() const { return flight.destination(); }
    float time() const { return flight.elapsed + strikes * 2.f; }
    float remaining() const { return std::max(0.f, PostRoutes[route].limit - time()); }
    float warning() const;
    int medal() const;
    void step(float dt, Pilot pilot);

private:
    std::vector<SkyEvent> events_;
    void leg();
    void check();
};

struct PostRecords {
    std::array<float, 3> best { };
    bool record(const SkyPost& run);
    bool save(const std::filesystem::path& dir) const;
    static std::optional<PostRecords> load(const std::filesystem::path& dir);
};

} // namespace snakecraft::wild
