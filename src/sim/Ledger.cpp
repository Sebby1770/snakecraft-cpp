#include "sim/Ledger.hpp"

#include <filesystem>

#if SNAKECRAFT_HAS_SQLITE
#include <sqlite3.h>
#endif

namespace snakecraft {

struct Ledger::Db {
#if SNAKECRAFT_HAS_SQLITE
    sqlite3* handle = nullptr;
#endif
};

Ledger::Ledger(std::string path)
    : db_(new Db)
{
#if SNAKECRAFT_HAS_SQLITE
    if (path.empty()) {
        return;
    }
    const std::filesystem::path file(path);
    const std::filesystem::path parent = file.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
    }
    if (sqlite3_open(path.c_str(), &db_->handle) != SQLITE_OK) {
        if (db_->handle != nullptr) {
            sqlite3_close(db_->handle);
            db_->handle = nullptr;
        }
        return;
    }
    char* error = nullptr;
    const char* sql =
        "CREATE TABLE IF NOT EXISTS runs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "seed INTEGER NOT NULL,"
        "score INTEGER NOT NULL,"
        "tier INTEGER NOT NULL,"
        "owned_mask INTEGER NOT NULL,"
        "cause TEXT NOT NULL);";
    if (sqlite3_exec(db_->handle, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        sqlite3_free(error);
        sqlite3_close(db_->handle);
        db_->handle = nullptr;
    }
#else
    (void)path;
#endif
}

Ledger::~Ledger()
{
#if SNAKECRAFT_HAS_SQLITE
    if (db_ != nullptr && db_->handle != nullptr) {
        sqlite3_close(db_->handle);
    }
#endif
    delete db_;
}

void Ledger::record(unsigned seed, int score, int tier, unsigned ownedMask, const char* cause)
{
#if SNAKECRAFT_HAS_SQLITE
    if (db_ == nullptr || db_->handle == nullptr || cause == nullptr) {
        return;
    }
    const char* sql = "INSERT INTO runs (seed, score, tier, owned_mask, cause) VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db_->handle, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return;
    }
    sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(seed));
    sqlite3_bind_int(statement, 2, score);
    sqlite3_bind_int(statement, 3, tier);
    sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(ownedMask));
    sqlite3_bind_text(statement, 5, cause, -1, SQLITE_TRANSIENT);
    sqlite3_step(statement);
    sqlite3_finalize(statement);
#else
    (void)seed;
    (void)score;
    (void)tier;
    (void)ownedMask;
    (void)cause;
#endif
}

int Ledger::bestScore() const
{
#if SNAKECRAFT_HAS_SQLITE
    if (db_ == nullptr || db_->handle == nullptr) {
        return 0;
    }
    const char* sql = "SELECT COALESCE(MAX(score), 0) FROM runs;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db_->handle, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return 0;
    }
    int best = 0;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        best = sqlite3_column_int(statement, 0);
    }
    sqlite3_finalize(statement);
    return best;
#else
    return 0;
#endif
}

int Ledger::count() const
{
#if SNAKECRAFT_HAS_SQLITE
    if (db_ == nullptr || db_->handle == nullptr) {
        return 0;
    }
    const char* sql = "SELECT COUNT(*) FROM runs;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db_->handle, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return 0;
    }
    int rows = 0;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        rows = sqlite3_column_int(statement, 0);
    }
    sqlite3_finalize(statement);
    return rows;
#else
    return 0;
#endif
}

} // namespace snakecraft
