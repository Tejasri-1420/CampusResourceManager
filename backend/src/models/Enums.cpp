// backend/src/models/Enums.cpp
#include "models/Enums.hpp"

#include <array>
#include <stdexcept>
#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

namespace {

// A lookup table of (enum value, text) pairs. N is a NON-TYPE template
// parameter: a compile-time number (the table size), not a type.
template <typename Enum, std::size_t N>
using NameTable = std::array<std::pair<Enum, const char*>, N>;

constexpr NameTable<Role, 4> kRoleNames{{
    {Role::Student, "STUDENT"},
    {Role::Faculty, "FACULTY"},
    {Role::Technician, "TECHNICIAN"},
    {Role::Admin, "ADMIN"},
}};

constexpr NameTable<Permission, 16> kPermissionNames{{
    {Permission::ViewLabs, "VIEW_LABS"},
    {Permission::ViewEquipment, "VIEW_EQUIPMENT"},
    {Permission::CreateEquipmentBooking, "CREATE_EQUIPMENT_BOOKING"},
    {Permission::ReserveLab, "RESERVE_LAB"},
    {Permission::CancelOwnBooking, "CANCEL_OWN_BOOKING"},
    {Permission::ApproveBookings, "APPROVE_BOOKINGS"},
    {Permission::ViewAllBookings, "VIEW_ALL_BOOKINGS"},
    {Permission::ReportDamage, "REPORT_DAMAGE"},
    {Permission::ViewMaintenance, "VIEW_MAINTENANCE"},
    {Permission::ManageMaintenance, "MANAGE_MAINTENANCE"},
    {Permission::ManageEquipment, "MANAGE_EQUIPMENT"},
    {Permission::ManageLabs, "MANAGE_LABS"},
    {Permission::ManageUsers, "MANAGE_USERS"},
    {Permission::ViewAnalytics, "VIEW_ANALYTICS"},
    {Permission::ExportReports, "EXPORT_REPORTS"},
    {Permission::ViewAuditLog, "VIEW_AUDIT_LOG"},
}};

constexpr NameTable<EquipmentStatus, 5> kEquipmentStatusNames{{
    {EquipmentStatus::Available, "AVAILABLE"},
    {EquipmentStatus::Booked, "BOOKED"},
    {EquipmentStatus::UnderMaintenance, "UNDER_MAINTENANCE"},
    {EquipmentStatus::Damaged, "DAMAGED"},
    {EquipmentStatus::Retired, "RETIRED"},
}};

constexpr NameTable<BookingStatus, 5> kBookingStatusNames{{
    {BookingStatus::Pending, "PENDING"},
    {BookingStatus::Approved, "APPROVED"},
    {BookingStatus::Rejected, "REJECTED"},
    {BookingStatus::Cancelled, "CANCELLED"},
    {BookingStatus::Completed, "COMPLETED"},
}};

constexpr NameTable<ResourceType, 2> kResourceTypeNames{{
    {ResourceType::Lab, "LAB"},
    {ResourceType::Equipment, "EQUIPMENT"},
}};

constexpr NameTable<Priority, 4> kPriorityNames{{
    {Priority::Low, "LOW"},
    {Priority::Medium, "MEDIUM"},
    {Priority::High, "HIGH"},
    {Priority::Critical, "CRITICAL"},
}};

constexpr NameTable<MaintenanceStatus, 5> kMaintenanceStatusNames{{
    {MaintenanceStatus::Open, "OPEN"},
    {MaintenanceStatus::Assigned, "ASSIGNED"},
    {MaintenanceStatus::InProgress, "IN_PROGRESS"},
    {MaintenanceStatus::Resolved, "RESOLVED"},
    {MaintenanceStatus::Unrepairable, "UNREPAIRABLE"},
}};

constexpr NameTable<NotificationType, 6> kNotificationTypeNames{{
    {NotificationType::BookingCreated, "BOOKING_CREATED"},
    {NotificationType::BookingApproved, "BOOKING_APPROVED"},
    {NotificationType::BookingRejected, "BOOKING_REJECTED"},
    {NotificationType::BookingCancelled, "BOOKING_CANCELLED"},
    {NotificationType::MaintenanceUpdate, "MAINTENANCE_UPDATE"},
    {NotificationType::System, "SYSTEM"},
}};

// FUNCTION TEMPLATES: written once, the compiler generates a version for
// each enum type they are used with. Enum and N are deduced from the table.
template <typename Enum, std::size_t N>
std::string nameOf(Enum value, const NameTable<Enum, N>& table) {
    for (const auto& [entry, name] : table) {
        if (entry == value) return name;
    }
    // Only reachable if a new enum value was added but not to its table.
    throw std::logic_error("enum value missing from its name table");
}

template <typename Enum, std::size_t N>
Enum valueOf(const std::string& text, const NameTable<Enum, N>& table, const char* typeName) {
    const std::string wanted = util::toUpper(util::trim(text));
    for (const auto& [entry, name] : table) {
        if (wanted == name) return entry;
    }
    throw exceptions::ValidationException(std::string("Invalid ") + typeName + ": '" + text + "'");
}

}  // namespace

std::string toString(Role value) { return nameOf(value, kRoleNames); }
std::string toString(Permission value) { return nameOf(value, kPermissionNames); }
std::string toString(EquipmentStatus value) { return nameOf(value, kEquipmentStatusNames); }
std::string toString(BookingStatus value) { return nameOf(value, kBookingStatusNames); }
std::string toString(ResourceType value) { return nameOf(value, kResourceTypeNames); }
std::string toString(Priority value) { return nameOf(value, kPriorityNames); }
std::string toString(MaintenanceStatus value) { return nameOf(value, kMaintenanceStatusNames); }
std::string toString(NotificationType value) { return nameOf(value, kNotificationTypeNames); }

Role parseRole(const std::string& text) { return valueOf(text, kRoleNames, "role"); }
Permission parsePermission(const std::string& text) {
    return valueOf(text, kPermissionNames, "permission");
}
EquipmentStatus parseEquipmentStatus(const std::string& text) {
    return valueOf(text, kEquipmentStatusNames, "equipment status");
}
BookingStatus parseBookingStatus(const std::string& text) {
    return valueOf(text, kBookingStatusNames, "booking status");
}
ResourceType parseResourceType(const std::string& text) {
    return valueOf(text, kResourceTypeNames, "resource type");
}
Priority parsePriority(const std::string& text) {
    return valueOf(text, kPriorityNames, "priority");
}
MaintenanceStatus parseMaintenanceStatus(const std::string& text) {
    return valueOf(text, kMaintenanceStatusNames, "maintenance status");
}
NotificationType parseNotificationType(const std::string& text) {
    return valueOf(text, kNotificationTypeNames, "notification type");
}

const std::vector<Permission>& allPermissions() {
    // Built once, the first time this function runs (thread-safe in C++11+).
    static const std::vector<Permission> permissions = [] {
        std::vector<Permission> list;
        for (const auto& entry : kPermissionNames) list.push_back(entry.first);
        return list;
    }();
    return permissions;
}

}  // namespace crm::models
