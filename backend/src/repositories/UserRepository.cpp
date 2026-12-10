// backend/src/repositories/UserRepository.cpp
#include "repositories/UserRepository.hpp"

#include "models/UserFactory.hpp"

namespace crm::repositories {

using models::Role;
using models::User;
using models::UserData;

std::unique_ptr<User> UserRepository::mapRow(const database::Statement& row) const {
    UserData data;
    data.id = row.columnInt64(0);
    data.fullName = row.columnText(1);
    data.email = row.columnText(2);
    data.role = models::parseRole(row.columnText(3));
    data.department = row.columnText(4);
    data.rollNumber = row.columnText(5);   // NULL -> ""
    data.yearOfStudy = row.columnInt(6);   // NULL -> 0
    data.designation = row.columnText(7);
    data.specialization = row.columnText(8);
    data.active = row.columnInt(9) != 0;
    return models::createUser(data);  // builds Student / Faculty / ... from the role column
}

long long UserRepository::insert(std::unique_ptr<User>& user) {
    return create(*user, kLoginDisabledHash);
}

long long UserRepository::create(User& user, const std::string& passwordHash) {
    if (passwordHash.empty()) throw exceptions::ValidationException("Password hash is required");
    const UserData data = models::toUserData(user);
    const bool isStudent = data.role == Role::Student;

    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO users (full_name, email, password_hash, role, department, roll_number, "
        "year_of_study, designation, specialization, is_active) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    statement.bindAll(data.fullName, data.email, passwordHash, models::toString(data.role),
                      data.department,
                      isStudent ? std::optional<std::string>(data.rollNumber) : std::nullopt,
                      isStudent ? std::optional<int>(data.yearOfStudy) : std::nullopt,
                      detail::nonEmpty(data.designation), detail::nonEmpty(data.specialization),
                      data.active);
    statement.run();
    const long long id = db_.lastInsertId();
    user.assignId(id);
    return id;
}

void UserRepository::update(const std::unique_ptr<User>& user) {
    const UserData data = models::toUserData(*user);
    const bool isStudent = data.role == Role::Student;

    auto guard = db_.lock();
    database::Statement statement = prepare(
        "UPDATE users SET full_name = ?, email = ?, role = ?, department = ?, roll_number = ?, "
        "year_of_study = ?, designation = ?, specialization = ?, is_active = ? WHERE id = ?");
    statement.bindAll(data.fullName, data.email, models::toString(data.role), data.department,
                      isStudent ? std::optional<std::string>(data.rollNumber) : std::nullopt,
                      isStudent ? std::optional<int>(data.yearOfStudy) : std::nullopt,
                      detail::nonEmpty(data.designation), detail::nonEmpty(data.specialization),
                      data.active, data.id);
    statement.run();
    requireChanged(data.id);
}

void UserRepository::updatePasswordHash(long long userId, const std::string& passwordHash) {
    if (passwordHash.empty()) throw exceptions::ValidationException("Password hash is required");
    auto guard = db_.lock();
    database::Statement statement = prepare("UPDATE users SET password_hash = ? WHERE id = ?");
    statement.bindAll(passwordHash, userId);
    statement.run();
    requireChanged(userId);
}

std::optional<std::unique_ptr<User>> UserRepository::findByEmail(const std::string& email) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE email = ?");
    statement.bind(1, User::normalizeEmail(email));
    if (!statement.step()) return std::nullopt;
    return mapRow(statement);
}

std::optional<UserCredentials> UserRepository::findCredentialsByEmail(
    const std::string& email) const {
    auto guard = db_.lock();
    // password_hash is column 10, after the normal columns that mapRow() reads.
    database::Statement statement =
        prepare(std::string("SELECT ") + selectColumns() + ", password_hash FROM users WHERE email = ?");
    statement.bind(1, User::normalizeEmail(email));
    if (!statement.step()) return std::nullopt;
    return UserCredentials{mapRow(statement), statement.columnText(10)};
}

std::vector<std::unique_ptr<User>> UserRepository::findByRole(Role role) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE role = ? ORDER BY full_name");
    statement.bind(1, models::toString(role));
    return collect(statement);
}

std::vector<long long> UserRepository::findIdsWithLoginDisabled() const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare("SELECT id FROM users WHERE password_hash = ? ORDER BY id");
    statement.bind(1, kLoginDisabledHash);
    std::vector<long long> ids;
    while (statement.step()) ids.push_back(statement.columnInt64(0));
    return ids;
}

std::size_t UserRepository::countActiveAdmins() const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare("SELECT COUNT(*) FROM users WHERE role = 'ADMIN' AND is_active = 1");
    statement.step();
    return static_cast<std::size_t>(statement.columnInt64(0));
}

}  // namespace crm::repositories
