// backend/src/services/AuthenticationService.cpp
#include "services/AuthenticationService.hpp"

#include <utility>

#include "exceptions/AppException.hpp"
#include "security/Crypto.hpp"
#include "util/StringUtils.hpp"

namespace crm::services {

using exceptions::ConstraintViolationException;
using exceptions::InvalidUserException;
using exceptions::UnauthorizedAccessException;
using exceptions::ValidationException;
using models::DateTime;
using models::Permission;
using models::Role;
using models::User;
using models::UserData;

namespace {
constexpr std::size_t kTokenHexLength = 64;  // 32 random bytes as hex
const char* const kSessionExpiredMessage = "Your session has expired. Please log in again.";
}  // namespace

AuthenticationService::AuthenticationService(repositories::UserRepository& users,
                                             repositories::SessionRepository& sessions,
                                             repositories::AuditLogRepository& audit,
                                             const security::PasswordHasher& hasher,
                                             security::LoginThrottle& throttle,
                                             std::chrono::hours sessionLifetime)
    : users_(users),
      sessions_(sessions),
      audit_(audit),
      hasher_(hasher),
      throttle_(throttle),
      sessionLifetime_(sessionLifetime),
      dummyHash_(hasher.hash(security::randomToken(16))) {
    if (sessionLifetime_.count() <= 0) throw ValidationException("Session lifetime must be positive");
}

// ------------------------------------------------------------------ helpers

void AuthenticationService::record(std::optional<long long> userId, const std::string& action,
                                   const std::string& entityType, std::optional<long long> entityId,
                                   const std::string& details) {
    models::AuditLog entry(0, userId, action, entityType, entityId, details);
    audit_.append(entry);
}

void AuthenticationService::requireUniqueEmail(const std::string& email) const {
    if (users_.findByEmail(email)) {
        // sqliteCode 0 = raised by our own check, so the friendly message may be shown.
        throw ConstraintViolationException("An account with this email already exists", 0);
    }
}

LoginResult AuthenticationService::startSession(std::unique_ptr<User> user) {
    const DateTime now = DateTime::now();
    sessions_.removeExpired(now);  // housekeeping on every login

    LoginResult result;
    result.sessionToken = security::randomToken();
    result.expiresAt = now + std::chrono::duration_cast<std::chrono::minutes>(sessionLifetime_).count();
    models::Session session(0, user->id(), security::sha256Hex(result.sessionToken), now,
                            result.expiresAt);
    sessions_.insert(session);
    result.user = std::move(user);
    return result;
}

// ------------------------------------------------------------ public flows

LoginResult AuthenticationService::registerStudent(const RegistrationRequest& request) {
    security::PasswordHasher::validatePolicy(request.password);

    UserData data;
    data.role = Role::Student;  // self-registration can never create staff accounts
    data.fullName = request.fullName;
    data.email = request.email;
    data.department = request.department;
    data.rollNumber = request.rollNumber;
    data.yearOfStudy = request.yearOfStudy;
    std::unique_ptr<User> student = models::createUser(data);  // validates every field

    requireUniqueEmail(student->email());
    users_.create(*student, hasher_.hash(request.password));
    record(student->id(), "USER_REGISTERED", "USER", student->id(), student->email());
    return startSession(std::move(student));
}

LoginResult AuthenticationService::login(const std::string& rawEmail, const std::string& password) {
    const std::string email = User::normalizeEmail(rawEmail);
    if (email.empty() || password.empty()) throw ValidationException("Email and password are required");

    throttle_.checkAllowed(email);  // 429 while locked

    std::optional<repositories::UserCredentials> credentials = users_.findCredentialsByEmail(email);
    // Always run one (slow) verify, even for an unknown email, so the
    // response time doesn't reveal whether the account exists.
    const std::string& storedHash = credentials ? credentials->passwordHash : dummyHash_;
    const bool passwordMatches = hasher_.verify(storedHash, password);

    if (!credentials || !passwordMatches) {
        throttle_.recordFailure(email);
        const std::optional<long long> userId =
            credentials ? std::optional<long long>(credentials->user->id()) : std::nullopt;
        record(userId, "LOGIN_FAILED", "USER", userId, "email=" + email.substr(0, 100));
        throw InvalidUserException();  // same message in both cases
    }

    throttle_.recordSuccess(email);
    std::unique_ptr<User>& user = credentials->user;
    if (!user->isActive()) {
        throw UnauthorizedAccessException("This account has been deactivated. Contact the administrator.");
    }
    if (hasher_.needsRehash(storedHash)) {
        users_.updatePasswordHash(user->id(), hasher_.hash(password));  // upgrade old hashes
    }
    record(user->id(), "LOGIN_SUCCEEDED", "USER", user->id());
    return startSession(std::move(user));
}

void AuthenticationService::logout(const std::string& sessionToken) {
    if (sessionToken.size() != kTokenHexLength) return;
    const std::string tokenHash = security::sha256Hex(sessionToken);
    if (const auto session = sessions_.findByTokenHash(tokenHash)) {
        sessions_.removeByTokenHash(tokenHash);
        record(session->userId(), "LOGOUT", "USER", session->userId());
    }
}

std::unique_ptr<User> AuthenticationService::authenticate(const std::string& sessionToken) {
    if (sessionToken.empty()) throw InvalidUserException("Please log in to continue.");
    if (sessionToken.size() != kTokenHexLength) throw InvalidUserException(kSessionExpiredMessage);

    const std::string tokenHash = security::sha256Hex(sessionToken);
    const std::optional<models::Session> session = sessions_.findByTokenHash(tokenHash);
    if (!session) throw InvalidUserException(kSessionExpiredMessage);
    if (session->isExpired(DateTime::now())) {
        sessions_.removeByTokenHash(tokenHash);
        throw InvalidUserException(kSessionExpiredMessage);
    }

    std::optional<std::unique_ptr<User>> user = users_.findById(session->userId());
    if (!user || !(*user)->isActive()) {
        sessions_.removeForUser(session->userId());
        throw InvalidUserException(kSessionExpiredMessage);
    }
    return std::move(*user);
}

void AuthenticationService::changePassword(const User& user, const std::string& currentPassword,
                                           const std::string& newPassword) {
    const auto credentials = users_.findCredentialsByEmail(user.email());
    if (!credentials || !hasher_.verify(credentials->passwordHash, currentPassword)) {
        throw ValidationException("Current password is incorrect");
    }
    security::PasswordHasher::validatePolicy(newPassword);
    if (newPassword == currentPassword) {
        throw ValidationException("The new password must be different from the current one");
    }
    users_.updatePasswordHash(user.id(), hasher_.hash(newPassword));
    sessions_.removeForUser(user.id());  // every device must log in again
    record(user.id(), "PASSWORD_CHANGED", "USER", user.id());
}

// ------------------------------------------------------- account management

std::vector<std::unique_ptr<User>> AuthenticationService::listUsers(const User& actor,
                                                                   std::optional<Role> role) {
    actor.require(Permission::ManageUsers);
    return role ? users_.findByRole(*role) : users_.findAll();
}

std::unique_ptr<User> AuthenticationService::createAccount(const User& actor, const UserData& profile,
                                                           const std::string& password) {
    actor.require(Permission::ManageUsers);
    security::PasswordHasher::validatePolicy(password);

    UserData data = profile;
    data.id = 0;  // the database chooses the id
    std::unique_ptr<User> account = models::createUser(data);
    requireUniqueEmail(account->email());
    users_.create(*account, hasher_.hash(password));
    record(actor.id(), "USER_CREATED", "USER", account->id(),
           account->roleName() + " " + account->email());
    return account;
}

std::unique_ptr<User> AuthenticationService::setAccountActive(const User& actor, long long userId,
                                                              bool active) {
    actor.require(Permission::ManageUsers);
    if (!active && actor.id() == userId) {
        throw ValidationException("You cannot deactivate your own account");
    }
    std::unique_ptr<User> account = users_.getById(userId);  // 404 if missing
    account->setActive(active);
    users_.update(account);
    if (!active) sessions_.removeForUser(userId);  // logged out immediately
    record(actor.id(), active ? "USER_ACTIVATED" : "USER_DEACTIVATED", "USER", userId,
           account->email());
    return account;
}

// ------------------------------------------------------------- startup setup

int AuthenticationService::setDemoPasswords(const std::string& password) {
    security::PasswordHasher::validatePolicy(password);
    const std::vector<long long> ids = users_.findIdsWithLoginDisabled();
    for (long long id : ids) {
        users_.updatePasswordHash(id, hasher_.hash(password));  // new random salt for each user
    }
    if (!ids.empty()) {
        record(std::nullopt, "DEMO_PASSWORDS_SET", "USER", std::nullopt,
               std::to_string(ids.size()) + " account(s)");
    }
    return static_cast<int>(ids.size());
}

bool AuthenticationService::ensureAdminAccount(const std::string& email, const std::string& password) {
    if (users_.countActiveAdmins() > 0) return false;
    security::PasswordHasher::validatePolicy(password);

    UserData data;
    data.role = Role::Admin;
    data.fullName = "System Administrator";
    data.email = email;
    data.department = "Administration";
    std::unique_ptr<User> admin = models::createUser(data);
    requireUniqueEmail(admin->email());
    users_.create(*admin, hasher_.hash(password));
    record(std::nullopt, "ADMIN_BOOTSTRAPPED", "USER", admin->id(), admin->email());
    return true;
}

}  // namespace crm::services
