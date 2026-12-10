// backend/src/models/UserFactory.cpp
#include "models/UserFactory.hpp"

#include <stdexcept>

#include "models/Admin.hpp"
#include "models/Faculty.hpp"
#include "models/Student.hpp"
#include "models/Technician.hpp"

namespace crm::models {

std::unique_ptr<User> createUser(const UserData& data) {
    // std::make_unique<Student>(...) returns unique_ptr<Student>; it converts
    // automatically to unique_ptr<User> because Student publicly derives from User.
    switch (data.role) {
        case Role::Student:
            return std::make_unique<Student>(data.id, data.fullName, data.email, data.department,
                                             data.rollNumber, data.yearOfStudy, data.active);
        case Role::Faculty:
            return std::make_unique<Faculty>(data.id, data.fullName, data.email, data.department,
                                             data.designation, data.active);
        case Role::Technician:
            return std::make_unique<Technician>(data.id, data.fullName, data.email,
                                                data.department, data.specialization, data.active);
        case Role::Admin:
            return std::make_unique<Admin>(data.id, data.fullName, data.email, data.department,
                                           data.active);
    }
    throw std::logic_error("createUser: unhandled role");
}

UserData toUserData(const User& user) {
    UserData data;
    data.id = user.id();
    data.role = user.role();
    data.fullName = user.fullName();
    data.email = user.email();
    data.department = user.department();
    data.active = user.isActive();

    // dynamic_cast checks AT RUNTIME whether `user` really is a Student.
    // For a pointer it returns nullptr when it is not, so it is safe to try.
    if (const auto* student = dynamic_cast<const Student*>(&user)) {
        data.rollNumber = student->rollNumber();
        data.yearOfStudy = student->yearOfStudy();
    } else if (const auto* faculty = dynamic_cast<const Faculty*>(&user)) {
        data.designation = faculty->designation();
    } else if (const auto* technician = dynamic_cast<const Technician*>(&user)) {
        data.specialization = technician->specialization();
    }
    return data;
}

}  // namespace crm::models
