// backend/tests/test_setup.cpp
//
// Phase 1 tests: prove that the toolchain, GoogleTest, our own library and
// SQLite all work together before we write any business logic.
#include <gtest/gtest.h>
#include <sqlite3.h>

#include <map>
#include <stdexcept>
#include <string>

#include "core/AppConfig.hpp"

using crm::core::AppConfig;

namespace {

// Builds a fake environment from a map, so tests never touch real env vars.
AppConfig::EnvLookup fakeEnvironment(std::map<std::string, std::string> values) {
    return [values](const std::string& name) -> std::optional<std::string> {
        auto it = values.find(name);
        if (it == values.end()) return std::nullopt;
        return it->second;
    };
}

}  // namespace

TEST(AppConfigTest, UsesDefaultsWhenEnvironmentIsEmpty) {
    const auto config = AppConfig::fromEnvironment(fakeEnvironment({}));
    EXPECT_EQ(config.port(), 8080);
    EXPECT_EQ(config.threads(), 4u);
    EXPECT_NE(config.databasePath().find("campus.db"), std::string::npos);
    EXPECT_NE(config.frontendDir().find("frontend"), std::string::npos);
}

TEST(AppConfigTest, ReadsValuesFromEnvironment) {
    const auto config = AppConfig::fromEnvironment(fakeEnvironment({
        {"CRM_PORT", "9090"}, {"CRM_THREADS", "2"}, {"CRM_DB_PATH", "test.db"}}));
    EXPECT_EQ(config.port(), 9090);
    EXPECT_EQ(config.threads(), 2u);
    EXPECT_EQ(config.databasePath(), "test.db");
}

TEST(AppConfigTest, RejectsInvalidPort) {
    EXPECT_THROW(AppConfig::fromEnvironment(fakeEnvironment({{"CRM_PORT", "abc"}})),
                 std::invalid_argument);
    EXPECT_THROW(AppConfig::fromEnvironment(fakeEnvironment({{"CRM_PORT", "70000"}})),
                 std::invalid_argument);
    EXPECT_THROW(AppConfig::fromEnvironment(fakeEnvironment({{"CRM_PORT", "80x"}})),
                 std::invalid_argument);
}

TEST(AppConfigTest, ReadsDatabaseScriptSettings) {
    const auto defaults = AppConfig::fromEnvironment(fakeEnvironment({}));
    EXPECT_FALSE(defaults.seedDemoData());
    EXPECT_NE(defaults.scriptsDir().find("database"), std::string::npos);

    const auto seeded = AppConfig::fromEnvironment(fakeEnvironment({{"CRM_SEED_DEMO", "1"}}));
    EXPECT_TRUE(seeded.seedDemoData());
    EXPECT_THROW(AppConfig::fromEnvironment(fakeEnvironment({{"CRM_SEED_DEMO", "maybe"}})),
                 std::invalid_argument);
}

// Smoke test for SQLite: in-memory database, a foreign key, insert & select.
TEST(SqliteSmokeTest, InMemoryDatabaseEnforcesForeignKeys) {
    sqlite3* db = nullptr;
    ASSERT_EQ(sqlite3_open(":memory:", &db), SQLITE_OK);

    const char* schema =
        "CREATE TABLE labs (id INTEGER PRIMARY KEY, name TEXT NOT NULL);"
        "CREATE TABLE equipment (id INTEGER PRIMARY KEY,"
        "  lab_id INTEGER NOT NULL REFERENCES labs(id));"
        "INSERT INTO labs (id, name) VALUES (1, 'Networks Lab');"
        "INSERT INTO equipment (id, lab_id) VALUES (10, 1);";
    ASSERT_EQ(sqlite3_exec(db, schema, nullptr, nullptr, nullptr), SQLITE_OK);

    // lab 99 does not exist -> the foreign key must reject this row
    EXPECT_NE(sqlite3_exec(db, "INSERT INTO equipment (id, lab_id) VALUES (11, 99);",
                           nullptr, nullptr, nullptr),
              SQLITE_OK);

    sqlite3_stmt* stmt = nullptr;
    ASSERT_EQ(sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM equipment", -1, &stmt, nullptr),
              SQLITE_OK);
    ASSERT_EQ(sqlite3_step(stmt), SQLITE_ROW);
    EXPECT_EQ(sqlite3_column_int(stmt, 0), 1);
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}
