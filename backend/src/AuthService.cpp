#include "AuthService.hpp"

#include <sodium.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace labops {

AuthService::AuthService(UserRepository& users) : users_(users) {
    if (sodium_init() < 0) throw std::runtime_error("libsodium could not start");
}

std::string AuthService::hashPassword(const std::string& password) {
    // Argon2id with a random salt; the salt and settings are stored inside the result
    char hash[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(hash, password.c_str(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        throw std::runtime_error("Out of memory while hashing a password");
    }
    return hash;
}

bool AuthService::checkPassword(const std::string& password, const std::string& hash) {
    return !hash.empty() && crypto_pwhash_str_verify(hash.c_str(), password.c_str(), password.size()) == 0;
}

void AuthService::checkPasswordRules(const std::string& password) {
    bool hasLetter = std::any_of(password.begin(), password.end(), [](unsigned char c) { return std::isalpha(c); });
    bool hasDigit = std::any_of(password.begin(), password.end(), [](unsigned char c) { return std::isdigit(c); });
    if (password.size() < 8 || !hasLetter || !hasDigit) {
        throw ValidationError("Password needs at least 8 characters, with a letter and a digit");
    }
}

std::string AuthService::login(const std::string& email, const std::string& password) {
    if (!checkPassword(password, users_.passwordHashOf(email))) {
        throw LoginError("Wrong email or password");  // same message either way: don't reveal which
    }
    int userId = users_.findWhere("email = ?", {email}).front()->id();

    unsigned char random[32];
    randombytes_buf(random, sizeof random);  // cryptographically secure random bytes
    char token[sizeof random * 2 + 1];
    sodium_bin2hex(token, sizeof token, random, sizeof random);

    std::lock_guard<std::mutex> lock(mutex_);
    sessions_[token] = userId;
    return token;
}

void AuthService::logout(const std::string& token) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(token);
}

std::shared_ptr<User> AuthService::userForToken(const std::string& token) const {
    int userId;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sessions_.find(token);
        if (it == sessions_.end()) throw LoginError("Please log in");
        userId = it->second;
    }
    return users_.findById(userId);
}

std::shared_ptr<User> AuthService::addUser(const std::string& name, const std::string& email,
                                           const std::string& password, Role role) {
    if (name.empty()) throw ValidationError("Name is required");
    if (email.find('@') == std::string::npos) throw ValidationError("Enter a valid email address");
    checkPasswordRules(password);
    if (!users_.passwordHashOf(email).empty()) throw ConflictError("That email is already registered");
    return users_.findById(users_.add(name, email, role, hashPassword(password)));
}

std::shared_ptr<User> AuthService::registerStudent(const std::string& name, const std::string& email,
                                                   const std::string& password) {
    return addUser(name, email, password, Role::Student);
}

std::shared_ptr<User> AuthService::createUser(const User& admin, const std::string& name,
                                              const std::string& email, const std::string& password, Role role) {
    if (!admin.canManage()) throw PermissionError("Only an administrator can create accounts");
    return addUser(name, email, password, role);
}

std::vector<std::shared_ptr<User>> AuthService::listUsers(const User& admin) const {
    if (!admin.canManage()) throw PermissionError("Only an administrator can see all users");
    return users_.findAll("role, name");
}

}  // namespace labops
