// backend/tests/test_security.cpp
// Crypto helpers, password hashing, login throttling and the Session model.
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <chrono>

#include "exceptions/AppException.hpp"
#include "models/Session.hpp"
#include "security/Crypto.hpp"
#include "security/LoginThrottle.hpp"
#include "security/PasswordHasher.hpp"

using namespace crm::security;
using crm::exceptions::TooManyRequestsException;
using crm::exceptions::ValidationException;

namespace {
bool isLowerHex(const std::string& text) {
    return std::all_of(text.begin(), text.end(),
                       [](unsigned char c) { return std::isdigit(c) || (c >= 'a' && c <= 'f'); });
}
}  // namespace

// ------------------------------------------------------------------- crypto

TEST(CryptoTest, Sha256MatchesTheOfficialTestVector) {
    // FIPS 180-2 example: SHA-256("abc")
    EXPECT_EQ(sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256Hex("").size(), 64u);
}

TEST(CryptoTest, RandomTokensAreLongHexAndUnique) {
    const std::string a = randomToken();
    const std::string b = randomToken();
    EXPECT_EQ(a.size(), 64u);  // 32 bytes
    EXPECT_TRUE(isLowerHex(a));
    EXPECT_NE(a, b);
    EXPECT_EQ(randomToken(16).size(), 32u);
}

// ------------------------------------------------------------ password hash

TEST(PasswordHasherTest, HashAndVerify) {
    const PasswordHasher hasher(PasswordHasher::Strength::FastForTests);
    const std::string hash = hasher.hash("Campus2026");
    EXPECT_EQ(hash.rfind("$argon2id$", 0), 0u);           // Argon2id format
    EXPECT_EQ(hash.find("Campus2026"), std::string::npos);  // the password is not in it
    EXPECT_TRUE(hasher.verify(hash, "Campus2026"));
    EXPECT_FALSE(hasher.verify(hash, "campus2026"));      // case matters
    EXPECT_FALSE(hasher.verify(hash, ""));
}

TEST(PasswordHasherTest, SamePasswordGivesDifferentHashesBecauseOfTheSalt) {
    const PasswordHasher hasher(PasswordHasher::Strength::FastForTests);
    EXPECT_NE(hasher.hash("Campus2026"), hasher.hash("Campus2026"));
}

TEST(PasswordHasherTest, UnusableStoredValuesNeverVerify) {
    const PasswordHasher hasher(PasswordHasher::Strength::FastForTests);
    EXPECT_FALSE(hasher.verify("!", "anything1"));  // login-disabled seed accounts
    EXPECT_FALSE(hasher.verify("", "anything1"));
    EXPECT_FALSE(hasher.verify("plain-text-password1", "plain-text-password1"));
}

TEST(PasswordHasherTest, ProductionStrengthUses64MegabytesAndDetectsWeakHashes) {
    const PasswordHasher production(PasswordHasher::Strength::Interactive);
    const PasswordHasher fast(PasswordHasher::Strength::FastForTests);
    const std::string strong = production.hash("Campus2026");
    EXPECT_NE(strong.find("m=65536"), std::string::npos);  // 65536 KiB = 64 MiB
    EXPECT_TRUE(production.verify(strong, "Campus2026"));
    EXPECT_FALSE(production.needsRehash(strong));
    EXPECT_TRUE(production.needsRehash(fast.hash("Campus2026")));  // weaker -> upgrade on login
}

TEST(PasswordHasherTest, PolicyRules) {
    EXPECT_NO_THROW(PasswordHasher::validatePolicy("Campus2026"));
    EXPECT_THROW(PasswordHasher::validatePolicy("Ab1"), ValidationException);          // too short
    EXPECT_THROW(PasswordHasher::validatePolicy("onlyletters"), ValidationException);  // no digit
    EXPECT_THROW(PasswordHasher::validatePolicy("1234567890"), ValidationException);   // no letter
    EXPECT_THROW(PasswordHasher::validatePolicy(std::string(129, 'a') + "1"), ValidationException);
}

// ------------------------------------------------------------ login throttle

class LoginThrottleTest : public ::testing::Test {
protected:
    LoginThrottle::Clock::time_point now{};  // fake clock we can move forward
    LoginThrottle throttle{3, std::chrono::minutes(15), std::chrono::minutes(10), [this] { return now; }};
};

TEST_F(LoginThrottleTest, LocksAfterTooManyFailuresThenUnlocks) {
    for (int i = 0; i < 3; ++i) {
        EXPECT_NO_THROW(throttle.checkAllowed("a@campus.edu"));
        throttle.recordFailure("a@campus.edu");
    }
    try {
        throttle.checkAllowed("a@campus.edu");
        FAIL() << "expected a lock";
    } catch (const TooManyRequestsException& error) {
        EXPECT_EQ(error.httpStatus(), 429);
    }
    EXPECT_NO_THROW(throttle.checkAllowed("other@campus.edu"));  // only that email is locked

    now += std::chrono::minutes(11);  // lock has expired
    EXPECT_NO_THROW(throttle.checkAllowed("a@campus.edu"));
}

TEST_F(LoginThrottleTest, SuccessClearsFailures) {
    throttle.recordFailure("a@campus.edu");
    throttle.recordFailure("a@campus.edu");
    throttle.recordSuccess("a@campus.edu");
    throttle.recordFailure("a@campus.edu");  // counting starts again from 1
    EXPECT_NO_THROW(throttle.checkAllowed("a@campus.edu"));
}

TEST_F(LoginThrottleTest, OldFailuresOutsideTheWindowAreForgotten) {
    throttle.recordFailure("a@campus.edu");
    throttle.recordFailure("a@campus.edu");
    now += std::chrono::minutes(16);
    throttle.recordFailure("a@campus.edu");  // a new window: count = 1
    EXPECT_NO_THROW(throttle.checkAllowed("a@campus.edu"));
}

// ------------------------------------------------------------- session model

TEST(SessionModelTest, ValidatesAndKnowsWhenItExpires) {
    using crm::models::DateTime;
    using crm::models::Session;
    const DateTime start = DateTime::parse("2026-12-10 09:00");
    const Session session(0, 5, sha256Hex("token"), start, start + 60);
    EXPECT_FALSE(session.isExpired(start + 59));
    EXPECT_TRUE(session.isExpired(start + 60));

    EXPECT_THROW(Session(0, 5, "not-a-hash", start, start + 60), ValidationException);
    EXPECT_THROW(Session(0, 5, sha256Hex("t"), start, start), ValidationException);
    EXPECT_THROW(Session(0, 0, sha256Hex("t"), start, start + 60), ValidationException);
}
