// backend/include/models/Technician.hpp
#pragma once

#include "models/User.hpp"

namespace crm::models {

// Technicians do not book equipment, so they keep the base class default
// maxActiveBookings() == 0 instead of overriding it.
class Technician final : public User {
public:
    Technician(long long id, std::string fullName, std::string email, std::string department,
               std::string specialization, bool active = true);
    ~Technician() override = default;

    Role role() const noexcept override { return Role::Technician; }
    const PermissionSet& permissions() const override;
    std::vector<std::string> dashboardWidgets() const override;

    const std::string& specialization() const noexcept { return specialization_; }

protected:
    void printDetails(std::ostream& out) const override;

private:
    std::string specialization_;  // e.g. "Electronics", "Networking"
};

}  // namespace crm::models
