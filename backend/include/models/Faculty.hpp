// backend/include/models/Faculty.hpp
#pragma once

#include "models/User.hpp"

namespace crm::models {

class Faculty final : public User {
public:
    static constexpr int kMaxActiveBookings = 10;

    Faculty(long long id, std::string fullName, std::string email, std::string department,
            std::string designation, bool active = true);
    ~Faculty() override = default;

    Role role() const noexcept override { return Role::Faculty; }
    const PermissionSet& permissions() const override;
    std::vector<std::string> dashboardWidgets() const override;
    int maxActiveBookings() const noexcept override { return kMaxActiveBookings; }

    const std::string& designation() const noexcept { return designation_; }

protected:
    void printDetails(std::ostream& out) const override;

private:
    std::string designation_;  // e.g. "Assistant Professor"
};

}  // namespace crm::models
