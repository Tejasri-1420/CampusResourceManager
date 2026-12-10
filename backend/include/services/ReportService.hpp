// backend/include/services/ReportService.hpp
//
// Module 7: analytics. All numbers are calculated HERE in C++, never in the
// browser; the dashboard only draws them. Requires Permission::ViewAnalytics.
// (Phase 6 adds the usage/maintenance/inventory reports and CSV export.)
#pragma once

#include <map>
#include <string>
#include <vector>

#include "models/DateTime.hpp"
#include "models/Enums.hpp"
#include "models/Lab.hpp"
#include "models/User.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "repositories/UserRepository.hpp"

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

class ReportService {
public:
    ReportService(repositories::LabRepository& labs, repositories::EquipmentRepository& equipment,
                  repositories::BookingRepository& bookings, repositories::MaintenanceRepository& maintenance,
                  repositories::UserRepository& users);

    SystemSummary summary(const models::User& actor,
                          const models::DateTime& now = models::DateTime::now()) const;

    // How much of each active lab's opening time was booked between `from`
    // and `to` (whole days). Highest utilization first.
    std::vector<LabUtilization> labUtilization(const models::User& actor, const models::DateTime& from,
                                               const models::DateTime& to) const;

private:
    repositories::LabRepository& labs_;
    repositories::EquipmentRepository& equipment_;
    repositories::BookingRepository& bookings_;
    repositories::MaintenanceRepository& maintenance_;
    repositories::UserRepository& users_;
};

}  // namespace crm::services
