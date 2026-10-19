#include "sim/Run.hpp"

#include <iostream>
#include <random>
#include <string>

int main()
{
    std::random_device device;
    snakecraft::Run run(device());
    std::cout << "Snakecraft jungle debug. Commands: w a s d e b r q\n";
    std::cout << "nest " << run.jungle().nest().x << " " << run.jungle().nest().z << "\n";
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) {
            continue;
        }
        const char cmd = line[0];
        if (cmd == 'q') {
            break;
        }
        if (cmd == 'r') {
            run.resetRun();
        }
        snakecraft::Intent intent;
        if (cmd == 'w') intent.throttle = 1.f;
        if (cmd == 's') intent.throttle = -0.4f;
        if (cmd == 'a') intent.steer = -1.f;
        if (cmd == 'd') intent.steer = 1.f;
        if (cmd == 'e') intent.interact = true;
        if (cmd == 'b') intent.burrow = true;
        if (cmd == 'w' || cmd == 'a' || cmd == 's' || cmd == 'd' || cmd == 'e' || cmd == 'b') {
            run.tick(0.1f, intent);
        }
        std::cout << "x " << run.snake().x()
                  << " z " << run.snake().z()
                  << " yaw " << run.snake().yaw()
                  << " len " << run.snake().length()
                  << " carried " << run.carried()
                  << " tier " << run.tier()
                  << " hp " << run.hp()
                  << (run.dead() ? " dead" : " alive")
                  << "\n";
    }
    return 0;
}
