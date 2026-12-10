// backend/src/main.cpp
//
// Program entry point. It only WIRES things together:
//   1. read the configuration (environment variables)
//   2. open the database and create the tables on first start
//   3. build the ApplicationContext (repositories + services)
//   4. optional first-run setup (demo passwords, first admin account)
//   5. register the HTTP routes and start the Crow server
// All real work happens in crm_core (business logic) and crm_api (routes).
#include <filesystem>
#include <iostream>

#include "core/AppConfig.hpp"
#include "core/ApplicationContext.hpp"
#include "database/Database.hpp"
#include "database/DatabaseInitializer.hpp"
#include "routes/Routes.hpp"

int main() {
    try {
        const auto config = crm::core::AppConfig::fromEnvironment();

        // ---- database (RAII: closed automatically when main() returns)
        crm::database::Database db(config.databasePath());
        const auto init =
            crm::database::initializeDatabase(db, config.scriptsDir(), config.seedDemoData());
        std::cout << "Database        : " << db.path() << " (schema v" << init.schemaVersion
                  << (init.createdSchema ? ", newly created" : "")
                  << (init.loadedSeedData ? ", demo data loaded" : "") << ")\n";

        // ---- business logic
        crm::core::SecuritySettings security;
        security.sessionLifetime = std::chrono::hours(config.sessionHours());
        crm::core::ApplicationContext context(db, security);

        // ---- optional first-run setup (passwords are never printed)
        if (config.demoPassword()) {
            const int updated = context.auth.setDemoPasswords(*config.demoPassword());
            std::cout << "Demo passwords  : set for " << updated << " account(s)\n";
        }
        if (config.adminEmail() && config.adminPassword()) {
            if (context.auth.ensureAdminAccount(*config.adminEmail(), *config.adminPassword())) {
                std::cout << "Admin account   : created for " << *config.adminEmail() << '\n';
            }
        }

        // ---- HTTP server
        crm::routes::HttpApp app;
        app.loglevel(crow::LogLevel::Info);
        crm::routes::RouteSettings routeSettings;
        routeSettings.frontendDir = config.frontendDir();
        routeSettings.secureCookies = config.secureCookies();
        routeSettings.sessionLifetime = security.sessionLifetime;
        // data/logs -> data/reports (next to the log folder)
        routeSettings.reportsDir = (std::filesystem::path(config.logDir()).parent_path() / "reports").u8string();
        crm::routes::registerAllRoutes(app, context, routeSettings);

        std::cout << "Frontend folder : " << config.frontendDir() << '\n'
                  << "Open in browser : http://localhost:" << config.port() << "/\n";
        app.port(config.port()).concurrency(config.threads()).run();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}
