// backend/src/database/Statement.cpp
#include "database/Statement.hpp"

#include <sqlite3.h>

#include <utility>

#include "exceptions/AppException.hpp"

namespace crm::database {

namespace detail {

void throwSqliteError(int resultCode, const std::string& message) {
    // The low 8 bits hold the primary code; the rest is the "extended" detail.
    if ((resultCode & 0xFF) == SQLITE_CONSTRAINT) {
        throw exceptions::ConstraintViolationException(message, resultCode);
    }
    throw exceptions::DatabaseException("SQLite error: " + message, resultCode);
}

}  // namespace detail

Statement::Statement(sqlite3* db, const std::string& sql) : db_(db) {
    const int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr);
    if (rc != SQLITE_OK) {
        detail::throwSqliteError(rc, std::string(sqlite3_errmsg(db_)) + " [in: " + sql + "]");
    }
}

Statement::~Statement() {
    if (stmt_ != nullptr) sqlite3_finalize(stmt_);
}

Statement::Statement(Statement&& other) noexcept
    : db_(other.db_), stmt_(std::exchange(other.stmt_, nullptr)) {}  // other no longer owns it

Statement& Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {  // self-move check uses the `this` pointer
        if (stmt_ != nullptr) sqlite3_finalize(stmt_);
        db_ = other.db_;
        stmt_ = std::exchange(other.stmt_, nullptr);
    }
    return *this;
}

namespace {
void checkBind(sqlite3* db, int rc) {
    if (rc != SQLITE_OK) detail::throwSqliteError(rc, sqlite3_errmsg(db));
}
}  // namespace

Statement& Statement::bind(int index, int value) {
    checkBind(db_, sqlite3_bind_int(stmt_, index, value));
    return *this;
}

Statement& Statement::bind(int index, long long value) {
    checkBind(db_, sqlite3_bind_int64(stmt_, index, value));
    return *this;
}

Statement& Statement::bind(int index, double value) {
    checkBind(db_, sqlite3_bind_double(stmt_, index, value));
    return *this;
}

Statement& Statement::bind(int index, bool value) { return bind(index, value ? 1 : 0); }

Statement& Statement::bind(int index, const std::string& value) {
    // SQLITE_TRANSIENT: SQLite makes its own copy, so `value` may be destroyed afterwards.
    checkBind(db_, sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()),
                                     SQLITE_TRANSIENT));
    return *this;
}

Statement& Statement::bind(int index, const char* value) {
    return value == nullptr ? bind(index, nullptr) : bind(index, std::string(value));
}

Statement& Statement::bind(int index, std::nullptr_t) {
    checkBind(db_, sqlite3_bind_null(stmt_, index));
    return *this;
}

bool Statement::step() {
    const int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    detail::throwSqliteError(rc, sqlite3_errmsg(db_));
}

void Statement::run() {
    while (step()) {
    }
}

void Statement::reset() {
    sqlite3_reset(stmt_);
    sqlite3_clear_bindings(stmt_);
}

bool Statement::isNull(int column) const {
    return sqlite3_column_type(stmt_, column) == SQLITE_NULL;
}

int Statement::columnInt(int column) const { return sqlite3_column_int(stmt_, column); }

long long Statement::columnInt64(int column) const { return sqlite3_column_int64(stmt_, column); }

double Statement::columnDouble(int column) const { return sqlite3_column_double(stmt_, column); }

std::string Statement::columnText(int column) const {
    const unsigned char* text = sqlite3_column_text(stmt_, column);
    if (text == nullptr) return {};
    // SQLite returns `const unsigned char*`; std::string needs `const char*`.
    // reinterpret_cast re-reads the same bytes as a different pointer type.
    return std::string(reinterpret_cast<const char*>(text),
                       static_cast<std::size_t>(sqlite3_column_bytes(stmt_, column)));
}

std::optional<long long> Statement::columnOptionalInt64(int column) const {
    if (isNull(column)) return std::nullopt;
    return columnInt64(column);
}

std::optional<std::string> Statement::columnOptionalText(int column) const {
    if (isNull(column)) return std::nullopt;
    return columnText(column);
}

}  // namespace crm::database
