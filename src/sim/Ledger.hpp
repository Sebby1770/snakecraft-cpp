#pragma once

#include <string>

namespace snakecraft {

// Local run log at ~/.snakecraft/runs.sqlite. Nest progress stays in nest.json.
// When SQLite is missing at configure time, record is a no-op and bestScore is 0.
class Ledger {
public:
    explicit Ledger(std::string path);
    ~Ledger();
    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;

    void record(unsigned seed, int score, int tier, unsigned ownedMask, const char* cause);
    [[nodiscard]] int bestScore() const;
    [[nodiscard]] int count() const;

private:
    struct Db;
    Db* db_ = nullptr;
};

} // namespace snakecraft
