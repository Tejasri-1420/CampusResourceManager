// backend/include/core/AppConfig.hpp
//
// AppConfig holds the runtime settings of the server (port, database file,
// frontend folder, ...). Values come from environment variables so that no
// path, port or secret is hard-coded in the source code.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace crm::core {

class AppConfig {
public:
    // A function that looks up one environment variable. Passing it in
    // (instead of calling std::getenv directly) lets unit tests supply fake
    // values without touching the real environment.
    using EnvLookup = std::function<std::optional<std::string>(const std::string&)>;

    // Reads CRM_PORT, CRM_DB_PATH, CRM_FRONTEND_DIR, CRM_LOG_DIR, CRM_THREADS,
    // CRM_SCRIPTS_DIR (folder with schema.sql / seed.sql) and CRM_SEED_DEMO
    // (1/true/yes or 0/false/no: load seed.sql when creating a new database).
    // Security: CRM_SESSION_HOURS (1-168, default 8), CRM_SECURE_COOKIES
    // (flag; turn on when served over HTTPS), CRM_DEMO_PASSWORD (gives every
    // login-disabled seed account this password), CRM_ADMIN_EMAIL +
    // CRM_ADMIN_PASSWORD (create the first admin if none exists).
    // Throws std::invalid_argument if a value is present but invalid.
    static AppConfig fromEnvironment(const EnvLookup& lookup = systemEnvironment);

    // Real environment lookup (wraps std::getenv).
    static std::optional<std::string> systemEnvironment(const std::string& name);

    // Constant member functions: they promise not to modify the object.
    std::uint16_t port() const noexcept { return port_; }
    const std::string& databasePath() const noexcept { return databasePath_; }
    const std::string& frontendDir() const noexcept { return frontendDir_; }
    const std::string& logDir() const noexcept { return logDir_; }
    unsigned threads() const noexcept { return threads_; }
    const std::string& scriptsDir() const noexcept { return scriptsDir_; }
    bool seedDemoData() const noexcept { return seedDemoData_; }
    unsigned sessionHours() const noexcept { return sessionHours_; }
    bool secureCookies() const noexcept { return secureCookies_; }
    const std::optional<std::string>& demoPassword() const noexcept { return demoPassword_; }
    const std::optional<std::string>& adminEmail() const noexcept { return adminEmail_; }
    const std::optional<std::string>& adminPassword() const noexcept { return adminPassword_; }

private:
    AppConfig() = default;  // only fromEnvironment() can create one

    std::uint16_t port_ = 8080;
    std::string databasePath_;
    std::string frontendDir_;
    std::string logDir_;
    unsigned threads_ = 4;
    std::string scriptsDir_;
    bool seedDemoData_ = false;
    unsigned sessionHours_ = 8;
    bool secureCookies_ = false;
    std::optional<std::string> demoPassword_;
    std::optional<std::string> adminEmail_;
    std::optional<std::string> adminPassword_;
};

}  // namespace crm::core
