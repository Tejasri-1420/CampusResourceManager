// backend/tests/TestDatabase.hpp
//
// Test fixtures: every test gets its own brand-new in-memory database built
// from the REAL database/schema.sql (and optionally seed.sql), so the tests
// check the same schema the server uses. Nothing touches data/campus.db.
#pragma once

#include <gtest/gtest.h>

#include <filesystem>

#include "database/Database.hpp"
#include "database/DatabaseInitializer.hpp"

namespace crm::testing {

inline std::filesystem::path scriptsDir() {
    return std::filesystem::path(CRM_SOURCE_DIR) / "database";
}

// Empty tables.
class EmptyDatabaseTest : public ::testing::Test {
protected:
    void SetUp() override { database::initializeDatabase(db, scriptsDir(), false); }
    database::Database db{":memory:"};
};

// Tables filled with database/seed.sql.
class SeededDatabaseTest : public ::testing::Test {
protected:
    void SetUp() override { database::initializeDatabase(db, scriptsDir(), true); }
    database::Database db{":memory:"};
};

// Runs a COUNT(*) query, for checking what is really stored.
inline long long countRows(database::Database& db, const std::string& sql) {
    auto statement = db.prepare(sql);
    statement.step();
    return statement.columnInt64(0);
}

}  // namespace crm::testing
