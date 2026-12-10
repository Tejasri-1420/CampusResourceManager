// backend/src/security/PasswordHasher.cpp
#include "security/PasswordHasher.hpp"

#include <sodium.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "exceptions/AppException.hpp"
#include "security/Crypto.hpp"

namespace crm::security {

PasswordHasher::PasswordHasher(Strength strength)
    : opsLimit_(strength == Strength::Interactive ? crypto_pwhash_OPSLIMIT_INTERACTIVE
                                                  : crypto_pwhash_OPSLIMIT_MIN),
      memLimit_(strength == Strength::Interactive ? crypto_pwhash_MEMLIMIT_INTERACTIVE
                                                  : crypto_pwhash_MEMLIMIT_MIN) {
    ensureSodiumInitialized();
}

void PasswordHasher::validatePolicy(const std::string& password) {
    using exceptions::ValidationException;
    if (password.size() < kMinLength) {
        throw ValidationException("Password must be at least " + std::to_string(kMinLength) +
                                  " characters");
    }
    if (password.size() > kMaxLength) {
        throw ValidationException("Password must be at most " + std::to_string(kMaxLength) +
                                  " characters");
    }
    const auto has = [&](auto predicate) {
        return std::any_of(password.begin(), password.end(),
                           [&](unsigned char c) { return predicate(c) != 0; });
    };
    if (!has([](unsigned char c) { return std::isalpha(c); }) ||
        !has([](unsigned char c) { return std::isdigit(c); })) {
        throw ValidationException("Password must contain at least one letter and one digit");
    }
}

std::string PasswordHasher::hash(const std::string& password) const {
    if (password.size() > kMaxLength) throw exceptions::ValidationException("Password is too long");
    char output[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(output, password.c_str(), password.size(), opsLimit_, memLimit_) != 0) {
        // Only happens if the computer cannot provide the memory.
        throw std::runtime_error("Password hashing failed (out of memory)");
    }
    return std::string(output);
}

bool PasswordHasher::verify(const std::string& storedHash, const std::string& password) const {
    if (password.size() > kMaxLength) return false;
    // crypto_pwhash_str_verify reads a NUL-terminated string of limited size.
    if (storedHash.empty() || storedHash.size() >= crypto_pwhash_STRBYTES) return false;
    return crypto_pwhash_str_verify(storedHash.c_str(), password.c_str(), password.size()) == 0;
}

bool PasswordHasher::needsRehash(const std::string& storedHash) const {
    if (storedHash.size() >= crypto_pwhash_STRBYTES) return true;
    return crypto_pwhash_str_needs_rehash(storedHash.c_str(), opsLimit_, memLimit_) != 0;
}

}  // namespace crm::security
