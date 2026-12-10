// backend/src/security/Crypto.cpp
#include "security/Crypto.hpp"

#include <sodium.h>

#include <mutex>
#include <stdexcept>
#include <vector>

namespace crm::security {

void ensureSodiumInitialized() {
    static std::once_flag initialised;
    std::call_once(initialised, [] {
        if (sodium_init() < 0) throw std::runtime_error("libsodium could not be initialised");
    });
}

namespace {
std::string toHex(const unsigned char* bytes, std::size_t length) {
    std::string hex(length * 2 + 1, '\0');  // +1: sodium_bin2hex writes a final '\0'
    sodium_bin2hex(hex.data(), hex.size(), bytes, length);
    hex.pop_back();
    return hex;
}
}  // namespace

std::string randomToken(std::size_t byteCount) {
    ensureSodiumInitialized();
    std::vector<unsigned char> bytes(byteCount);
    randombytes_buf(bytes.data(), bytes.size());
    const std::string token = toHex(bytes.data(), bytes.size());
    sodium_memzero(bytes.data(), bytes.size());  // wipe the raw secret from memory
    return token;
}

std::string sha256Hex(const std::string& text) {
    ensureSodiumInitialized();
    unsigned char digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest, reinterpret_cast<const unsigned char*>(text.data()), text.size());
    return toHex(digest, sizeof digest);
}

}  // namespace crm::security
