// backend/tests/test_auth_service.cpp
// AuthenticationService against a real (in-memory) database.
// Seed accounts: 1 admin, 2-3 faculty, 4-5 technicians, 6-9 students.
#include <gtest/gtest.h>

#include "TestContext.hpp"
#include "exceptions/AppException.hpp"
#include "security/Crypto.hpp"

using namespace crm::exceptions;
using crm::models::DateTime;
using crm::models::Role;
using crm::models::UserData;
using crm::services::RegistrationRequest;
using crm::testing::ContextTest;
using crm::testing::countRows;
using crm::testing::kDemoPassword;

class AuthServiceTest : public ContextTest {};

// ----------------------------------------------------------------- login

TEST_F(AuthServiceTest, LoginStartsASessionAndStoresOnlyTheTokenHash) {
    const auto result = context->auth.login("admin@campus.edu", kDemoPassword);
    EXPECT_EQ(result.user->role(), Role::Admin);
    EXPECT_EQ(result.sessionToken.size(), 64u);
    const long long minutes = result.expiresAt - DateTime::now();
    EXPECT_GE(minutes, 8 * 60 - 1);
    EXPECT_LE(minutes, 8 * 60);

    // The database holds the hash, never the raw token.
    auto byHash = db.prepare("SELECT COUNT(*) FROM sessions WHERE token_hash = ?");
    byHash.bind(1, crm::security::sha256Hex(result.sessionToken));
    byHash.step();
    EXPECT_EQ(byHash.columnInt(0), 1);
    auto byRaw = db.prepare("SELECT COUNT(*) FROM sessions WHERE token_hash = ?");
    byRaw.bind(1, result.sessionToken);
    byRaw.step();
    EXPECT_EQ(byRaw.columnInt(0), 0);
}

TEST_F(AuthServiceTest, EmailIsCaseInsensitive) {
    EXPECT_NO_THROW(context->auth.login("  ADMIN@Campus.EDU ", kDemoPassword));
}

TEST_F(AuthServiceTest, WrongPasswordAndUnknownEmailGiveTheSameError) {
    std::string wrongPasswordMessage;
    std::string unknownEmailMessage;
    try {
        context->auth.login("admin@campus.edu", "Wrong12345");
    } catch (const InvalidUserException& error) {
        wrongPasswordMessage = error.what();
        EXPECT_EQ(error.httpStatus(), 401);
    }
    try {
        context->auth.login("nobody@campus.edu", "Wrong12345");
    } catch (const InvalidUserException& error) {
        unknownEmailMessage = error.what();
    }
    EXPECT_FALSE(wrongPasswordMessage.empty());
    EXPECT_EQ(wrongPasswordMessage, unknownEmailMessage);  // reveals nothing
}

TEST_F(AuthServiceTest, LoginDisabledAccountsCannotLogIn) {
    context->users.updatePasswordHash(6, crm::repositories::UserRepository::kLoginDisabledHash);
    EXPECT_THROW(context->auth.login("asha.raman@campus.edu", kDemoPassword), InvalidUserException);
}

TEST_F(AuthServiceTest, RepeatedFailuresLockTheAccountEvenForTheRightPassword) {
    for (int i = 0; i < 5; ++i) {
        EXPECT_THROW(context->auth.login("karthik.s@campus.edu", "Wrong12345"), InvalidUserException);
    }
    EXPECT_THROW(context->auth.login("karthik.s@campus.edu", kDemoPassword), TooManyRequestsException);
    EXPECT_NO_THROW(context->auth.login("divya.menon@campus.edu", kDemoPassword));  // others unaffected
}

TEST_F(AuthServiceTest, LoginAttemptsAreAudited) {
    const long long before = countRows(db, "SELECT COUNT(*) FROM audit_logs");
    EXPECT_THROW(context->auth.login("admin@campus.edu", "Wrong12345"), InvalidUserException);
    context->auth.login("admin@campus.edu", kDemoPassword);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM audit_logs"), before + 2);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM audit_logs WHERE action = 'LOGIN_FAILED' AND user_id = 1"), 1);
}

// --------------------------------------------------------- sessions/logout

TEST_F(AuthServiceTest, AuthenticateAndLogout) {
    const auto result = context->auth.login("meena.iyer@campus.edu", kDemoPassword);
    const auto user = context->auth.authenticate(result.sessionToken);
    EXPECT_EQ(user->email(), "meena.iyer@campus.edu");

    context->auth.logout(result.sessionToken);
    EXPECT_THROW(context->auth.authenticate(result.sessionToken), InvalidUserException);
    EXPECT_NO_THROW(context->auth.logout(result.sessionToken));  // logging out twice is harmless
}

TEST_F(AuthServiceTest, MissingOrForgedTokensAreRejected) {
    EXPECT_THROW(context->auth.authenticate(""), InvalidUserException);
    EXPECT_THROW(context->auth.authenticate("short"), InvalidUserException);
    EXPECT_THROW(context->auth.authenticate(crm::security::randomToken()), InvalidUserException);
}

TEST_F(AuthServiceTest, ExpiredSessionsAreRejectedAndDeleted) {
    const std::string token = crm::security::randomToken();
    const DateTime past = DateTime::parse("2026-01-01 08:00");
    crm::models::Session old(0, 1, crm::security::sha256Hex(token), past, past + 60);
    context->sessions.insert(old);

    EXPECT_THROW(context->auth.authenticate(token), InvalidUserException);
    EXPECT_FALSE(context->sessions.findById(old.id()).has_value());
}

// ------------------------------------------------------------- registration

TEST_F(AuthServiceTest, StudentRegistrationCreatesAStudentAndLogsIn) {
    RegistrationRequest request{"Nila Das", "nila@campus.edu", "Robotics2026", "IT", "23it050", 2};
    const auto result = context->auth.registerStudent(request);
    EXPECT_EQ(result.user->role(), Role::Student);
    EXPECT_TRUE(result.user->isPersisted());
    EXPECT_NO_THROW(context->auth.authenticate(result.sessionToken));
    EXPECT_NO_THROW(context->auth.login("nila@campus.edu", "Robotics2026"));
}

TEST_F(AuthServiceTest, RegistrationRejectsDuplicatesAndWeakPasswords) {
    RegistrationRequest duplicate{"Copy", "ADMIN@campus.edu", "Robotics2026", "IT", "23IT999", 1};
    try {
        context->auth.registerStudent(duplicate);
        FAIL();
    } catch (const ConstraintViolationException& error) {
        EXPECT_EQ(error.httpStatus(), 409);
        EXPECT_EQ(error.sqliteCode(), 0);  // our own friendly check, not a raw SQLite error
    }
    RegistrationRequest weak{"Weak", "weak@campus.edu", "password", "IT", "23IT998", 1};
    EXPECT_THROW(context->auth.registerStudent(weak), ValidationException);
    RegistrationRequest badYear{"Year", "year@campus.edu", "Robotics2026", "IT", "23IT997", 9};
    EXPECT_THROW(context->auth.registerStudent(badYear), ValidationException);
}

// --------------------------------------------------------- account management

TEST_F(AuthServiceTest, OnlyAdminsManageAccounts) {
    const auto student = loginUser("asha.raman@campus.edu");
    const auto faculty = loginUser("meena.iyer@campus.edu");
    const auto admin = loginUser("admin@campus.edu");

    EXPECT_THROW(context->auth.listUsers(*student), UnauthorizedAccessException);
    EXPECT_THROW(context->auth.listUsers(*faculty), UnauthorizedAccessException);
    EXPECT_EQ(context->auth.listUsers(*admin).size(), 9u);
    EXPECT_EQ(context->auth.listUsers(*admin, Role::Technician).size(), 2u);

    UserData profile;
    profile.role = Role::Faculty;
    profile.fullName = "Dr. Kavya Nair";
    profile.email = "kavya.nair@campus.edu";
    profile.department = "ECE";
    profile.designation = "Associate Professor";
    EXPECT_THROW(context->auth.createAccount(*student, profile, "Teaching2026"),
                 UnauthorizedAccessException);

    const auto created = context->auth.createAccount(*admin, profile, "Teaching2026");
    EXPECT_EQ(created->role(), Role::Faculty);
    EXPECT_EQ(context->auth.login("kavya.nair@campus.edu", "Teaching2026").user->role(), Role::Faculty);
}

TEST_F(AuthServiceTest, DeactivationLogsOutImmediatelyAndBlocksLogin) {
    const auto session = context->auth.login("rahul.verma@campus.edu", kDemoPassword);
    const auto admin = loginUser("admin@campus.edu");

    context->auth.setAccountActive(*admin, 9, false);
    EXPECT_THROW(context->auth.authenticate(session.sessionToken), InvalidUserException);
    EXPECT_THROW(context->auth.login("rahul.verma@campus.edu", kDemoPassword), UnauthorizedAccessException);

    context->auth.setAccountActive(*admin, 9, true);
    EXPECT_NO_THROW(context->auth.login("rahul.verma@campus.edu", kDemoPassword));
}

TEST_F(AuthServiceTest, AdminCannotDeactivateThemselvesOrUnknownUsers) {
    const auto admin = loginUser("admin@campus.edu");
    EXPECT_THROW(context->auth.setAccountActive(*admin, 1, false), ValidationException);
    EXPECT_THROW(context->auth.setAccountActive(*admin, 999, false), NotFoundException);
}

// --------------------------------------------------------------- passwords

TEST_F(AuthServiceTest, ChangePasswordLogsOutEverywhere) {
    const auto session = context->auth.login("asha.raman@campus.edu", kDemoPassword);
    const auto student = context->auth.authenticate(session.sessionToken);

    EXPECT_THROW(context->auth.changePassword(*student, "Wrong12345", "NewPass2027"), ValidationException);
    EXPECT_THROW(context->auth.changePassword(*student, kDemoPassword, kDemoPassword), ValidationException);
    EXPECT_THROW(context->auth.changePassword(*student, kDemoPassword, "short"), ValidationException);

    context->auth.changePassword(*student, kDemoPassword, "NewPass2027");
    EXPECT_THROW(context->auth.authenticate(session.sessionToken), InvalidUserException);
    EXPECT_THROW(context->auth.login("asha.raman@campus.edu", kDemoPassword), InvalidUserException);
    EXPECT_NO_THROW(context->auth.login("asha.raman@campus.edu", "NewPass2027"));
}

// ------------------------------------------------------------- startup setup

TEST_F(AuthServiceTest, DemoPasswordsOnlyTouchLoginDisabledAccounts) {
    EXPECT_EQ(context->auth.setDemoPasswords("Another2026"), 0);  // all already set in SetUp
    EXPECT_NO_THROW(context->auth.login("admin@campus.edu", kDemoPassword));
}

TEST_F(AuthServiceTest, EnsureAdminDoesNothingWhenAnAdminExists) {
    EXPECT_FALSE(context->auth.ensureAdminAccount("second@campus.edu", "Admin2026"));
}

TEST(AuthBootstrapTest, EnsureAdminCreatesTheFirstAdminOnAnEmptyDatabase) {
    crm::database::Database db(":memory:");
    crm::database::initializeDatabase(db, crm::testing::scriptsDir(), false);
    crm::core::ApplicationContext context(db, crm::testing::fastSecurity());

    EXPECT_TRUE(context.auth.ensureAdminAccount("root@campus.edu", "Admin2026"));
    EXPECT_FALSE(context.auth.ensureAdminAccount("root@campus.edu", "Admin2026"));  // only once
    EXPECT_EQ(context.auth.login("root@campus.edu", "Admin2026").user->role(), Role::Admin);
}
