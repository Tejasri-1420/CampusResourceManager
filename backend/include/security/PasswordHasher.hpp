// backend/include/security/PasswordHasher.hpp
//
// Passwords are NEVER stored. We store a one-way hash made with Argon2id
// (libsodium crypto_pwhash_str), the algorithm recommended by OWASP:
//
//   hash("Secret123")  ->  "$argon2id$v=19$m=65536,t=2,p=1$<salt>$<hash>"
//
// * A random SALT is generated for every hash, so two users with the same
//   password get different hashes.
// * Argon2id is deliberately SLOW and uses lots of MEMORY (64 MB here), so
//   an attacker with a stolen database can only test a few guesses per
//   second instead of billions.
// * The settings are stored inside the hash string itself, so verify()
//   always knows how to check it, and needsRehash() can tell when old
//   hashes should be upgraded to stronger settings.
#pragma once

#include <string>

namespace crm::security {

class PasswordHasher {
public:
    enum class Strength {
        Interactive,  // the real server: ~64 MB and a fraction of a second per hash
        FastForTests  // minimum cost: ONLY for unit tests, never for real users
    };

    static constexpr std::size_t kMinLength = 8;
    static constexpr std::size_t kMaxLength = 128;  // stops huge inputs being used to slow the server

    explicit PasswordHasher(Strength strength = Strength::Interactive);

    std::string hash(const std::string& password) const;
    // False for a wrong password AND for an unusable stored value such as '!'.
    bool verify(const std::string& storedHash, const std::string& password) const;
    bool needsRehash(const std::string& storedHash) const;

    // Password rules for NEW passwords; throws ValidationException.
    static void validatePolicy(const std::string& password);

private:
    unsigned long long opsLimit_;
    std::size_t memLimit_;
};

}  // namespace crm::security
