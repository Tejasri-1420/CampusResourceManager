// backend/src/models/Student.cpp
#include "models/Student.hpp"

#include <ostream>
#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

// The derived constructor first calls the BASE constructor User(...) in its
// initializer list; the base part is always built before the derived part.
// (Destruction happens in the reverse order: ~Student, then ~User.)
Student::Student(long long id, std::string fullName, std::string email, std::string department,
                 std::string rollNumber, int yearOfStudy, bool active)
    : User(id, std::move(fullName), std::move(email), std::move(department), active),
      rollNumber_(util::toUpper(util::trim(rollNumber))),
      yearOfStudy_(yearOfStudy) {
    if (rollNumber_.empty()) throw exceptions::ValidationException("Roll number is required");
    if (yearOfStudy_ < 1 || yearOfStudy_ > kMaxYearOfStudy) {
        throw exceptions::ValidationException("Year of study must be between 1 and " +
                                              std::to_string(kMaxYearOfStudy));
    }
}

const PermissionSet& Student::permissions() const {
    // One shared set for all students, created the first time it is needed.
    static const PermissionSet kPermissions{
        Permission::ViewLabs,         Permission::ViewEquipment, Permission::CreateEquipmentBooking,
        Permission::CancelOwnBooking, Permission::ReportDamage,
    };
    return kPermissions;
}

std::vector<std::string> Student::dashboardWidgets() const {
    return {"available-equipment", "my-bookings", "my-damage-reports", "notifications"};
}

void Student::printDetails(std::ostream& out) const {
    User::printDetails(out);  // reuse the base version, then add our fields
    out << ", roll=" << rollNumber_ << ", year=" << yearOfStudy_;
}

}  // namespace crm::models
