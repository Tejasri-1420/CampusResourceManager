// backend/src/main.cpp
//
// Entry point. Starts a Crow web server that:
//   * opens the SQLite database (creating the tables on first start)
//   * answers GET /api/health with JSON (proves C++ -> HTTP -> browser works)
//   * serves the HTML/CSS/JS files in the frontend/ folder
// Phase 4 registers the real REST routes from backend/src/routes/.
#include <crow.h>
#include <sqlite3.h>

#include <filesystem>
#include <iostream>
#include <string>

#include "core/AppConfig.hpp"
#include "database/Database.hpp"
#include "database/DatabaseInitializer.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "repositories/UserRepository.hpp"

namespace fs = std::filesystem;

namespace {

// Sends a JSON error with a consistent shape: { "error": { "message": ... } }
crow::response jsonError(int status, const std::string& message) {
    crow::json::wvalue body;
    body["error"]["message"] = message;
    crow::response res(status, body);
    res.set_header("Content-Type", "application/json");
    return res;
}

// Serves one file from the frontend folder. The requested path is resolved
// and checked so that a URL like "/../../secret.txt" cannot escape the
// frontend folder (a "path traversal" attack).
void serveFrontendFile(crow::response& res, const fs::path& frontendRoot,
                       const std::string& relativePath) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(frontendRoot, ec);
    const fs::path target = fs::weakly_canonical(root / fs::u8path(relativePath), ec);

    const auto rootText = root.generic_u8string();
    const auto targetText = target.generic_u8string();
    const bool insideRoot = !ec && targetText.compare(0, rootText.size(), rootText) == 0;

    if (!insideRoot || !fs::is_regular_file(target, ec)) {
        res = jsonError(404, "Not found");
        res.end();
        return;
    }
    // Sets the body and the correct Content-Type (text/html, text/css, ...).
    res.set_static_file_info_unsafe(target.u8string());
    res.end();
}

}  // namespace

int main() {
    try {
        const auto config = crm::core::AppConfig::fromEnvironment();

        // ---- database: one connection for the whole program (RAII: closed
        // automatically when main() returns).
        crm::database::Database db(config.databasePath());
        const auto init =
            crm::database::initializeDatabase(db, config.scriptsDir(), config.seedDemoData());
        std::cout << "Database        : " << db.path() << " (schema v" << init.schemaVersion
                  << (init.createdSchema ? ", newly created" : "")
                  << (init.loadedSeedData ? ", demo data loaded" : "") << ")\n";

        crm::repositories::UserRepository users(db);
        crm::repositories::LabRepository labs(db);
        crm::repositories::EquipmentRepository equipment(db);

        crow::SimpleApp app;
        app.loglevel(crow::LogLevel::Info);

        CROW_ROUTE(app, "/api/health").methods(crow::HTTPMethod::GET)([&] {
            crow::json::wvalue body;
            body["status"] = "ok";
            body["service"] = "Campus Resource & Lab Operations Manager";
            body["version"] = CRM_VERSION;
            body["sqliteVersion"] = sqlite3_libversion();
            body["cppStandard"] = static_cast<std::int64_t>(__cplusplus);
            body["database"]["schemaVersion"] = db.schemaVersion();
            body["database"]["users"] = static_cast<std::int64_t>(users.count());
            body["database"]["labs"] = static_cast<std::int64_t>(labs.count());
            body["database"]["equipment"] = static_cast<std::int64_t>(equipment.count());
            return crow::response(200, body);
        });

        // "/" -> the start page
        CROW_ROUTE(app, "/")([&config](const crow::request&, crow::response& res) {
            serveFrontendFile(res, config.frontendDir(), "pages/index.html");
        });

        // Any other path: unknown /api/... gets a JSON 404, everything else is
        // treated as a frontend file (css/app.css, js/api.js, pages/x.html ...).
        CROW_ROUTE(app, "/<path>")
        ([&config](const crow::request&, crow::response& res, const std::string& path) {
            if (path.rfind("api/", 0) == 0) {
                res = jsonError(404, "Unknown API endpoint: /" + path);
                res.end();
                return;
            }
            serveFrontendFile(res, config.frontendDir(), path);
        });

        std::cout << "Frontend folder : " << config.frontendDir() << '\n'
                  << "Open in browser : http://localhost:" << config.port() << "/\n";

        app.port(config.port()).concurrency(config.threads()).run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << '\n';
        return 1;
    }
}
