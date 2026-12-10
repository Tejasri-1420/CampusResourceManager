// backend/tests/TestContext.hpp
//
// Fixture: seeded in-memory database + a full ApplicationContext whose
// password hashing uses the FAST test settings. Every seed account gets the
// password kDemoPassword.
#pragma once

#include <memory>

#include "TestDatabase.hpp"
#include "core/ApplicationContext.hpp"

namespace crm::testing {

inline constexpr const char* kDemoPassword = "Campus2026";

inline core::SecuritySettings fastSecurity() {
    core::SecuritySettings settings;
    settings.hashStrength = security::PasswordHasher::Strength::FastForTests;
    return settings;
}

class ContextTest : public SeededDatabaseTest {
protected:
    void SetUp() override {
        SeededDatabaseTest::SetUp();
        context = std::make_unique<core::ApplicationContext>(db, fastSecurity());
        context->auth.setDemoPasswords(kDemoPassword);
    }

    // Logs in a seed user and returns the User object.
    std::unique_ptr<models::User> loginUser(const std::string& email) {
        return context->auth.login(email, kDemoPassword).user;
    }

    std::unique_ptr<core::ApplicationContext> context;
};

}  // namespace crm::testing
