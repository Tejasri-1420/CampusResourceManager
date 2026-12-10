// backend/tests/test_database.cpp
// The RAII database layer, the schema, its constraints and persistence.
#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

#include "TestDatabase.hpp"
#include "database/Transaction.hpp"
#include "exceptions/AppException.hpp"

using namespace crm::database;
using crm::exceptions::ConstraintViolationException;
using crm::exceptions::DatabaseException;
using crm::testing::countRows;
using crm::testing::EmptyDatabaseTest;
using crm::testing::SeededDatabaseTest;
namespace fs = std::filesystem;

// ------------------------------------------------------- Database/Statement

TEST(DatabaseTest, OpensInMemoryWithForeignKeysOn) {
    Database db(":memory:");
    auto statement = db.prepare("PRAGMA foreign_keys");
    ASSERT_TRUE(statement.step());
    EXPECT_EQ(statement.columnInt(0), 1);
    EXPECT_EQ(db.schemaVersion(), 0);  // nothing created yet
}

TEST(DatabaseTest, StatementOwnershipRules) {
    // Checked at compile time: a Statement can be moved but never copied.
    static_assert(!std::is_copy_constructible_v<Statement>);
    static_assert(!std::is_copy_assignable_v<Statement>);
    static_assert(std::is_move_constructible_v<Statement>);
    static_assert(!std::is_copy_constructible_v<Database>);
    SUCCEED();
}

TEST(DatabaseTest, BindOverloadsRoundTripEveryType) {
    Database db(":memory:");
    db.execute("CREATE TABLE t (i INTEGER, big INTEGER, d REAL, s TEXT, n TEXT, b INTEGER, o INTEGER)");
    auto insert = db.prepare("INSERT INTO t VALUES (?, ?, ?, ?, ?, ?, ?)");
    insert.bindAll(42, 9000000000LL, 2.5, std::string("it's \"quoted\""), nullptr, true,
                   std::optional<long long>{});  // optional -> NULL
    insert.run();

    auto select = db.prepare("SELECT i, big, d, s, n, b, o FROM t");
    ASSERT_TRUE(select.step());
    EXPECT_EQ(select.columnInt(0), 42);
    EXPECT_EQ(select.columnInt64(1), 9000000000LL);
    EXPECT_DOUBLE_EQ(select.columnDouble(2), 2.5);
    EXPECT_EQ(select.columnText(3), "it's \"quoted\"");
    EXPECT_TRUE(select.isNull(4));
    EXPECT_EQ(select.columnText(4), "");
    EXPECT_EQ(select.columnInt(5), 1);
    EXPECT_FALSE(select.columnOptionalInt64(6).has_value());
    EXPECT_FALSE(select.step());  // only one row
}

TEST(DatabaseTest, ParametersCannotInjectSql) {
    Database db(":memory:");
    db.execute("CREATE TABLE users (email TEXT)");
    db.execute("INSERT INTO users VALUES ('a@x.edu')");
    auto query = db.prepare("SELECT COUNT(*) FROM users WHERE email = ?");
    query.bind(1, "' OR '1'='1");  // a classic injection attempt is just a string
    query.step();
    EXPECT_EQ(query.columnInt(0), 0);
}

TEST(DatabaseTest, InvalidSqlThrowsDatabaseException) {
    Database db(":memory:");
    EXPECT_THROW(db.prepare("SELEC nonsense"), DatabaseException);
    EXPECT_THROW(db.execute("INSERT INTO missing_table VALUES (1)"), DatabaseException);
}

TEST(DatabaseTest, MovedStatementStillWorks) {
    Database db(":memory:");
    Statement first = db.prepare("SELECT 7");
    Statement second = std::move(first);  // ownership handed over
    ASSERT_TRUE(second.step());
    EXPECT_EQ(second.columnInt(0), 7);
}

// -------------------------------------------------------------- Transaction

class TransactionTest : public ::testing::Test {
protected:
    void SetUp() override { db.execute("CREATE TABLE t (v INTEGER NOT NULL)"); }
    long long rows() { return countRows(db, "SELECT COUNT(*) FROM t"); }
    Database db{":memory:"};
};

TEST_F(TransactionTest, CommitKeepsChanges) {
    {
        Transaction tx(db);
        db.execute("INSERT INTO t VALUES (1); INSERT INTO t VALUES (2);");
        tx.commit();
    }
    EXPECT_EQ(rows(), 2);
}

TEST_F(TransactionTest, LeavingScopeWithoutCommitRollsBack) {
    {
        Transaction tx(db);
        db.execute("INSERT INTO t VALUES (1)");
    }  // no commit() -> destructor rolls back
    EXPECT_EQ(rows(), 0);
}

TEST_F(TransactionTest, ExceptionRollsBackEverything) {
    try {
        Transaction tx(db);
        db.execute("INSERT INTO t VALUES (1)");
        db.execute("INSERT INTO t VALUES (NULL)");  // violates NOT NULL -> throws
        tx.commit();
    } catch (const ConstraintViolationException& error) {
        EXPECT_EQ(error.httpStatus(), 409);
    }
    EXPECT_EQ(rows(), 0);  // the first insert was undone too
}

TEST_F(TransactionTest, NestedTransactionRollsBackOnlyItsOwnPart) {
    {
        Transaction outer(db);
        db.execute("INSERT INTO t VALUES (1)");
        {
            Transaction inner(db);
            db.execute("INSERT INTO t VALUES (2)");
        }  // inner rolled back
        outer.commit();
    }
    EXPECT_EQ(rows(), 1);
}

TEST_F(TransactionTest, ThreadsTakingTurnsKeepEveryInsert) {
    // 4 threads x 50 transactions at the same time. The connection mutex
    // makes them take turns; without it transactions would mix together.
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([this, t] {
            for (int i = 0; i < 50; ++i) {
                Transaction tx(db);
                auto insert = db.prepare("INSERT INTO t VALUES (?)");
                insert.bind(1, t * 100 + i);
                insert.run();
                tx.commit();
            }
        });
    }
    for (auto& worker : workers) worker.join();
    EXPECT_EQ(rows(), 200);
}

// ------------------------------------------------------------------ schema

TEST_F(EmptyDatabaseTest, SchemaCreatesAllTablesAndSetsVersion) {
    EXPECT_EQ(db.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN "
                            "('users','sessions','labs','equipment','bookings','maintenance',"
                            "'notifications','audit_logs')"),
              8);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'trigger'"), 2);
    EXPECT_GE(countRows(db, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' "
                            "AND name LIKE 'idx_%'"),
              11);
}

TEST_F(EmptyDatabaseTest, InitializingTwiceDoesNothing) {
    const auto again = initializeDatabase(db, crm::testing::scriptsDir(), true);
    EXPECT_FALSE(again.createdSchema);
    EXPECT_FALSE(again.loadedSeedData);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM users"), 0);
}

TEST(DatabaseInitializerTest, MissingScriptLeavesDatabaseUntouched) {
    Database db(":memory:");
    EXPECT_THROW(initializeDatabase(db, "no/such/folder", false), std::runtime_error);
    EXPECT_EQ(db.schemaVersion(), 0);
}

TEST(DatabaseInitializerTest, RefusesNewerSchemaVersion) {
    Database db(":memory:");
    db.execute("PRAGMA user_version = 99");
    EXPECT_THROW(initializeDatabase(db, crm::testing::scriptsDir(), false), DatabaseException);
}

TEST_F(SeededDatabaseTest, SeedDataIsLoaded) {
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM users"), 9);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM labs"), 5);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM equipment"), 15);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM bookings"), 8);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM maintenance"), 4);
    // Seed accounts cannot log in until a real password is set.
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM users WHERE password_hash <> '!'"), 0);
    // SQLite's own integrity check of foreign keys finds no broken references.
    auto check = db.prepare("PRAGMA foreign_key_check");
    EXPECT_FALSE(check.step());
}

// ------------------------------------------------------------- constraints

TEST_F(SeededDatabaseTest, UniqueEmailIgnoresCase) {
    EXPECT_THROW(db.execute("INSERT INTO users (full_name, email, password_hash, role) "
                            "VALUES ('X', 'ADMIN@campus.edu', '!', 'ADMIN')"),
                 ConstraintViolationException);
}

TEST_F(SeededDatabaseTest, StudentMustHaveRollNumberAndOthersMustNot) {
    EXPECT_THROW(db.execute("INSERT INTO users (full_name, email, password_hash, role) "
                            "VALUES ('S', 's@campus.edu', '!', 'STUDENT')"),
                 ConstraintViolationException);
    EXPECT_THROW(db.execute("INSERT INTO users (full_name, email, password_hash, role, roll_number, "
                            "year_of_study) VALUES ('F', 'f@campus.edu', '!', 'FACULTY', 'X1', 1)"),
                 ConstraintViolationException);
}

TEST_F(SeededDatabaseTest, ForeignKeysBlockOrphansAndProtectReferencedRows) {
    // equipment pointing at a lab that doesn't exist
    EXPECT_THROW(db.execute("INSERT INTO equipment (asset_tag, name, category, lab_id, quantity_total) "
                            "VALUES ('X-1', 'X', 'Y', 999, 1)"),
                 ConstraintViolationException);
    // lab 3 still holds equipment -> cannot be deleted
    EXPECT_THROW(db.execute("DELETE FROM labs WHERE id = 3"), ConstraintViolationException);
    // equipment 4 has bookings -> cannot be deleted (retire it instead)
    EXPECT_THROW(db.execute("DELETE FROM equipment WHERE id = 4"), ConstraintViolationException);
}

TEST_F(SeededDatabaseTest, BookingChecksRejectBadRows) {
    const std::string prefix =
        "INSERT INTO bookings (user_id, resource_type, lab_id, equipment_id, quantity, start_time, "
        "end_time) VALUES ";
    // ends before it starts
    EXPECT_THROW(db.execute(prefix + "(6, 'LAB', 1, NULL, 1, '2026-12-01 12:00', '2026-12-01 10:00')"),
                 ConstraintViolationException);
    // both a lab and an equipment item
    EXPECT_THROW(db.execute(prefix + "(6, 'LAB', 1, 4, 1, '2026-12-01 10:00', '2026-12-01 12:00')"),
                 ConstraintViolationException);
    // lab booking with quantity 2
    EXPECT_THROW(db.execute(prefix + "(6, 'LAB', 1, NULL, 2, '2026-12-01 10:00', '2026-12-01 12:00')"),
                 ConstraintViolationException);
    // wrong date format
    EXPECT_THROW(db.execute(prefix + "(6, 'LAB', 1, NULL, 1, '01/12/2026 10:00', '2026-12-01 12:00')"),
                 ConstraintViolationException);
    // 'BOOKED' may never be stored for equipment
    EXPECT_THROW(db.execute("UPDATE equipment SET status = 'BOOKED' WHERE id = 1"),
                 ConstraintViolationException);
}

TEST_F(SeededDatabaseTest, AuditLogsAreAppendOnlyInTheDatabase) {
    EXPECT_THROW(db.execute("UPDATE audit_logs SET details = 'tampered'"),
                 ConstraintViolationException);
    EXPECT_THROW(db.execute("DELETE FROM audit_logs"), ConstraintViolationException);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM audit_logs"), 6);
}

// ------------------------------------------------------------- persistence

TEST(DatabasePersistenceTest, DataSurvivesClosingAndReopening) {
    const fs::path folder = fs::temp_directory_path() / "crm_persistence_test";
    fs::remove_all(folder);
    const std::string file = (folder / "nested" / "campus.db").u8string();  // folders created
    {
        Database db(file);
        initializeDatabase(db, crm::testing::scriptsDir(), true);
        db.execute("UPDATE labs SET capacity = 55 WHERE code = 'CSL-101'");
    }  // connection closed here
    {
        Database reopened(file);
        const auto result = initializeDatabase(reopened, crm::testing::scriptsDir(), true);
        EXPECT_FALSE(result.createdSchema);  // already set up
        EXPECT_EQ(countRows(reopened, "SELECT capacity FROM labs WHERE code = 'CSL-101'"), 55);
    }
    fs::remove_all(folder);
}
