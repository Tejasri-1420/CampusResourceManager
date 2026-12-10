// backend/include/services/AuthenticationService.hpp
//
// Module 1: registration, login, sessions, logout, password changes and
// account management by administrators.
//
// Every rule is enforced HERE, on the server:
//   * only students may self-register; other roles are created by an admin
//   * account management requires Permission::ManageUsers (User::require)
//   * wrong email and wrong password give the SAME error and take the SAME
//     time, so attackers can't find out which emails are registered
//   * repeated failures lock the email for a while (LoginThrottle)
//   * deactivating an account or changing a password logs it out everywhere
//   * every sensitive action is written to the audit log
#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "models/DateTime.hpp"
#include "models/User.hpp"
#include "models/UserFactory.hpp"
#include "repositories/AuditLogRepository.hpp"
#include "repositories/SessionRepository.hpp"
#include "repositories/UserRepository.hpp"
#include "security/LoginThrottle.hpp"
#include "security/PasswordHasher.hpp"

namespace crm::services {

struct RegistrationRequest {
    std::string fullName;
    std::string email;
    std::string password;
    std::string department;
    std::string rollNumber;
    int yearOfStudy = 0;
};

struct LoginResult {
    std::unique_ptr<models::User> user;
    std::string sessionToken;  // goes into the HttpOnly cookie, never stored as-is
    models::DateTime expiresAt;
};

class AuthenticationService {
public:
    AuthenticationService(repositories::UserRepository& users,
                          repositories::SessionRepository& sessions,
                          repositories::AuditLogRepository& audit,
                          const security::PasswordHasher& hasher,
                          security::LoginThrottle& throttle, std::chrono::hours sessionLifetime);

    // ---- public (no login needed)
    LoginResult registerStudent(const RegistrationRequest& request);  // creates AND logs in
    LoginResult login(const std::string& email, const std::string& password);
    void logout(const std::string& sessionToken);  // unknown tokens are ignored

    // The logged-in user for a session token. Throws InvalidUserException (401)
    // for a missing, unknown, expired or deactivated session.
    std::unique_ptr<models::User> authenticate(const std::string& sessionToken);

    // ---- logged-in user
    void changePassword(const models::User& user, const std::string& currentPassword,
                        const std::string& newPassword);

    // ---- administrators (Permission::ManageUsers)
    std::vector<std::unique_ptr<models::User>> listUsers(
        const models::User& actor, std::optional<models::Role> role = std::nullopt);
    std::unique_ptr<models::User> createAccount(const models::User& actor,
                                                const models::UserData& profile,
                                                const std::string& password);
    std::unique_ptr<models::User> setAccountActive(const models::User& actor, long long userId,
                                                   bool active);

    // ---- startup setup: called from main(), NOT reachable through the API
    int setDemoPasswords(const std::string& password);  // only for '!' (login-disabled) accounts
    bool ensureAdminAccount(const std::string& email, const std::string& password);

private:
    LoginResult startSession(std::unique_ptr<models::User> user);
    void requireUniqueEmail(const std::string& email) const;
    void record(std::optional<long long> userId, const std::string& action,
                const std::string& entityType, std::optional<long long> entityId,
                const std::string& details = "");

    repositories::UserRepository& users_;
    repositories::SessionRepository& sessions_;
    repositories::AuditLogRepository& audit_;
    const security::PasswordHasher& hasher_;
    security::LoginThrottle& throttle_;
    std::chrono::hours sessionLifetime_;
    std::string dummyHash_;  // verified against when the email doesn't exist (equal timing)
};

}  // namespace crm::services
