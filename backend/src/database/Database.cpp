// backend/src/database/Database.cpp
#include "database/Database.hpp"

#include <sqlite3.h>

#include <filesystem>

#include "exceptions/AppException.hpp"

namespace crm::database {

namespace fs = std::filesystem;

Database::Database(const std::string& path) : path_(path) {
    if (path_ != ":memory:") {
        const fs::path file = fs::u8path(path_);
        if (file.has_parent_path()) fs::create_directories(file.parent_path());
    }

    const int rc = sqlite3_open_v2(path_.c_str(), &handle_,
                                   SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                       SQLITE_OPEN_FULLMUTEX,
                                   nullptr);
    if (rc != SQLITE_OK) {
        const std::string reason = handle_ ? sqlite3_errmsg(handle_) : "out of memory";
        sqlite3_close(handle_);
        handle_ = nullptr;
        throw exceptions::DatabaseException("Cannot open database '" + path_ + "': " + reason, rc);
    }
    sqlite3_extended_result_codes(handle_, 1);  // detailed codes, e.g. CONSTRAINT_UNIQUE

    // If the constructor throws, the destructor will NOT run, because the
    // object was never fully built. So we must close the handle ourselves
    // here, then RETHROW the same exception with `throw;`.
    try {
        execute("PRAGMA foreign_keys = ON;");    // enforce REFERENCES clauses
        execute("PRAGMA busy_timeout = 5000;");  // wait up to 5 s if the file is busy
        if (path_ != ":memory:") {
            execute("PRAGMA journal_mode = WAL;");    // readers don't block writers
            execute("PRAGMA synchronous = NORMAL;");  // safe with WAL, much faster
        }
        Statement check = prepare("PRAGMA foreign_keys;");
        if (!check.step() || check.columnInt(0) != 1) {
            throw exceptions::DatabaseException("Foreign keys could not be enabled");
        }
    } catch (...) {
        sqlite3_close(handle_);
        handle_ = nullptr;
        throw;
    }
}

Database::~Database() {
    // sqlite3_close_v2 closes once all statements are finalized; ours always
    // are, because every Statement object finalizes itself.
    if (handle_ != nullptr) sqlite3_close_v2(handle_);
}

Statement Database::prepare(const std::string& sql) {
    auto guard = lock();
    return Statement(handle_, sql);
}

void Database::execute(const std::string& sql) {
    auto guard = lock();
    char* errorText = nullptr;
    const int rc = sqlite3_exec(handle_, sql.c_str(), nullptr, nullptr, &errorText);
    if (rc != SQLITE_OK) {
        const std::string message = errorText ? errorText : sqlite3_errmsg(handle_);
        sqlite3_free(errorText);  // SQLite allocated it; SQLite must free it
        detail::throwSqliteError(rc, message);
    }
}

long long Database::lastInsertId() {
    auto guard = lock();
    return sqlite3_last_insert_rowid(handle_);
}

int Database::changes() {
    auto guard = lock();
    return sqlite3_changes(handle_);
}

int Database::schemaVersion() {
    auto guard = lock();
    Statement statement = prepare("PRAGMA user_version;");
    return statement.step() ? statement.columnInt(0) : 0;
}

}  // namespace crm::database
