// backend/include/models/UserFactory.hpp
//
// The database stores all users in one table with a `role` column. These two
// functions convert between that flat shape (UserData) and the class
// hierarchy:
//
//   database row --> UserData --> createUser() --> unique_ptr<User> (really a Student, ...)
//   User&        --> toUserData() --> UserData --> database row
#pragma once

#include <memory>
#include <string>

#include "models/Enums.hpp"
#include "models/User.hpp"

namespace crm::models {

// A plain struct: all fields public, no behaviour. Role-specific fields are
// simply left empty for the other roles.
struct UserData {
    long long id = 0;
    Role role = Role::Student;
    std::string fullName;
    std::string email;
    std::string department;
    bool active = true;
    std::string rollNumber;      // Student
    int yearOfStudy = 0;         // Student
    std::string designation;     // Faculty
    std::string specialization;  // Technician
};

// Creates the right derived class on the heap (dynamic memory) and returns
// it in a std::unique_ptr, which deletes it automatically when it goes out
// of scope - no manual `delete`, no leaks, even if an exception is thrown.
std::unique_ptr<User> createUser(const UserData& data);

// The reverse direction. Uses dynamic_cast to reach role-specific fields.
UserData toUserData(const User& user);

}  // namespace crm::models
