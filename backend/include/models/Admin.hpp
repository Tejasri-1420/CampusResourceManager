// backend/include/models/Admin.hpp
#pragma once

#include "models/User.hpp"

namespace crm::models {

class Admin final : public User {
public:
    static constexpr int kMaxActiveBookings = 20;

    Admin(long long id, std::string fullName, std::string email, std::string department,
          bool active = true);
    ~Admin() override = default;

    Role role() const noexcept override { return Role::Admin; }
    const PermissionSet& permissions() const override;  // every permission
    std::vector<std::string> dashboardWidgets() const override;
    int maxActiveBookings() const noexcept override { return kMaxActiveBookings; }
};

}  // namespace crm::models
