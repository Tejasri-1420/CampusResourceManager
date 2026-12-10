// backend/include/repositories/UserRepository.hpp
//
// Users are polymorphic (Student, Faculty, ...) and not copyable, so this
// repository stores std::unique_ptr<User>. The SAME Repository template
// works with a move-only type: everything inside it moves instead of copying.
//
// Password hashes: selectColumns() deliberately does NOT include
// password_hash, so findById()/findAll() can never leak it. Only
// findCredentialsByEmail() (used by login) reads it.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "models/User.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

struct UserCredentials {
    std::unique_ptr<models::User> user;
    std::string passwordHash;
};

class UserRepository : public Repository<std::unique_ptr<models::User>> {
public:
    // '!' is never produced by a password hash function, so nobody can log
    // in to an account with this value until a real password is set.
    static constexpr const char* kLoginDisabledHash = "!";

    using Repository::Repository;

    // Creates an account whose login is disabled (password set later).
    long long insert(std::unique_ptr<models::User>& user) override;
    // Creates an account with a password hash (from AuthenticationService).
    long long create(models::User& user, const std::string& passwordHash);

    void update(const std::unique_ptr<models::User>& user) override;  // profile fields only
    void updatePasswordHash(long long userId, const std::string& passwordHash);

    std::optional<std::unique_ptr<models::User>> findByEmail(const std::string& email) const;
    std::optional<UserCredentials> findCredentialsByEmail(const std::string& email) const;
    std::vector<std::unique_ptr<models::User>> findByRole(models::Role role) const;

    // Accounts whose password hash is still kLoginDisabledHash.
    std::vector<long long> findIdsWithLoginDisabled() const;
    std::size_t countActiveAdmins() const;

protected:
    const char* tableName() const noexcept override { return "users"; }
    const char* selectColumns() const noexcept override {
        return "id, full_name, email, role, department, roll_number, year_of_study, "
               "designation, specialization, is_active";
    }
    const char* entityLabel() const noexcept override { return "User"; }
    std::unique_ptr<models::User> mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
