#include "Evercoil.hpp"
#include "RangeLand.hpp"

namespace snakecraft::wild {
namespace {
struct Offset {
    int x, z;
};
// Hand-flown lines in local city coordinates. Each route uses the real relief
// and is open to both players at the same time, in either solo or shared play.
constexpr Offset paths[RegionCount][GateCount] { { { -85, 152 }, { -175, 138 }, { -270, 87 }, { -305, -21 },
                                                     { -268, -130 }, { -175, -181 }, { -60, -205 },
                                                     { 45, -170 }, { 135, -110 } },
    { { 92, 120 }, { 201, 162 }, { 310, 220 }, { 435, 195 }, { 480, 81 }, { 427, -40 }, { 320, -94 },
        { 212, -136 }, { 118, -231 } },
    { { -136, 80 }, { -213, 198 }, { -267, 328 }, { -372, 394 }, { -475, 328 }, { -490, 204 }, { -392, 123 },
        { -273, 49 }, { -212, -65 } },
    { { 158, 33 }, { 221, -90 }, { 215, -225 }, { 302, -324 }, { 431, -364 }, { 511, -265 }, { 464, -125 },
        { 379, -18 }, { 314, 85 } },
    { { -140, -115 }, { -210, -243 }, { -364, -292 }, { -468, -194 }, { -475, -55 }, { -371, 48 },
        { -222, 72 }, { -140, 170 }, { -137, 316 } },
    { { 148, 117 }, { 185, 259 }, { 299, 363 }, { 451, 401 }, { 526, 274 }, { 467, 145 }, { 330, 107 },
        { 220, 11 }, { 200, -145 } },
    { { -48, 181 }, { 28, 310 }, { 167, 376 }, { 308, 320 }, { 405, 212 }, { 503, 109 }, { 474, -41 },
        { 351, -136 }, { 204, -121 } },
    { { 117, -118 }, { 170, -260 }, { 293, -371 }, { 439, -311 }, { 474, -157 }, { 402, -6 }, { 267, 87 },
        { 163, 210 }, { 171, 363 } },
    { { -149, 52 }, { -312, 51 }, { -469, 52 }, { -469, -115 }, { -468, -284 }, { -306, -286 },
        { -142, -285 }, { 5, -369 }, { 171, -387 } },
    { { 166, -72 }, { 298, -213 }, { 440, -296 }, { 502, -120 }, { 415, 41 }, { 253, 145 }, { 168, 302 },
        { 235, 461 }, { 425, 480 } },
    { { -179, -111 }, { -301, -238 }, { -453, -160 }, { -411, 25 }, { -241, 94 }, { -127, 236 },
        { -202, 411 }, { -386, 464 }, { -507, 319 } },
    { { 72, 167 }, { 212, 301 }, { 396, 370 }, { 504, 207 }, { 419, 34 }, { 270, -81 }, { 158, -231 },
        { 246, -393 }, { 440, -474 } } };
Vec3 pointAt(int r, int n)
{
    auto a = paths[r][n];
    return cityAt(r) + Vec3 { float(a.x), 0, float(a.z) };
}
}
Vec3 songGate(int r, int n)
{
    auto p = pointAt(r, n);
    p.y = landHeight(p.x, p.z) + 21;
    return p;
}
Vec3 gateNormal(int r, int n)
{
    return normalized(pointAt(r, std::min(n + 1, GateCount - 1)) - pointAt(r, std::max(0, n - 1)));
}
int goldTime(int r)
{
    float metres = 0;
    for (int n = 1; n < GateCount; ++n)
        metres += rangeDistance(pointAt(r, n), pointAt(r, n - 1));
    return int(std::ceil(metres / 53.f * 100));
}

int Evercoil::songs() const
{
    return int(std::count_if(best.begin(), best.end(), [](int t) { return t > 0; }));
}
int Evercoil::medals() const
{
    int count = 0;
    for (int r = 0; r < RegionCount; ++r)
        if (best[r] && best[r] <= goldTime(r)) ++count;
    return count;
}
bool Evercoil::build(int slot)
{
    if (slot < 0 || slot >= int(std::size(Projects)) || built(slot)) return false;
    auto project = Projects[slot];
    if (cubs() < project.cubs || dust < project.price) return false;
    dust -= project.price;
    buildings |= 1u << slot;
    return true;
}
bool Evercoil::bond(int player, int r)
{
    if (player < 0 || player >= players || r < 0 || r >= RegionCount || !best[r]) return false;
    auto& s = snakes[player];
    s.spirit = s.spirit == r ? -1 : r;
    return true;
}
void Evercoil::startSong(int player, int r)
{
    if (player < 0 || player >= players || r < 0 || r >= RegionCount) return;
    auto& s = snakes[player];
    s.target = { RangeGoal::Song, r, 0, songGate(r, 0) };
    s.race = 0;
    s.arrived = false;
}
void Evercoil::songStep(int i, float dt)
{
    auto& s = snakes[i];
    if (s.target.kind != RangeGoal::Song) return;
    int r = s.target.region, n = s.target.index;
    if (n) s.race = std::min(86400.f, s.race + dt);
    if (s.down || s.lift < 10) return;
    Vec3 d = rangeDelta(s.target.p, s.p);
    if (length(d) > GateRadius || std::abs(dot(d, gateNormal(r, n))) > 2.f) return;
    s.energy = 100;
    s.tired = false;
    s.flash = .53f;
    if (n + 1 < GateCount) {
        s.target = { RangeGoal::Song, r, n + 1, songGate(r, n + 1) };
        events.push_back({ RangeEvent::Gate, i, r, n + 1 });
        return;
    }
    const bool first = !best[r];
    int time = std::max(1, int(std::round(s.race * 100)));
    if (first || time < best[r]) best[r] = time;
    int prize = (first ? 18 : 4) + (time <= goldTime(r) ? 6 : 0);
    dust = std::min(99999, dust + prize * (built(5) ? 2 : 1));
    if (first) s.spirit = r;
    events.push_back({ first ? RangeEvent::Befriend : RangeEvent::FinishSong, i, r, time });
    // Return to the rescue trail without changing position or interrupting a teammate.
    if (bossActive())
        choose(i);
    else
        select(i, r);
}
} // namespace snakecraft::wild
