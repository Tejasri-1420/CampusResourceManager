// backend/include/database/DatabaseInitializer.hpp
//
// Creates the tables on first start, using database/schema.sql.
//
// SQLite keeps a number in every database file: PRAGMA user_version.
//   0                     -> a brand new, empty file: run schema.sql (+ seed.sql)
//   kCurrentSchemaVersion -> already set up: do nothing
//   anything higher       -> made by a newer version of this program: refuse
// A future schema change would ship a "migration" script that upgrades
// version 1 -> 2, and so on.
#pragma once

#include <filesystem>
#include <string>

#include "database/Database.hpp"

namespace crm::database {

inline constexpr int kCurrentSchemaVersion = 1;

struct InitializationResult {
    bool createdSchema = false;
    bool loadedSeedData = false;
    int schemaVersion = 0;
};

// scriptsDir must contain schema.sql (and seed.sql when loadSeedData is true).
// Everything runs in one transaction: on any error nothing is created.
InitializationResult initializeDatabase(Database& db, const std::filesystem::path& scriptsDir,
                                        bool loadSeedData);

// Reads a whole text file into a string (std::ifstream + stringstream).
// Throws std::runtime_error if the file cannot be opened.
std::string readTextFile(const std::filesystem::path& path);

}  // namespace crm::database
