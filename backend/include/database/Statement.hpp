// backend/include/database/Statement.hpp
//
// A prepared SQL statement: SQL text with `?` placeholders that is compiled
// once, then given values with bind(). Values are sent SEPARATELY from the
// SQL text, so user input can never change the meaning of the query.
// This is how the project prevents SQL injection:
//
//   NEVER:  "SELECT * FROM users WHERE email = '" + email + "'"
//   ALWAYS: prepare("SELECT ... WHERE email = ?").bind(1, email)
//
// RAII: the constructor prepares (sqlite3_prepare_v2) and the destructor
// finalizes (sqlite3_finalize), so a statement can never leak, even when an
// exception is thrown half-way through a query.
#pragma once

#include <cstddef>
#include <optional>
#include <string>

// Forward declarations: the SQLite types are only used through pointers
// here, so the full <sqlite3.h> header is needed only in the .cpp files.
struct sqlite3;
struct sqlite3_stmt;

namespace crm::database {

class Statement {
public:
    ~Statement();

    // Not copyable (two objects must never finalize the same handle) but
    // MOVABLE: ownership of the handle can be handed over.
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& other) noexcept;
    Statement& operator=(Statement&& other) noexcept;

    // ---- bind(): FUNCTION OVERLOADING - one name, the value's type picks
    // the version. Parameter indexes start at 1. Each returns *this so
    // calls can be chained: stmt.bind(1, name).bind(2, quantity);
    Statement& bind(int index, int value);
    Statement& bind(int index, long long value);
    Statement& bind(int index, double value);
    Statement& bind(int index, bool value);  // stored as 0 / 1
    Statement& bind(int index, const std::string& value);
    Statement& bind(int index, const char* value);
    Statement& bind(int index, std::nullptr_t);  // SQL NULL

    // An empty optional becomes NULL (member function TEMPLATE).
    template <typename T>
    Statement& bind(int index, const std::optional<T>& value) {
        return value ? bind(index, *value) : bind(index, nullptr);
    }

    // bindAll(a, b, c) == bind(1, a).bind(2, b).bind(3, c)
    // A variadic template expanded with a C++17 fold expression.
    template <typename... Values>
    Statement& bindAll(const Values&... values) {
        int index = 0;
        (bind(++index, values), ...);
        return *this;
    }

    // Runs one step. true = a result row is ready to read; false = finished.
    bool step();
    // Runs to completion (for INSERT / UPDATE / DELETE).
    void run();
    // Makes the statement reusable with new bindings.
    void reset();

    // ---- reading the current row (column indexes start at 0)
    bool isNull(int column) const;
    int columnInt(int column) const;              // NULL -> 0
    long long columnInt64(int column) const;      // NULL -> 0
    double columnDouble(int column) const;        // NULL -> 0.0
    std::string columnText(int column) const;     // NULL -> ""
    std::optional<long long> columnOptionalInt64(int column) const;
    std::optional<std::string> columnOptionalText(int column) const;

private:
    // Only Database::prepare() may create statements (it is a friend).
    friend class Database;
    Statement(sqlite3* db, const std::string& sql);

    sqlite3* db_ = nullptr;
    sqlite3_stmt* stmt_ = nullptr;
};

namespace detail {
// Throws ConstraintViolationException for constraint errors, otherwise
// DatabaseException. [[noreturn]] tells the compiler it never returns.
[[noreturn]] void throwSqliteError(int resultCode, const std::string& message);
}  // namespace detail

}  // namespace crm::database
