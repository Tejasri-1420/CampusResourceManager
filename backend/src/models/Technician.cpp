// backend/src/models/Technician.cpp
#include "models/Technician.hpp"

#include <ostream>
#include <utility>

#include "util/StringUtils.hpp"

namespace crm::models {

Technician::Technician(long long id, std::string fullName, std::string email,
                       std::string department, std::string specialization, bool active)
    : User(id, std::move(fullName), std::move(email), std::move(department), active),
      specialization_(util::trim(specialization)) {}

const PermissionSet& Technician::permissions() const {
    static const PermissionSet kPermissions{
        Permission::ViewLabs,        Permission::ViewEquipment,     Permission::ViewMaintenance,
        Permission::ManageMaintenance, Permission::ReportDamage,
    };
    return kPermissions;
}

std::vector<std::string> Technician::dashboardWidgets() const {
    return {"maintenance-queue", "assigned-tickets", "equipment-under-maintenance",
            "notifications"};
}

void Technician::printDetails(std::ostream& out) const {
    User::printDetails(out);
    if (!specialization_.empty()) out << ", specialization=" << specialization_;
}

}  // namespace crm::models
