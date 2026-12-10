#pragma once
// A small wrapper around the SQLite C library.
//
// RAII (Unit I: constructors and destructors): the constructor opens the
// database file and the destructor closes it, so we can never forget.
#include <map>
#include <mutex>
#include <string>
#include <vector>

struct sqlite3;  // declared here, defined inside sqlite3.h

namespace labops {

// One result row: column name -> value as text
using Row = std::map<std::string, std::string>;

class Database {
public:
    explicit Database(const std::string& path);  // ":memory:" = a temporary database in RAM
    ~Database();

    // A Database owns a connection, so copying it makes no sense.
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void runScript(const std::string& sql);  // several statements, no parameters

    // "?" in the SQL is replaced by the matching parameter. Parameters are
    // never pasted into the SQL text, which prevents SQL injection.
    std::vector<Row> query(const std::string& sql, const std::vector<std::string>& params = {});
    long long execute(const std::string& sql, const std::vector<std::string>& params = {});  // returns new row id

private:
    std::vector<Row> run(const std::string& sql, const std::vector<std::string>& params);

    sqlite3* db_ = nullptr;
    std::mutex mutex_;  // the web server uses several threads; one query at a time
};

int toInt(const std::string& text);  // "42" -> 42 (throws ValidationError)

}  // namespace labops
