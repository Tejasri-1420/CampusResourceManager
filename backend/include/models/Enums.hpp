// backend/include/models/Enums.hpp
//
// User-defined types for every fixed set of values in the system.
// `enum class` (a "scoped enum") is safer than a plain enum: values must be
// written with their type name (Role::Student), and they never convert to
// int by accident.
//
// The text form of each value (e.g. "UNDER_MAINTENANCE") is what is stored in
// SQLite and sent in JSON. toString()/parseXxx() convert between the two.
#pragma once

#include <string>
#include <vector>

namespace crm::models {

enum class Role { Student, Faculty, Technician, Admin };

// What a user is allowed to do. Each role class returns its own set
// (see User::permissions()), and every service checks these on the server.
enum class Permission {
    ViewLabs,
    ViewEquipment,
    CreateEquipmentBooking,
    ReserveLab,
    CancelOwnBooking,
    ApproveBookings,
    ViewAllBookings,
    ReportDamage,
    ViewMaintenance,
    ManageMaintenance,
    ManageEquipment,
    ManageLabs,
    ManageUsers,
    ViewAnalytics,
    ExportReports,
    ViewAuditLog,
};

// Booked is never stored in the database: it is calculated when every unit
// of an item is reserved right now (decision D5 in docs/architecture.md).
enum class EquipmentStatus { Available, Booked, UnderMaintenance, Damaged, Retired };

enum class BookingStatus { Pending, Approved, Rejected, Cancelled, Completed };

enum class ResourceType { Lab, Equipment };

// The numeric value is the urgency, so priorities can be compared directly.
enum class Priority { Low = 1, Medium = 2, High = 3, Critical = 4 };

enum class MaintenanceStatus { Open, Assigned, InProgress, Resolved, Unrepairable };

enum class NotificationType {
    BookingCreated,
    BookingApproved,
    BookingRejected,
    BookingCancelled,
    MaintenanceUpdate,
    System,
};

// ---- Function overloading: one name, the parameter type picks the version.
std::string toString(Role value);
std::string toString(Permission value);
std::string toString(EquipmentStatus value);
std::string toString(BookingStatus value);
std::string toString(ResourceType value);
std::string toString(Priority value);
std::string toString(MaintenanceStatus value);
std::string toString(NotificationType value);

// ---- Text -> enum. Case-insensitive. Throw ValidationException if unknown.
Role parseRole(const std::string& text);
Permission parsePermission(const std::string& text);
EquipmentStatus parseEquipmentStatus(const std::string& text);
BookingStatus parseBookingStatus(const std::string& text);
ResourceType parseResourceType(const std::string& text);
Priority parsePriority(const std::string& text);
MaintenanceStatus parseMaintenanceStatus(const std::string& text);
NotificationType parseNotificationType(const std::string& text);

// Every Permission value, in declaration order (used by Admin and tests).
const std::vector<Permission>& allPermissions();

}  // namespace crm::models
