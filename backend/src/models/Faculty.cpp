// backend/src/models/Faculty.cpp
#include "models/Faculty.hpp"

#include <ostream>
#include <utility>

#include "util/StringUtils.hpp"

namespace crm::models {

Faculty::Faculty(long long id, std::string fullName, std::string email, std::string department,
                 std::string designation, bool active)
    : User(id, std::move(fullName), std::move(email), std::move(department), active),
      designation_(util::trim(designation)) {}

const PermissionSet& Faculty::permissions() const {
    static const PermissionSet kPermissions{
        Permission::ViewLabs,         Permission::ViewEquipment,   Permission::CreateEquipmentBooking,
        Permission::ReserveLab,       Permission::CancelOwnBooking, Permission::ApproveBookings,
        Permission::ReportDamage,
    };
    return kPermissions;
}

std::vector<std::string> Faculty::dashboardWidgets() const {
    return {"pending-approvals", "lab-reservations", "my-bookings", "notifications"};
}

void Faculty::printDetails(std::ostream& out) const {
    User::printDetails(out);
    if (!designation_.empty()) out << ", designation=" << designation_;
}

}  // namespace crm::models
