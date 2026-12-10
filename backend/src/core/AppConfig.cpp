// backend/src/core/AppConfig.cpp
#include "core/AppConfig.hpp"

#include <cstdlib>
#include <stdexcept>

namespace crm::core {

namespace {

// Parses a whole string as an unsigned number in [minValue, maxValue].
unsigned long parseNumber(const std::string& name, const std::string& text,
                          unsigned long minValue, unsigned long maxValue) {
    std::size_t consumed = 0;
    unsigned long value = 0;
    try {
        value = std::stoul(text, &consumed);
    } catch (const std::exception&) {
        throw std::invalid_argument(name + " must be a number, got '" + text + "'");
    }
    if (consumed != text.size() || value < minValue || value > maxValue) {
        throw std::invalid_argument(name + " must be between " + std::to_string(minValue) +
                                    " and " + std::to_string(maxValue) + ", got '" + text + "'");
    }
    return value;
}

bool parseFlag(const std::string& name, const std::string& text) {
    if (text == "1" || text == "true" || text == "yes") return true;
    if (text == "0" || text == "false" || text == "no") return false;
    throw std::invalid_argument(name + " must be 1/true/yes or 0/false/no, got '" + text + "'");
}

}  // namespace

std::optional<std::string> AppConfig::systemEnvironment(const std::string& name) {
    const char* value = std::getenv(name.c_str());
    if (value == nullptr || *value == '\0') {
        return std::nullopt;
    }
    return std::string(value);
}

AppConfig AppConfig::fromEnvironment(const EnvLookup& lookup) {
    AppConfig config;
    const std::string sourceDir = CRM_SOURCE_DIR;  // set by CMake

    if (auto port = lookup("CRM_PORT")) {
        config.port_ = static_cast<std::uint16_t>(parseNumber("CRM_PORT", *port, 1, 65535));
    }
    if (auto threads = lookup("CRM_THREADS")) {
        config.threads_ = static_cast<unsigned>(parseNumber("CRM_THREADS", *threads, 1, 64));
    }
    config.databasePath_ = lookup("CRM_DB_PATH").value_or(sourceDir + "/data/campus.db");
    config.frontendDir_ = lookup("CRM_FRONTEND_DIR").value_or(sourceDir + "/frontend");
    config.logDir_ = lookup("CRM_LOG_DIR").value_or(sourceDir + "/data/logs");
    config.scriptsDir_ = lookup("CRM_SCRIPTS_DIR").value_or(sourceDir + "/database");
    if (auto seed = lookup("CRM_SEED_DEMO")) {
        config.seedDemoData_ = parseFlag("CRM_SEED_DEMO", *seed);
    }
    if (auto hours = lookup("CRM_SESSION_HOURS")) {
        config.sessionHours_ = static_cast<unsigned>(parseNumber("CRM_SESSION_HOURS", *hours, 1, 168));
    }
    if (auto secure = lookup("CRM_SECURE_COOKIES")) {
        config.secureCookies_ = parseFlag("CRM_SECURE_COOKIES", *secure);
    }
    config.demoPassword_ = lookup("CRM_DEMO_PASSWORD");
    config.adminEmail_ = lookup("CRM_ADMIN_EMAIL");
    config.adminPassword_ = lookup("CRM_ADMIN_PASSWORD");
    if (config.adminEmail_.has_value() != config.adminPassword_.has_value()) {
        throw std::invalid_argument("Set both CRM_ADMIN_EMAIL and CRM_ADMIN_PASSWORD, or neither");
    }
    return config;
}

}  // namespace crm::core
