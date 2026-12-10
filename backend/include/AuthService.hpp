#pragma once
// Logging in and out, and creating accounts.
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Repositories.hpp"

namespace labops {

class AuthService {
public:
    explicit AuthService(UserRepository& users);

    // Returns a random session token; the browser keeps it in a cookie.
    std::string login(const std::string& email, const std::string& password);
    void logout(const std::string& token);
    std::shared_ptr<User> userForToken(const std::string& token) const;  // throws LoginError

    // Anyone may sign up, but only as a student.
    std::shared_ptr<User> registerStudent(const std::string& name, const std::string& email,
                                          const std::string& password);
    // Admins may create any kind of account.
    std::shared_ptr<User> createUser(const User& admin, const std::string& name, const std::string& email,
                                     const std::string& password, Role role);
    std::vector<std::shared_ptr<User>> listUsers(const User& admin) const;

    // Static: these don't need an AuthService object (Unit I)
    static std::string hashPassword(const std::string& password);
    static bool checkPassword(const std::string& password, const std::string& hash);
    static void checkPasswordRules(const std::string& password);  // 8+ chars, a letter and a digit

private:
    std::shared_ptr<User> addUser(const std::string& name, const std::string& email,
                                  const std::string& password, Role role);

    UserRepository& users_;
    std::map<std::string, int> sessions_;  // token -> user id (kept in memory)
    mutable std::mutex mutex_;             // "mutable": can be locked in const functions too
};

}  // namespace labops
