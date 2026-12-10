// backend/src/database/DatabaseInitializer.cpp
#include "database/DatabaseInitializer.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include "database/Transaction.hpp"
#include "exceptions/AppException.hpp"

namespace crm::database {

namespace fs = std::filesystem;

std::string readTextFile(const fs::path& path) {
    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open file: " + path.u8string());
    std::ostringstream contents;
    contents << in.rdbuf();  // copy the whole file through the stream buffer
    return contents.str();
}

InitializationResult initializeDatabase(Database& db, const fs::path& scriptsDir,
                                        bool loadSeedData) {
    auto guard = db.lock();
    InitializationResult result;
    const int version = db.schemaVersion();

    if (version > kCurrentSchemaVersion) {
        throw exceptions::DatabaseException(
            "Database schema version " + std::to_string(version) +
            " is newer than this program supports (" + std::to_string(kCurrentSchemaVersion) + ")");
    }

    if (version == 0) {
        // Read the files BEFORE starting the transaction, so a missing file
        // fails fast without touching the database.
        const std::string schemaSql = readTextFile(scriptsDir / "schema.sql");
        const std::string seedSql = loadSeedData ? readTextFile(scriptsDir / "seed.sql") : "";

        Transaction transaction(db);
        db.execute(schemaSql);
        if (loadSeedData) db.execute(seedSql);
        if (db.schemaVersion() != kCurrentSchemaVersion) {
            throw exceptions::DatabaseException("schema.sql did not set PRAGMA user_version = " +
                                                std::to_string(kCurrentSchemaVersion));
        }
        transaction.commit();
        result.createdSchema = true;
        result.loadedSeedData = loadSeedData;
    }

    result.schemaVersion = db.schemaVersion();
    return result;
}

}  // namespace crm::database
