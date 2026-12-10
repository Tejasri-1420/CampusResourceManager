// backend/include/security/Crypto.hpp
//
// Thin, safe wrappers around libsodium. We never write our own
// cryptography: these functions only call well-reviewed library code.
#pragma once

#include <cstddef>
#include <string>

namespace crm::security {

// Initialises libsodium exactly once, even if many threads call it at the
// same time (std::call_once). Every other function here calls it first.
void ensureSodiumInitialized();

// `byteCount` cryptographically secure random bytes, as hex text
// (2 characters per byte). 32 bytes = 256 bits: impossible to guess.
std::string randomToken(std::size_t byteCount = 32);

// SHA-256 of `text`, as 64 hex characters. Used to store session tokens:
// the database keeps only the hash, so a stolen database copy contains no
// usable login tokens.
std::string sha256Hex(const std::string& text);

}  // namespace crm::security
