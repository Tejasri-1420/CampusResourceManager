// backend/include/database/Database.hpp
//
// One open SQLite connection (RAII: opened in the constructor, closed in the
// destructor). The server creates exactly one Database in main() and every
// repository holds a reference to it.
//
// THREADS: Crow answers requests on several threads at once, but a SQLite
// transaction belongs to the whole connection. If thread A began a
// transaction and thread B ran a query in the middle of it, B's query would
// silently become part of A's transaction. So every repository method and
// every Transaction takes `lock()` first: one thread uses the connection at
// a time. The mutex is RECURSIVE, so a thread that already holds it (inside
// a Transaction) can call repository methods that lock it again.
#pragma once

#include <mutex>
#include <string>

#include "database/Statement.hpp"

namespace crm::database {

class Transaction;

class Database {
public:
    // path: a file name (parent folders are created) or ":memory:" for a
    // temporary in-memory database (used by the tests).
    explicit Database(const std::string& path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Hold the returned lock while using the connection. [[nodiscard]]: the
    // compiler warns if the result is thrown away (which would unlock at once).
    [[nodiscard]] std::unique_lock<std::recursive_mutex> lock() {
        return std::unique_lock<std::recursive_mutex>(mutex_);
    }

    Statement prepare(const std::string& sql);
    void execute(const std::string& sql);  // one or more statements, no results

    long long lastInsertId();
    int changes();  // rows changed by the last INSERT/UPDATE/DELETE

    int schemaVersion();  // PRAGMA user_version
    const std::string& path() const noexcept { return path_; }

private:
    friend class Transaction;  // Transaction updates savepointDepth_

    std::string path_;
    sqlite3* handle_ = nullptr;
    std::recursive_mutex mutex_;
    int savepointDepth_ = 0;
};

}  // namespace crm::database
