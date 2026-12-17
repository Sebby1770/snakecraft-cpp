#include "SkyPost.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr auto File = "skypost.txt";

bool valid(const PostRecords& times)
{
    for (std::size_t i = 0; i < times.best.size(); ++i) {
        float t = times.best[i];
        if (!std::isfinite(t) || t < 0 || t > PostRoutes[i].limit) return false;
    }
    return true;
}
} // namespace

SkyPost::SkyPost(int index)
    : flight({ }, true)
    , route(std::clamp(index, 0, int(PostRoutes.size()) - 1))
{
    // A separate, peaceful patrol keeps the regular flight controls. Mark the
    // ports safe so the guide targets their docks instead of story trials.
    flight.enemies.clear();
    flight.log.freed = Fleet;
    flight.log.clock = route == 0 ? 0 : route == 1 ? 33 : 78;
    leg();
    flight.yaw = std::atan2(direction.x, -direction.z);
    for (std::size_t j = 1; j < flight.body.size(); ++j)
        flight.body[j] = flight.head() - forward(flight.yaw) * (.44f * j);
}

void SkyPost::leg()
{
    flight.target = PostRoutes[route].isles[done];
    Vec3 origin = done ? Isles[PostRoutes[route].isles[done - 1]].pos + Vec3 { 0, 6, 0 } : flight.head();
    Vec3 span = destination() - origin;
    direction = normalized(span);
    Vec3 side = normalized(cross(direction, { 0, 1, 0 })) * (done % 2 ? -1.f : 1.f);
    // The first ring teaches the boost. Faster routes reward a banking
    // turn off the guide line, then a clean return past the storm.
    ring = origin + span * .36f + side * (done == 0 && route == 0 ? 0.f : 3.5f + route);
    if (done == 0 && route == 0) ring.y = destination().y;
    storm = origin + span * .66f - side * .6f;
    ring.y = std::max(ring.y, Skyhold::floor(ring) + RingRadius + 1);
    storm.y = std::max(storm.y, Skyhold::floor(storm) + StormRadius + 1);
    ringActive = true;
    stormActive = route == 2 || (route == 1 && done != 0) || done % 2;
}

float SkyPost::warning() const
{
    if (!stormActive) return 0;
    return std::clamp(1.f - (distance(flight.head(), storm) - StormRadius) / 30.f, 0.f, 1.f);
}

int SkyPost::medal() const
{
    if (state != PostState::Finished) return 0;
    const auto& course = PostRoutes[route];
    return time() <= course.gold ? 3 : time() <= course.silver ? 2 : 1;
}

void SkyPost::check()
{
    if (ringActive && distance(flight.head(), ring) <= RingRadius) {
        ringActive = false;
        ++boosts;
        flight.dash = .58f;
        flight.boost = 0;
        flight.flash = .75f;
        flight.burst = ring;
        events_.push_back(SkyEvent::Gate);
    }
    if (stormActive && distance(flight.head(), storm) <= StormRadius) {
        stormActive = false;
        if (flight.shield > 0) {
            flight.flash = .8f;
            flight.burst = storm;
            events_.push_back(SkyEvent::Reflected);
        } else {
            ++strikes;
            flight.hurt = 1.1f;
            events_.push_back(SkyEvent::Hit);
        }
    }
    if (time() > PostRoutes[route].limit) {
        state = PostState::Timeout;
    } else if (distance(flight.head(), destination()) <= StopRadius) {
        flight.flash = .9f;
        flight.burst = destination();
        ++done;
        events_.push_back(SkyEvent::Arrival);
        if (done == PostRoutes[route].stops)
            state = PostState::Finished;
        else
            leg();
    }
    if (state == PostState::Flying && !remaining()) state = PostState::Timeout;
    if (state != PostState::Flying) ringActive = stormActive = false;
}

void SkyPost::step(float dt, Pilot pilot)
{
    flight.events.clear();
    if (state != PostState::Flying || !std::isfinite(dt) || dt <= 0) return;
    // Retain one-shot inputs and notifications even across a slow frame.
    // At dash speed the head advances at most 25 cm per collision check.
    events_.clear();
    dt = std::min(dt, 1.f);
    int ticks = int(std::ceil(dt * 120));
    pilot.shoot = false;
    for (int i = 0; i < ticks && state == PostState::Flying; ++i) {
        flight.step(dt / ticks, pilot);
        if (!flight.started) break;
        pilot.shield = pilot.dash = false;
        events_.insert(events_.end(), flight.events.begin(), flight.events.end());
        check();
    }
    flight.events.swap(events_);
}

bool PostRecords::record(const SkyPost& run)
{
    if (run.state != PostState::Finished || run.route < 0 || run.route >= int(best.size())) return false;
    float t = run.time();
    float& previous = best[run.route];
    if (!std::isfinite(t) || t <= 0 || t > PostRoutes[run.route].limit || (previous && previous <= t))
        return false;
    previous = t;
    return true;
}

bool PostRecords::save(const std::filesystem::path& dir) const
{
    if (!valid(*this)) return false;
    auto tmp = dir / ("skypost-" + std::to_string(std::random_device { }()) + ".tmp");
    std::ofstream out(tmp);
    if (!out) return false;
    out << "SKYPOST 1" << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (float t : best)
        out << ' ' << t;
    out << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(tmp, dir / File, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}

std::optional<PostRecords> PostRecords::load(const std::filesystem::path& dir)
{
    std::ifstream in(dir / File);
    std::string tag;
    int version;
    PostRecords times;
    if (!(in >> tag >> version) || tag != "SKYPOST" || version != 1) return { };
    for (auto& t : times.best)
        if (!(in >> t)) return { };
    in >> std::ws;
    if (!in.eof() || !valid(times)) return { };
    return times;
}
} // namespace snakecraft::wild
