// backend/include/models/Student.hpp
#pragma once

#include "models/User.hpp"

namespace crm::models {

// PUBLIC INHERITANCE models an "is-a" relationship: a Student IS a User and
// can be used anywhere a User& is expected. `final` = no class may derive
// from Student.
class Student final : public User {
public:
    static constexpr int kMaxActiveBookings = 3;
    static constexpr int kMaxYearOfStudy = 5;

    Student(long long id, std::string fullName, std::string email, std::string department,
            std::string rollNumber, int yearOfStudy, bool active = true);
    ~Student() override = default;

    Role role() const noexcept override { return Role::Student; }
    const PermissionSet& permissions() const override;
    std::vector<std::string> dashboardWidgets() const override;
    int maxActiveBookings() const noexcept override { return kMaxActiveBookings; }

    const std::string& rollNumber() const noexcept { return rollNumber_; }
    int yearOfStudy() const noexcept { return yearOfStudy_; }

protected:
    void printDetails(std::ostream& out) const override;

private:
    std::string rollNumber_;
    int yearOfStudy_;
};

}  // namespace crm::models
