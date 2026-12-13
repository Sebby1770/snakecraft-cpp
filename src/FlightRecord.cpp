#include "FlightRecord.hpp"

#include <fstream>
#include <iomanip>
#include <random>

namespace snakecraft::wild {
namespace {
constexpr int Hz = FlightRecord::SampleRate;
constexpr int MaxSamples = 600 * Hz;
std::filesystem::path recordPath(const std::filesystem::path& dir, int course)
{
    return dir / ("sky-rush-" + std::to_string(course + 1) + ".txt");
}
}

void FlightRecord::sample(Vec3 before, Vec3 after, float endTime)
{
    if (!(endTime > seconds)) return;
    while (samples.size() < MaxSamples) {
        float stamp = float(samples.size()) / Hz;
        if (stamp > endTime) break;
        float f = std::clamp((stamp - seconds) / (endTime - seconds), 0.f, 1.f);
        samples.push_back(before + (after - before) * f);
    }
    seconds = endTime;
}

Vec3 FlightRecord::position(float time) const
{
    if (samples.empty()) return { };
    float frame = std::clamp(time * Hz, 0.f, float(samples.size() - 1));
    auto i = std::size_t(frame);
    return samples[i] + (samples[std::min(i + 1, samples.size() - 1)] - samples[i]) * (frame - i);
}

bool FlightRecord::save(const std::filesystem::path& dir, int course) const
{
    auto path = recordPath(dir, course);
    auto tmp = path;
    tmp += ".tmp." + std::to_string(std::random_device { }());
    std::ofstream out(tmp);
    if (!out) return false;
    out << std::setprecision(9) << "SKYRUSH_1 " << course << ' ' << seconds << ' ' << splits.size() << ' '
        << samples.size() << '\n';
    for (auto split : splits)
        out << split << ' ';
    out << '\n';
    for (auto p : samples)
        out << p.x << ' ' << p.y << ' ' << p.z << '\n';
    out.close();
    std::error_code ec;
    if (out) {
        std::filesystem::rename(tmp, path, ec);
        if (!ec) return true;
    }
    std::filesystem::remove(tmp, ec);
    return false;
}

FlightRecord FlightRecord::load(const std::filesystem::path& dir, int course)
{
    std::ifstream in(recordPath(dir, course));
    std::string tag;
    FlightRecord rec;
    int index, n, count;
    if (!(in >> tag >> index >> rec.seconds >> n >> count) || tag != "SKYRUSH_1" || course != index
        || !(rec.seconds > 0 && rec.seconds < 1.e7f) || n < 1 || n != SkyRush::gateCount(course) || count < 1
        || count > MaxSamples)
        return { };
    rec.splits.resize(n);
    float prev = 0;
    for (float& split : rec.splits) {
        if (!(in >> split) || !(split > prev && split <= rec.seconds)) return { };
        prev = split;
    }
    if (prev != rec.seconds || std::abs(count - std::min(float(MaxSamples), rec.seconds * Hz)) > 1.01f)
        return { };
    rec.samples.resize(count);
    for (auto& p : rec.samples) {
        if (!(in >> p.x >> p.y >> p.z) || !(std::hypot(p.x, p.z) <= Radius + .01f && p.y >= -2 && p.y <= 9))
            return { };
    }
    if (!(in >> std::ws).eof()) return { };
    return rec;
}
} // namespace snakecraft::wild
