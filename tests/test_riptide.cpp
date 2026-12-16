#include "Riptide.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace snakecraft::wild;
constexpr float Dt = 1.f / 120;
constexpr Vec3 Start { 0, 5, 21 };

void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void swim(Riptide& r, Vec3 p = Start, bool dash = false, bool pulse = false, bool jelly = false)
{
    r.tick(Dt, p, { }, dash, pulse, p, 5, jelly);
}

void pickups()
{
    for (int sea = 0; sea < 3; ++sea) {
        Riptide r(sea), replay(sea);
        Vec3 p = Start;
        check(r.nearest(p) == 0 && r.remaining == 25, "first apple straight ahead");
        for (int i = 0; i < 400; ++i) {
            int index = r.nearest(p);
            auto before = r.fruit;
            p = before[index];
            int score = r.score;
            r.remaining = 10;
            swim(r, p, true);
            swim(replay, p, true);
            check(r.fruit == replay.fruit, "same route produces the same fruit");
            check(r.eaten == i + 1 && r.chain == std::min(i + 1, 5) && r.combo == 4.5f,
                "combo increases to five");
            check(r.score == score + 100 * r.chain, "multiplier scores immediately");
            float bonus = std::max(2.f, 5.f - .5f * (i / 5));
            check(std::abs(r.remaining - (10 - Dt + bonus)) < .001f, "stage bonus tapers every five apples");
            int close = 0;
            for (int j = 0; j < 4; ++j) {
                Vec3 apple = r.fruit[j];
                check((apple != before[j]) == (j == index), "only the eaten apple moves");
                check(std::hypot(apple.x, apple.z) < 29 && apple.y >= 3 && apple.y <= 11,
                    "within swimming bounds");
                if (distance(p, apple) <= 22) ++close;
                check(distance(p, apple) > 5, "no instant repeat");
                for (int k = 0; k < j; ++k)
                    check(distance(r.fruit[k], apple) > 5, "space the choices apart");
            }
            check(close >= 2, "at least two options within one combo at cruising speed");
        }
    }
}

void timing()
{
    Riptide r;
    swim(r, r.fruit[0]);
    swim(r, r.fruit[1]);
    check(r.remaining == 30 && r.chain == 2, "time cannot accumulate above thirty");
    for (int i = 0; i < 541; ++i)
        swim(r, Start, true);
    check(!r.combo && !r.chain, "missed combo window resets multiplier");
    swim(r, r.fruit[2]);
    float t = r.remaining;
    swim(r, Start, false, false, true);
    check(!r.chain && !r.combo && std::abs(r.remaining - (t - Dt - 3)) < .001f,
        "jellyfish breaks chain and costs three");
    r.remaining = 1;
    swim(r, Start, false, false, true);
    check(!r.remaining, "lethal sting clamps timer");
    int score = r.score;
    swim(r, r.fruit[0]);
    check(!r.remaining && r.score == score, "no pickups after the run ends");

    Riptide fresh;
    fresh.tick(std::numeric_limits<float>::infinity(), Start, { }, false, false, { }, 0, false);
    fresh.tick(-1, Start, { }, false, false, { }, 0, false);
    check(fresh.remaining == 25, "ignore invalid timesteps");
    fresh.remaining = Dt * .5f;
    swim(fresh, fresh.fruit[0]);
    check(fresh.remaining == 0 && !fresh.eaten, "timeout precedes pickup");
}

void attacks()
{
    Riptide attack;
    for (int i = 0; i < 500 && attack.anger == 0; ++i)
        swim(attack);
    check(attack.anger > 0 && attack.anger < .2f, "approach before a visible warning");
    auto warning = attack.shark;
    for (int i = 0; i < 100; ++i)
        swim(attack);
    check(!attack.hit && attack.shark == warning && attack.anger > .6f, "wind up before lunging");
    Riptide dodge = attack, pulse = attack, sideStep = attack;
    swim(pulse, Start, false, true);
    check(!pulse.stunned, "distant sonar has no effect");
    attack.chain = 3;
    attack.combo = 3;
    for (int i = 0; i < 160 && !attack.hit; ++i) {
        float t = attack.remaining;
        swim(attack);
        swim(dodge, Start, distance(dodge.shark, Start) < 4);
        swim(pulse, Start, false, true);
        swim(sideStep, Start + Vec3 { 4, 0, 0 });
        check(!dodge.hit && !pulse.hit && !sideStep.hit, "dash, pulse and dodging a locked lunge protect");
        if (attack.hit) check(std::abs(attack.remaining - (t - Dt - 6)) < .001f, "bite costs six seconds");
    }
    check(attack.hit && !attack.chain && !attack.combo && attack.hurt > 0 && !attack.anger,
        "bite breaks combo");
    check(pulse.stunned > 2 && !pulse.anger, "sonar interrupts lunge");
    auto frozen = pulse.shark;
    for (int i = 0; i < 110; ++i) {
        swim(attack);
        swim(pulse);
        check(!attack.hit && !attack.anger && pulse.shark == frozen,
            "one impact then retreat, stunned shark stays still");
    }
    for (int i = 0; i < 320; ++i)
        swim(pulse);
    check(!pulse.stunned && pulse.shark != frozen, "shark recovers and swims again");
}
}

int main()
{
    try {
        pickups();
        timing();
        attacks();
    } catch (const std::exception& error) {
        std::cerr << "Riptide tests failed: " << error.what() << '\n';
        return 1;
    }
}
