#include "sim/Run.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>

namespace snakecraft {
namespace {

constexpr int kCosts[] = { 3, 3, 4, 5, 4, 4, 4, 5, 4, 4, 5, 4 };
constexpr const char* kNames[] = {
    "Longer body", "Fast digest", "Fangs", "Venom", "Armor scales",
    "Iridescence", "Camouflage", "Heat pits", "Tremor sense",
    "Swim", "Climb", "Burrow",
};

float dist2(float ax, float az, float bx, float bz)
{
    const float dx = ax - bx;
    const float dz = az - bz;
    return dx * dx + dz * dz;
}

} // namespace

const char* upgradeName(Upgrade id)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= static_cast<int>(Upgrade::Count)) {
        return "Unknown";
    }
    return kNames[i];
}

int upgradeCost(Upgrade id)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= static_cast<int>(Upgrade::Count)) {
        return 99;
    }
    return kCosts[i];
}

int upgradeTier(Upgrade id)
{
    switch (id) {
    case Upgrade::Swim:
    case Upgrade::LongerBody:
    case Upgrade::Iridescence:
    case Upgrade::Armor:
    case Upgrade::Fangs:
        return 0;
    default:
        return 1;
    }
}

Run::Run(unsigned seed)
    : seed_(seed == 0 ? 1u : seed)
    , jungle_(seed_)
{
    resetRun();
    bank_ = 0;
    extracted_ = 0;
    owned_.fill(false);
    high_.fill(0);
}

void Run::spawnWorld()
{
    std::mt19937 rng(seed_);
    std::uniform_real_distribution<float> spread(-32.f, 32.f);
    prey_.clear();
    prey_.reserve(18);
    int guard = 0;
    while (static_cast<int>(prey_.size()) < 16 && guard < 200) {
        ++guard;
        const float x = spread(rng);
        const float z = spread(rng);
        if (jungle_.inRiver(x, z)) {
            continue;
        }
        if (dist2(x, z, jungle_.nest().x, jungle_.nest().z) < 16.f) {
            continue;
        }
        Prey prey;
        prey.x = x;
        prey.z = z;
        prey.kind = static_cast<int>(prey_.size() % 4);
        prey.biomass = 1 + prey.kind;
        prey.alive = true;
        prey_.push_back(prey);
    }
    rival_ = Mover { -20.f, 8.f, 0.4f, 4.f };
    ants_ = Mover { 22.f, 20.f, 0.f, 1.f };
    antRadius_ = 2.6f;
}

void Run::resetRun()
{
    const Vec2 nest = jungle_.nest();
    snake_.reset(nest.x, nest.z, 0.f);
    clock_ = kDay * 0.35f;
    score_ = 0;
    carried_ = 0;
    hp_ = 5;
    dead_ = false;
    armorReady_ = true;
    burrowCharges_ = owned(Upgrade::Burrow) ? 3 : 0;
    iframes_ = 0.f;
    lungeCd_ = 0.f;
    venom_ = 0.f;
    ripple_ = 0.f;
    telegraph_ = 0.f;
    attackCooldown_ = 2.5f;
    lastCurrentX_ = 0.f;
    hurtCd_ = 0.f;
    skipMotion_ = false;
    spawnWorld();
}

float Run::timeOfDay() const
{
    const float wrapped = std::fmod(clock_, kDay);
    return wrapped < 0.f ? wrapped + 1.f : wrapped / kDay;
}

int Run::tier() const
{
    return extracted_ / 4;
}

bool Run::owned(Upgrade id) const
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= static_cast<int>(Upgrade::Count)) {
        return false;
    }
    return owned_[static_cast<std::size_t>(i)];
}

bool Run::nearNest() const
{
    const Vec2 nest = jungle_.nest();
    return dist2(snake_.x(), snake_.z(), nest.x, nest.z) < 2.2f * 2.2f;
}

float Run::speedMul() const
{
    float mul = owned(Upgrade::Iridescence) ? 1.28f : 1.f;
    const float tod = timeOfDay();
    if (tod > 0.72f && tod < 0.95f) {
        mul *= 0.86f;
    }
    return mul;
}

bool Run::canBuy(Upgrade id) const
{
    if (owned(id) || dead_) {
        return false;
    }
    if (tier() < upgradeTier(id)) {
        return false;
    }
    if (!nearNest()) {
        return false;
    }
    return carried_ + bank_ >= upgradeCost(id);
}

bool Run::buy(Upgrade id)
{
    if (!canBuy(id)) {
        return false;
    }
    int left = upgradeCost(id);
    const int fromCarried = std::min(carried_, left);
    carried_ -= fromCarried;
    left -= fromCarried;
    bank_ -= left;
    owned_[static_cast<std::size_t>(id)] = true;
    if (id == Upgrade::Burrow) {
        burrowCharges_ = 3;
    }
    if (id == Upgrade::Armor) {
        armorReady_ = true;
    }
    return true;
}

bool Run::extract()
{
    if (dead_ || !nearNest() || carried_ <= 0) {
        return false;
    }
    bank_ += carried_;
    extracted_ += carried_;
    score_ += carried_;
    carried_ = 0;
    armorReady_ = true;
    return true;
}

void Run::kill()
{
    if (!dead_) {
        // Record before zeroing carried. score_ already includes eats.
        int ranked = score_;
        for (int& slot : high_) {
            if (ranked > slot) {
                std::swap(ranked, slot);
            }
        }
    }
    dead_ = true;
    carried_ = 0;
    hp_ = 0;
}

void Run::hurt(int amount)
{
    if (dead_ || amount <= 0 || iframes_ > 0.f) {
        return;
    }
    if (owned(Upgrade::Armor) && armorReady_) {
        armorReady_ = false;
        iframes_ = 0.35f;
        return;
    }
    hp_ -= amount;
    iframes_ = 0.45f;
    if (hp_ <= 0) {
        kill();
    }
}

void Run::debugSetPose(float x, float z, float yaw)
{
    snake_.setPose(x, z, yaw);
    skipMotion_ = false;
}

void Run::debugAddBiomass(int amount)
{
    carried_ += std::max(0, amount);
}

void Run::debugSpawnPrey(float x, float z, int kind)
{
    Prey prey;
    prey.x = x;
    prey.z = z;
    prey.kind = kind;
    prey.biomass = 1 + std::abs(kind % 4);
    prey.alive = true;
    prey_.push_back(prey);
}

void Run::debugForceSelfOverlap()
{
    snake_.forceOverlap();
    skipMotion_ = true;
}

void Run::tickHornbill(float dt)
{
    if (telegraph_ > 0.f) {
        telegraph_ -= dt;
        if (telegraph_ <= 0.f) {
            telegraph_ = 0.f;
            if (dist2(snake_.x(), snake_.z(), strikeX_, strikeZ_) < 1.6f * 1.6f) {
                hurt(1);
            }
        }
        return;
    }
    const float scale = owned(Upgrade::Camouflage) ? 1.55f : 1.f;
    attackCooldown_ -= dt / scale;
    if (attackCooldown_ <= 0.f) {
        telegraph_ = 1.15f;
        strikeX_ = snake_.x();
        strikeZ_ = snake_.z();
        attackCooldown_ = 14.f;
    }
}

void Run::tickEcology(float dt)
{
    rival_.yaw += dt * 0.4f;
    rival_.x += std::sin(rival_.yaw) * 1.1f * dt;
    rival_.z += -std::cos(rival_.yaw) * 1.1f * dt;
    if (venom_ > 0.f && dist2(snake_.x(), snake_.z(), rival_.x, rival_.z) < 1.4f * 1.4f) {
        rival_.hp -= dt * 2.f;
    }
    if (rival_.hp > 0.f && dist2(snake_.x(), snake_.z(), rival_.x, rival_.z) < 0.55f * 0.55f) {
        hurt(1);
    }

    ants_.x += std::sin(clock_ * 0.35f) * 0.8f * dt;
    ants_.z += std::cos(clock_ * 0.27f) * 0.8f * dt;
    if (dist2(snake_.x(), snake_.z(), ants_.x, ants_.z) < antRadius_ * antRadius_) {
        hurtCd_ -= dt;
        if (hurtCd_ <= 0.f) {
            hurt(1);
            hurtCd_ = 0.85f;
        }
    }

    if (jungle_.inThorns(snake_.x(), snake_.z())) {
        hurt(1);
    }

    for (Prey& prey : prey_) {
        if (!prey.alive) {
            continue;
        }
        if (dist2(snake_.x(), snake_.z(), prey.x, prey.z) < 0.48f * 0.48f) {
            prey.alive = false;
            int gain = prey.biomass;
            if (owned(Upgrade::LongerBody)) {
                gain += 1;
            }
            carried_ += gain;
            score_ += gain;
            snake_.grow(owned(Upgrade::LongerBody) ? 4 : 2);
            ripple_ = 0.01f;
            if (owned(Upgrade::FastDigest) && hp_ < 5) {
                hp_ += 1;
            }
        }
    }
}

void Run::tick(float dt, const Intent& intent)
{
    if (dead_) {
        return;
    }
    dt = std::clamp(dt, 0.f, 0.05f);
    if (dt <= 0.f) {
        return;
    }
    clock_ += dt;
    if (iframes_ > 0.f) {
        iframes_ -= dt;
    }
    if (lungeCd_ > 0.f) {
        lungeCd_ -= dt;
    }
    if (venom_ > 0.f) {
        venom_ -= dt;
    }
    if (ripple_ > 0.f) {
        ripple_ += dt * 1.35f;
        if (ripple_ > 1.25f) {
            ripple_ = 0.f;
        }
    }

    const float prevX = snake_.x();
    const float prevZ = snake_.z();

    if (!skipMotion_) {
        snake_.integrate(dt, intent.throttle, intent.steer, speedMul());
        if (intent.lunge && lungeCd_ <= 0.f) {
            const float dash = owned(Upgrade::Fangs) ? 1.35f : 0.45f;
            snake_.nudge(std::sin(snake_.yaw()) * dash, -std::cos(snake_.yaw()) * dash);
            lungeCd_ = 0.85f;
            if (owned(Upgrade::Venom)) {
                venom_ = 0.7f;
            }
        }
        if (intent.burrow && owned(Upgrade::Burrow) && burrowCharges_ > 0 && iframes_ <= 0.f) {
            iframes_ = 0.55f;
            --burrowCharges_;
        }

        lastCurrentX_ = 0.f;
        if (jungle_.inRiver(snake_.x(), snake_.z()) && !owned(Upgrade::Swim) && iframes_ <= 0.f) {
            lastCurrentX_ = 2.6f;
            snake_.nudge(lastCurrentX_ * dt, 0.f);
        }

        const float limit = Jungle::kHalf - 1.f;
        const float cx = std::clamp(snake_.x(), -limit, limit);
        const float cz = std::clamp(snake_.z(), -limit, limit);
        if (cx != snake_.x() || cz != snake_.z()) {
            snake_.place(cx, cz);
        }

        if (jungle_.onVine(snake_.x(), snake_.z()) && !owned(Upgrade::Climb) && iframes_ <= 0.f) {
            snake_.place(prevX, prevZ);
        }
    } else {
        skipMotion_ = false;
        lastCurrentX_ = 0.f;
    }

    snake_.record();
    if (snake_.hitSelf()) {
        kill();
        return;
    }

    tickEcology(dt);
    tickHornbill(dt);

    if (intent.interact) {
        extract();
    }
}

bool Run::saveTo(const std::string& dir) const
{
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        return false;
    }
    const std::filesystem::path path = std::filesystem::path(dir) / "nest.json";
    std::ofstream out(path);
    if (!out) {
        return false;
    }
    out << "{\n";
    out << "  \"version\": 1,\n";
    out << "  \"tier\": " << tier() << ",\n";
    out << "  \"extracted\": " << extracted_ << ",\n";
    out << "  \"bank\": " << bank_ << ",\n";
    out << "  \"score\": " << score_ << ",\n";
    out << "  \"owned\": [";
    for (int i = 0; i < static_cast<int>(Upgrade::Count); ++i) {
        if (i) {
            out << ", ";
        }
        out << (owned_[static_cast<std::size_t>(i)] ? 1 : 0);
    }
    out << "],\n";
    out << "  \"high\": [";
    for (int i = 0; i < 5; ++i) {
        if (i) {
            out << ", ";
        }
        out << high_[static_cast<std::size_t>(i)];
    }
    out << "]\n}\n";
    return static_cast<bool>(out);
}

bool Run::loadFrom(const std::string& dir)
{
    const std::filesystem::path path = std::filesystem::path(dir) / "nest.json";
    std::ifstream in(path);
    if (!in) {
        return false;
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto grab = [&](const char* key, int& dest) {
        const std::string token = std::string("\"") + key + "\":";
        const auto pos = text.find(token);
        if (pos == std::string::npos) {
            return false;
        }
        dest = std::atoi(text.c_str() + pos + token.size());
        return true;
    };
    int extracted = extracted_;
    int bank = bank_;
    int score = score_;
    if (!grab("extracted", extracted) || !grab("bank", bank)) {
        return false;
    }
    grab("score", score);
    const auto ownedPos = text.find("\"owned\"");
    const auto highPos = text.find("\"high\"");
    if (ownedPos == std::string::npos || highPos == std::string::npos) {
        return false;
    }
    std::array<bool, static_cast<int>(Upgrade::Count)> ownedBits {};
    {
        const auto start = text.find('[', ownedPos);
        int value = 0;
        int index = 0;
        bool inNum = false;
        for (std::size_t i = start; i < text.size() && index < static_cast<int>(Upgrade::Count); ++i) {
            if (text[i] == ']') {
                if (inNum) {
                    ownedBits[static_cast<std::size_t>(index++)] = value != 0;
                }
                break;
            }
            if (text[i] >= '0' && text[i] <= '9') {
                value = text[i] - '0';
                inNum = true;
            } else if (inNum) {
                ownedBits[static_cast<std::size_t>(index++)] = value != 0;
                inNum = false;
            }
        }
    }
    std::array<int, 5> high {};
    {
        const auto start = text.find('[', highPos);
        int value = 0;
        int index = 0;
        bool inNum = false;
        int sign = 1;
        for (std::size_t i = start; i < text.size() && index < 5; ++i) {
            if (text[i] == ']') {
                if (inNum) {
                    high[static_cast<std::size_t>(index++)] = sign * value;
                }
                break;
            }
            if (text[i] == '-') {
                sign = -1;
            } else if (text[i] >= '0' && text[i] <= '9') {
                value = value * 10 + (text[i] - '0');
                inNum = true;
            } else if (inNum) {
                high[static_cast<std::size_t>(index++)] = sign * value;
                value = 0;
                sign = 1;
                inNum = false;
            }
        }
    }
    extracted_ = extracted;
    bank_ = bank;
    score_ = score;
    owned_ = ownedBits;
    high_ = high;
    if (owned(Upgrade::Burrow) && burrowCharges_ == 0) {
        burrowCharges_ = 3;
    }
    return true;
}

} // namespace snakecraft
