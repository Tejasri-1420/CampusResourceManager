// backend/include/services/ReportService.hpp
//
// Module 7: analytics and reports. All numbers are calculated HERE in C++,
// never in the browser; the Analytics page only draws them.
//
//   summary()          counts for the admin dashboard            VIEW_ANALYTICS
//   labUtilization()   booked share of each lab's opening hours   VIEW_ANALYTICS
//   usage()            labs + equipment usage + bookings per day  VIEW_ANALYTICS
//   maintenance()      tickets, resolution times, technicians     VIEW_ANALYTICS
//   inventory()        every item with live status and open tickets VIEW_ANALYTICS
//   exportReport()     any of the above (or the audit log) as CSV/TXT  EXPORT_REPORTS
//
// Periods are whole days, from `from` to `to` INCLUSIVE, at most 366 days.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "models/DateTime.hpp"
#include "models/Enums.hpp"
#include "models/Equipment.hpp"
#include "models/Lab.hpp"
#include "models/User.hpp"
#include "repositories/AuditLogRepository.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "repositories/UserRepository.hpp"
#include "services/ReportArchive.hpp"
#include "services/ReportWriter.hpp"

namespace crm::services {

struct SystemSummary {
    int labsTotal = 0;
    int labsActive = 0;
    int equipmentItems = 0;
    int equipmentUnits = 0;
    std::map<models::EquipmentStatus, int> equipmentByStatus;  // effective status (incl. BOOKED)
    std::map<models::BookingStatus, int> bookingsByStatus;
    std::map<models::MaintenanceStatus, int> maintenanceByStatus;
    std::map<models::Priority, int> openTicketsByPriority;
    std::map<models::Role, int> usersByRole;
};

struct LabUtilization {
    models::Lab lab;
    long long bookedMinutes = 0;     // approved + completed bookings inside the window
    long long availableMinutes = 0;  // opening hours x days
    double percent = 0.0;
};

struct EquipmentUsage {
    models::Equipment item;
    int bookings = 0;        // approved + completed bookings overlapping the period
    double unitHours = 0.0;  // units x hours actually reserved inside the period
};

struct UsageReport {
    std::vector<LabUtilization> labs;
    std::vector<EquipmentUsage> equipment;            // most used first
    std::map<models::BookingStatus, int> bookingsByStatus;  // bookings starting in the period
    std::map<std::string, int> bookingsPerDay;        // "YYYY-MM-DD" -> requests starting that day
};

struct TechnicianStats {
    long long id = 0;
    std::string name;
    int closedInPeriod = 0;  // resolved or unrepairable, closed inside the period
    int openNow = 0;         // assigned / in progress right now
};

struct MaintenanceReport {
    int reported = 0;  // tickets reported inside the period
    std::map<models::Priority, int> byPriority;
    std::map<models::MaintenanceStatus, int> byStatus;
    int closed = 0;
    double averageResolutionHours = 0.0;  // of tickets reported AND closed in the period
    std::map<models::Priority, double> averageHoursByPriority;
    std::vector<TechnicianStats> technicians;
    std::vector<std::pair<std::string, int>> mostReportedEquipment;  // top 5
};

struct InventoryRow {
    models::Equipment item;
    std::string labCode;  // "" = store room
    int unitsInUse = 0;
    int openTickets = 0;
    models::EquipmentStatus effectiveStatus = models::EquipmentStatus::Available;
};

struct CategoryTotals {
    std::string category;
    int items = 0;
    int units = 0;
    int availableNow = 0;
    int outOfService = 0;  // items DAMAGED, UNDER_MAINTENANCE or RETIRED
};

struct InventoryReport {
    std::vector<InventoryRow> rows;
    std::vector<CategoryTotals> categories;
};

enum class ReportKind { Usage, Maintenance, Inventory, Audit };
ReportKind parseReportKind(const std::string& text);  // "usage" ... ; ValidationException otherwise

class ReportService {
public:
    ReportService(repositories::LabRepository& labs, repositories::EquipmentRepository& equipment,
                  repositories::BookingRepository& bookings, repositories::MaintenanceRepository& maintenance,
                  repositories::UserRepository& users, repositories::AuditLogRepository& audit);

    SystemSummary summary(const models::User& actor, const models::DateTime& now = models::DateTime::now()) const;
    std::vector<LabUtilization> labUtilization(const models::User& actor, const models::DateTime& from,
                                               const models::DateTime& to) const;
    UsageReport usage(const models::User& actor, const models::DateTime& from, const models::DateTime& to) const;
    MaintenanceReport maintenance(const models::User& actor, const models::DateTime& from,
                                  const models::DateTime& to) const;
    InventoryReport inventory(const models::User& actor, const models::DateTime& now = models::DateTime::now()) const;

    // Builds the report table and writes it with the writer for `format`
    // ("csv" or "txt"). Needs EXPORT_REPORTS (and VIEW_AUDIT_LOG for the audit log).
    ExportedReport exportReport(const models::User& actor, ReportKind kind, const std::string& format,
                                const models::DateTime& from, const models::DateTime& to,
                                const models::DateTime& now = models::DateTime::now()) const;

private:
    static models::TimeSlot wholeDays(const models::DateTime& from, const models::DateTime& to);
    ReportTable usageTable(const models::User& actor, const models::DateTime& from, const models::DateTime& to) const;
    ReportTable maintenanceTable(const models::User& actor, const models::DateTime& from, const models::DateTime& to) const;
    ReportTable inventoryTable(const models::User& actor, const models::DateTime& now) const;
    ReportTable auditTable(const models::User& actor, const models::DateTime& from, const models::DateTime& to) const;

    repositories::LabRepository& labs_;
    repositories::EquipmentRepository& equipment_;
    repositories::BookingRepository& bookings_;
    repositories::MaintenanceRepository& maintenance_;
    repositories::UserRepository& users_;
    repositories::AuditLogRepository& audit_;
};

}  // namespace crm::services
