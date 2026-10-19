#include "sim/Camera.hpp"
#include "sim/Frame.hpp"
#include "sim/Jungle.hpp"
#include "sim/Ledger.hpp"
#include "sim/Run.hpp"
#include "sim/Snake.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

void require(bool condition, const std::string& message)
{
    if (!condition) {
        std::cerr << "test failed: " << message << '\n';
        std::exit(1);
    }
}

void testFrame()
{
    const snakecraft::Vec3 ahead = snakecraft::forwardFromYaw(0.f);
    require(std::fabs(ahead.x) < 1e-5f, "yaw 0 x");
    require(std::fabs(ahead.y) < 1e-5f, "yaw 0 y");
    require(std::fabs(ahead.z + 1.f) < 1e-5f, "yaw 0 looks along -Z");
    const snakecraft::Vec3 right = snakecraft::forwardFromYaw(1.5707963f);
    require(std::fabs(right.x - 1.f) < 1e-4f, "yaw +pi/2 x");
    require(std::fabs(right.z) < 1e-4f, "yaw +pi/2 z");
}

void testCameraBehindHead()
{
    snakecraft::Run run(7);
    const snakecraft::CameraPose pose = snakecraft::cameraPose(run.snake(), run.jungle());
    require(pose.eye.z > run.snake().z() + 1.f, "yaw 0 camera sits behind the head");
    require(pose.eye.x > run.snake().x() + 0.5f, "yaw 0 camera sits to the snake's right");
    require(std::fabs(pose.look.x - run.snake().x()) < 1e-4f, "look target x is the head");
    require(std::fabs(pose.look.z - run.snake().z()) < 1e-4f, "look target z is the head");
    const float headY = run.jungle().height(run.snake().x(), run.snake().z());
    require(pose.eye.y > headY + 0.2f, "camera is above the head");
    require(pose.look.y > headY, "look height is the head");
}

void testLedgerRows()
{
    const auto path = std::filesystem::temp_directory_path() / "snakecraft-test-ledger.sqlite";
    std::filesystem::remove(path);
    {
        snakecraft::Ledger ledger(path.string());
        ledger.record(11u, 4, 0, 0u, "death");
        ledger.record(11u, 9, 2, 1u << static_cast<unsigned>(snakecraft::Upgrade::Swim), "extract");
        require(ledger.count() == 2, "death and extract each write a row");
        require(ledger.bestScore() == 9, "best score is the higher row");
    }
    {
        snakecraft::Ledger again(path.string());
        require(again.bestScore() == 9, "best score survives reopen");
        require(again.count() == 2, "rows survive reopen");
    }

    snakecraft::Run run(11);
    run.debugSetPose(run.jungle().nest().x, run.jungle().nest().z, 0.f);
    run.debugAddBiomass(8);
    require(run.extract(), "ledger extract");
    const auto lived = std::filesystem::temp_directory_path() / "snakecraft-test-ledger-run.sqlite";
    std::filesystem::remove(lived);
    snakecraft::Ledger played(lived.string());
    played.record(run.seed(), run.score(), run.tier(), run.ownedMask(), "extract");
    run.kill();
    played.record(run.seed(), run.score(), run.tier(), run.ownedMask(), "death");
    require(played.count() == 2, "a run extract and death both log");
    require(played.bestScore() == run.score(), "logged best matches the run score");
    std::filesystem::remove(path);
    std::filesystem::remove(lived);
}

void testHeightStable()
{
    const snakecraft::Jungle a(42);
    const snakecraft::Jungle b(42);
    const snakecraft::Jungle c(99);
    require(std::fabs(a.height(3.5f, -2.f) - b.height(3.5f, -2.f)) < 1e-6f, "same seed height");
    require(std::fabs(a.moisture(3.5f, -2.f) - b.moisture(3.5f, -2.f)) < 1e-6f, "same seed moisture");
    const bool differ = std::fabs(a.height(3.5f, -2.f) - c.height(3.5f, -2.f)) > 1e-4f
        || std::fabs(a.height(-8.f, 11.f) - c.height(-8.f, 11.f)) > 1e-4f;
    require(differ, "different seeds differ");
    require(a.inRiver(0.f, snakecraft::Jungle::kRiverZ), "river center");
    require(!a.inRiver(a.nest().x, a.nest().z), "nest is dry");
}

void testMoveAndSteer()
{
    snakecraft::Run run(7);
    const float z0 = run.snake().z();
    const float x0 = run.snake().x();
    snakecraft::Intent go;
    go.throttle = 1.f;
    for (int i = 0; i < 60; ++i) {
        run.tick(1.f / 60.f, go);
    }
    require(run.snake().z() < z0 - 0.5f, "throttle moves toward -Z");
    require(std::fabs(run.snake().x() - x0) < 0.25f, "no steer keeps x");

    snakecraft::Run turn(7);
    const float yaw0 = turn.snake().yaw();
    snakecraft::Intent steer;
    steer.steer = 1.f;
    for (int i = 0; i < 30; ++i) {
        turn.tick(1.f / 60.f, steer);
    }
    require(turn.snake().yaw() > yaw0 + 0.2f, "steer increases yaw");
}

void testEat()
{
    snakecraft::Run run(3);
    const int before = run.snake().length();
    run.debugSpawnPrey(run.snake().x(), run.snake().z() - 0.3f, 0);
    snakecraft::Intent go;
    go.throttle = 1.f;
    for (int i = 0; i < 90; ++i) {
        run.tick(1.f / 60.f, go);
    }
    require(run.snake().length() > before, "eating grows the snake");
    require(run.carried() > 0, "eating adds biomass");
    require(!run.dead(), "a short straight run stays alive");
}

void testSelfHit()
{
    snakecraft::Run run(3);
    run.debugForceSelfOverlap();
    snakecraft::Intent idle;
    run.tick(1.f / 60.f, idle);
    require(run.dead(), "overlapping the trail kills");
    require(run.carried() == 0, "death drops carried biomass");
}

void testRiverAndSwim()
{
    snakecraft::Run run(5);
    run.debugSetPose(0.f, snakecraft::Jungle::kRiverZ, 0.f);
    snakecraft::Intent idle;
    run.tick(0.1f, idle);
    require(std::fabs(run.lastCurrentX()) > 0.5f, "river pushes a snake that cannot swim");

    run.debugAddBiomass(8);
    run.debugSetPose(run.jungle().nest().x, run.jungle().nest().z, 0.f);
    require(run.nearNest(), "debug pose is at the nest");
    require(run.buy(snakecraft::Upgrade::Swim), "swim can be bought at the nest");
    run.debugSetPose(0.f, snakecraft::Jungle::kRiverZ, 0.f);
    run.tick(0.1f, idle);
    require(std::fabs(run.lastCurrentX()) < 0.01f, "swim removes the current");
}

void testNestSaveAndDeath()
{
    snakecraft::Run run(11);
    run.debugSetPose(run.jungle().nest().x, run.jungle().nest().z, 0.f);
    run.debugAddBiomass(8);
    require(run.extract(), "extract at the nest");
    require(run.tier() == 2, "eight biomass raises tier to 2");
    require(run.carried() == 0, "extract banks the biomass");
    require(run.buy(snakecraft::Upgrade::Swim), "buy swim from the bank");

    const auto dir = std::filesystem::temp_directory_path() / "snakecraft-test-nest";
    std::filesystem::remove_all(dir);
    require(run.saveTo(dir.string()), "save nest");

    snakecraft::Run loaded(99);
    require(loaded.loadFrom(dir.string()), "load nest");
    require(loaded.tier() == 2, "tier survives save");
    require(loaded.owned(snakecraft::Upgrade::Swim), "swim survives save");
    loaded.debugAddBiomass(3);
    loaded.kill();
    require(loaded.carried() == 0, "death drops carried biomass");
    require(loaded.tier() == 2, "death keeps tier");
    require(loaded.owned(snakecraft::Upgrade::Swim), "death keeps unlocks");
    std::filesystem::remove_all(dir);
}

void testHornbillTelegraph()
{
    snakecraft::Run run(4);
    const int hp0 = run.hp();
    bool sawWarning = false;
    bool damaged = false;
    for (int i = 0; i < 60 * 6; ++i) {
        run.tick(1.f / 60.f, snakecraft::Intent {});
        if (run.telegraph() > 0.f && run.hp() == hp0) {
            sawWarning = true;
        }
        if (run.hp() < hp0) {
            damaged = true;
            break;
        }
    }
    require(sawWarning, "hornbill warns before it strikes");
    require(damaged, "hornbill strike lands if you hold still");
}

} // namespace

int main()
{
    testFrame();
    testCameraBehindHead();
    testLedgerRows();
    testHeightStable();
    testMoveAndSteer();
    testEat();
    testSelfHit();
    testRiverAndSwim();
    testNestSaveAndDeath();
    testHornbillTelegraph();
    std::cout << "snakecraft tests passed\n";
    return 0;
}
