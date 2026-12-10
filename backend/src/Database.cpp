#include "Database.hpp"

#include <sqlite3.h>

#include <stdexcept>

#include "Errors.hpp"

namespace labops {

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        std::string message = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw std::runtime_error("Cannot open database " + path + ": " + message);
    }
    runScript("PRAGMA foreign_keys = ON;");
}

Database::~Database() { sqlite3_close(db_); }

void Database::runScript(const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);
    char* error = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : "unknown error";
        sqlite3_free(error);
        throw std::runtime_error("SQL error: " + message);
    }
}

std::vector<Row> Database::query(const std::string& sql, const std::vector<std::string>& params) {
    std::lock_guard<std::mutex> lock(mutex_);
    return run(sql, params);
}

long long Database::execute(const std::string& sql, const std::vector<std::string>& params) {
    std::lock_guard<std::mutex> lock(mutex_);  // keep the lock until we have read the new id
    run(sql, params);
    return sqlite3_last_insert_rowid(db_);
}

// Does the real work. The caller must already hold the lock.
std::vector<Row> Database::run(const std::string& sql, const std::vector<std::string>& params) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(std::string("SQL error: ") + sqlite3_errmsg(db_));
    }
    for (size_t i = 0; i < params.size(); ++i) {
        sqlite3_bind_text(stmt, static_cast<int>(i + 1), params[i].c_str(), -1, SQLITE_TRANSIENT);
    }

    std::vector<Row> rows;
    int result;
    while ((result = sqlite3_step(stmt)) == SQLITE_ROW) {
        Row row;
        for (int c = 0; c < sqlite3_column_count(stmt); ++c) {
            const unsigned char* text = sqlite3_column_text(stmt, c);
            row[sqlite3_column_name(stmt, c)] = text ? reinterpret_cast<const char*>(text) : "";
        }
        rows.push_back(row);
    }
    std::string message = sqlite3_errmsg(db_);  // read it before finalize
    sqlite3_finalize(stmt);

    if (result != SQLITE_DONE) {
        // A broken UNIQUE rule (e.g. the same email twice) is the user's mistake, not a crash
        if (message.find("UNIQUE") != std::string::npos) throw ConflictError("That already exists");
        throw std::runtime_error("SQL error: " + message);
    }
    return rows;
}

int toInt(const std::string& text) {
    try {
        size_t used = 0;
        int value = std::stoi(text, &used);
        if (used != text.size()) throw ValidationError("Not a whole number: " + text);
        return value;
    } catch (const std::logic_error&) {  // stoi throws invalid_argument or out_of_range
        throw ValidationError("Not a whole number: " + text);
    }
}

}  // namespace labops
