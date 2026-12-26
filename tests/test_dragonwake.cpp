#include "Evercoil.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <limits>

using namespace snakecraft::wild;
namespace {
void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}
struct Profile {
    std::filesystem::path root
        = std::filesystem::temp_directory_path() / ("dragonwake-" + std::to_string(std::random_device { }()));
    Profile() { check(std::filesystem::create_directory(root), "temporary profile"); }
    ~Profile()
    {
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
    }
};
DragonFlight play(int kind, int players, bool assist)
{
    DragonFlight f;
    f.begin(kind, players, assist);
    for (int n = 0; n < 6000 && !f.done(); ++n) {
        for (int i = 0; i < players; ++i) {
            auto& p = f.pilots[i];
            int index = i;
            for (auto item : f.drops)
                if (item.type == SkyObject::Star && !index--) {
                    f.steer(i, item.lane - p.lane);
                    break;
                }
            if (!assist && p.charge >= 1 && !p.reload) f.pulse(i);
        }
        f.step(1.f / 60);
    }
    check(f.won() && f.time < DragonFlight::Limit, "every flight can be won");
    check(f.life == f.maxLife, "each wave has a safe route");
    check(f.medals() == (assist ? 1 : 3), "medals for skill and speed");
    int total = 0;
    for (int i = 0; i < players; ++i) {
        check(f.pilots[i].strikes > 0, "both players contribute");
        total += f.pilots[i].strikes;
    }
    check(total == f.goal, "no excess strikes counted");
    return f;
}
void flights()
{
    Evercoil g;
    check(!g.equipDragon(0, 0) && !g.equipDragon(-1, 0) && !g.equipDragon(2, 0), "locked and invalid forms");
    for (int k = 0; k < DragonCount; ++k) {
        DragonFlight idle;
        idle.begin(k, 1);
        for (int n = 0; n < 70; ++n)
            idle.step(1);
        check(idle.done() && !idle.won() && !g.completeFlight(idle), "idle pilots lose without rewards");
        for (int players : { 1, 2 }) {
            auto easy = play(k, players, true);
            check(g.completeFlight(easy) == (players == 1 ? 35 : 0), "first rescue once");
            auto regular = play(k, players, false);
            check(g.completeFlight(regular) == (players == 1 ? 10 : 0), "new medals once");
            check(g.completeFlight(regular) == 0 && g.dragonStars[k] == 3, "repeat does not farm");
        }
    }
    check(g.dust == 180 && g.freedDragons() == DragonCount, "full set");
    check(g.equipDragon(0, 0) && g.equipDragon(1, 3), "equip separate forms");
    Profile tmp;
    check(g.save(tmp.root), "save");
    auto restore = Evercoil::load(tmp.root, 2);
    check(restore && restore->dragonStars == g.dragonStars && restore->dragonForm == g.dragonForm,
        "restore both pilots");
    g.dragonStars[3] = 0;
    check(!g.save(tmp.root), "reject equipped locked dragon");
    std::ifstream in(tmp.root / "evercoil.txt");
    std::string data((std::istreambuf_iterator<char>(in)), { });
    auto pos = data.rfind("3 3 3 3 0 3");
    check(pos != std::string::npos, "stored record");
    for (auto invalid :
        { "", "0 1 1 1 0 3", "1 1 4 1 0 3", "1 1 0 1 -2 3", "1 1 1 1 0 4", "1 1 1 1 0 3 more" }) {
        std::ofstream(tmp.root / "evercoil.txt") << data.substr(0, pos) << invalid;
        check(!Evercoil::load(tmp.root), "reject bad version four data");
    }
}
void shield()
{
    DragonFlight f;
    f.begin(0, 1);
    f.step(std::numeric_limits<float>::infinity());
    check(!f.time && !f.pulse(-1) && !f.pulse(1), "invalid inputs ignored");
    f.step(1);
    f.step(1);
    f.step(.5f);
    check(f.pilots[0].charge == 1, "collect the opening star");
    f.step(1);
    f.step(.31f);
    check(f.pulse(0) && !f.pulse(0), "shield cooldown");
    f.step(.5f);
    check(f.life == f.maxLife && f.deflected == 1 && f.seals == f.goal - 2, "guard and reflect a spike");
    f.steer(0, -10);
    f.step(.4f);
    check(f.pilots[0].x == 0, "lanes are bounded");
    f.begin(3, 2);
    check(!f.deflected && !f.pilots[0].reload && !f.pilots[0].charge && !f.hit, "restart clears all effects");
}
void boundaries()
{
    DragonFlight f;
    f.begin(0, 1);
    f.drops = { { SkyObject::Star, 1, .001f }, { SkyObject::Spike, 2, .001f } };
    f.pilots[0].x = 1.49f;
    f.steer(0, -1);
    f.step(.001f);
    check(f.pilots[0].charge == 1 && f.life == f.maxLife, "only one lane can collide mid-turn");

    Evercoil g;
    g.dragonStars[0] = 1;
    g.equipDragon(0, 0);
    g.setPlayers(2);
    check(rangeDistance(g.snakes[0].p, g.snakes[1].p) > 8, "leave room for wings at takeoff");
    auto& s = g.snakes[0];
    auto& b = g.snakes[1];
    b.p = cityAt(Dragons[2].region);
    g.setPlayers(1);
    g.setPlayers(2);
    check(b.p == cityAt(Dragons[2].region), "returning pilot holds position");
    check(g.atRoost(2) && !g.atRoost(-1) && !g.atRoost(DragonCount), "second pilot reaches the roost");
    s.p = { 12, 4, 9 };
    s.yaw = 0;
    auto ahead = wrapRange(s.p + forward(0) * 58);
    check(!g.inPulse(0, ahead), "grounded dragon cannot use breath");
    s.lift = 8;
    check(g.inPulse(0, ahead) && g.inPulse(0, s.p + forward(.35f) * 60), "airborne cone wraps at seam");
    check(!g.inPulse(0, s.p + forward(.40f) * 60) && !g.inPulse(0, s.p + forward(0) * 66),
        "breath angle and range");
    check(g.inPulse(0, s.p - forward(0) * 20) && !g.inPulse(0, s.p - forward(0) * 55),
        "base pulse still protects rear");
    g.hunters.clear();
    g.hunters.push_back({ ahead });
    g.hunters.push_back({ s.p - forward(0) * 55 });
    RangeKeys key;
    key.soar = key.pulse = true;
    g.step(.01f, { key, { } });
    check(g.defeated == 1 && g.hunters[0].respawn && !g.hunters[1].respawn, "only forward foe defeated");
}
void gifts()
{
    Evercoil g(2);
    g.dragonStars.fill(1);
    g.equipDragon(0, 0);
    RangeKeys key;
    key.dash = true;
    g.step(.01f, { key, key });
    auto& a = g.snakes[0];
    auto& b = g.snakes[1];
    check(std::abs(b.recharge - a.recharge - 1) < .001f, "Cindra dash");
    g.equipDragon(0, 2);
    key = { };
    key.pulse = true;
    g.step(.01f, { key, key });
    check(a.cooldown < b.cooldown * .51f, "Voltara pulse");
    g.equipDragon(0, 1);
    key = { };
    key.soar = true;
    g.sparks.clear();
    g.step(.5f, { key, key });
    check(a.energy > b.energy, "Nival energy");
    g.equipDragon(0, 3);
    a.hp = 3;
    g.sparks.push_back({ a.p, 0 });
    g.step(.01f, { key, key });
    check(a.hp == 4 && g.equipDragon(0, -1), "Yara heals on pickup and can be removed");
}
}
int main()
{
    try {
        flights();
        shield();
        boundaries();
        gifts();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
