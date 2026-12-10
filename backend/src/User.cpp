#include "User.hpp"

#include <utility>

#include "Errors.hpp"

namespace labops {

std::string roleToString(Role role) {
    switch (role) {
        case Role::Student: return "STUDENT";
        case Role::Faculty: return "FACULTY";
        case Role::Technician: return "TECHNICIAN";
        case Role::Admin: return "ADMIN";
    }
    return "STUDENT";
}

Role roleFromString(const std::string& text) {
    if (text == "STUDENT") return Role::Student;
    if (text == "FACULTY") return Role::Faculty;
    if (text == "TECHNICIAN") return Role::Technician;
    if (text == "ADMIN") return Role::Admin;
    throw ValidationError("Unknown role: " + text);
}

Person::Person(std::string name, std::string email) : name_(std::move(name)), email_(std::move(email)) {}

int User::liveObjects_ = 0;  // a static data member is defined once, outside the class

User::User(int id, std::string name, std::string email, Role role)
    : Person(std::move(name), std::move(email)), id_(id), role_(role) {
    ++liveObjects_;
}

User::User(const User& other) : Person(other), id_(other.id_), role_(other.role_) { ++liveObjects_; }

User::~User() { --liveObjects_; }

// Each constructor passes its own role up to the User constructor.
Student::Student(int id, std::string name, std::string email)
    : User(id, std::move(name), std::move(email), Role::Student) {}
Faculty::Faculty(int id, std::string name, std::string email)
    : User(id, std::move(name), std::move(email), Role::Faculty) {}
Technician::Technician(int id, std::string name, std::string email)
    : User(id, std::move(name), std::move(email), Role::Technician) {}
Admin::Admin(int id, std::string name, std::string email)
    : User(id, std::move(name), std::move(email), Role::Admin) {}

std::shared_ptr<User> makeUser(int id, const std::string& name, const std::string& email, Role role) {
    switch (role) {
        case Role::Student: return std::make_shared<Student>(id, name, email);
        case Role::Faculty: return std::make_shared<Faculty>(id, name, email);
        case Role::Technician: return std::make_shared<Technician>(id, name, email);
        case Role::Admin: return std::make_shared<Admin>(id, name, email);
    }
    throw ValidationError("Unknown role");
}

}  // namespace labops
