// backend/src/models/Admin.cpp
#include "models/Admin.hpp"

#include <utility>

namespace crm::models {

Admin::Admin(long long id, std::string fullName, std::string email, std::string department,
             bool active)
    : User(id, std::move(fullName), std::move(email), std::move(department), active) {}

const PermissionSet& Admin::permissions() const {
    // Built from the full list, so a newly added Permission is automatically
    // granted to admins.
    static const PermissionSet kPermissions(allPermissions().begin(), allPermissions().end());
    return kPermissions;
}

std::vector<std::string> Admin::dashboardWidgets() const {
    return {"system-summary", "utilization-chart", "pending-approvals", "maintenance-stats",
            "recent-activity"};
}

}  // namespace crm::models
