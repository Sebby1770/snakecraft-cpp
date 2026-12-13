#include "Survival.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

int main()
{
    using namespace snakecraft::wild;
    Survival game(1770);
    constexpr int hz = 60;
    int flight = 0, longestFlight = 0, hatches = 0;
    bool attractedFruit = false;

    // Play the generated island using only steering, harvest and jump controls.
    for (int frame = 0; frame < 30 * hz && game.status == Status::Playing; ++frame) {
        Vec3 fruit;
        float nearest = 2 * Radius;
        for (const auto& node : game.nodes) {
            if (node.kind != Kind::Apple && node.kind != Kind::Golden) continue;
            const auto offset = node.pos - game.head();
            const float range = std::hypot(offset.x, offset.z);
            if (range < nearest) {
                fruit = node.pos;
                nearest = range;
            }
        }

        const int stars = game.starCount();
        const auto target = stars < 3 ? game.stars[stars] : fruit;
        const auto delta = target - game.head();
        const float range = std::hypot(delta.x, delta.z);
        const float error = std::remainder(std::atan2(delta.x, -delta.z) - game.yaw, 2 * Pi);
        Input input;
        input.turn = std::clamp(2 * error, -1.f, 1.f);
        input.mine = true;
        // Glide over the rocks, landing early to harvest trees on the west side.
        input.jump =
            !game.airborne() && game.stamina >= 80 && range > 20 && range < 31 && std::abs(error) < .2f;
        input.glide = range > 10 || stars == 2;

        const int eaten = game.eaten;
        game.step(1.f / hz, input);
        flight = game.gliding() ? flight + 1 : 0;
        longestFlight = std::max(longestFlight, flight);
        hatches += std::count(game.events.begin(), game.events.end(), Event::Hatch);
        // At 60 Hz even sprinting cannot move from 1.5 m into normal bite range.
        if (game.hasCompanion() && game.eaten > eaten && nearest > 1.5f) {
            attractedFruit = true;
            break;
        }
    }

    if (longestFlight < hz || game.starCount() != 3 || hatches != 1 || !attractedFruit) {
        std::cerr << "Starfall run failed. Longest glide " << longestFlight << " frames, stars "
                  << game.starCount() << ", hatches " << hatches << ", fruit attracted " << attractedFruit
                  << '\n';
        return 1;
    }
}
