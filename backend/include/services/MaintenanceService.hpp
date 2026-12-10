// backend/include/services/MaintenanceService.hpp
//
// Modules 5 and 6: maintenance tickets with priorities.
//
//   report()     anyone with ReportDamage. A HIGH or CRITICAL report marks
//                the equipment DAMAGED at once, so nobody can book it;
//                LOW/MEDIUM leave it bookable. All technicians are notified.
//   queue()      open tickets, most urgent first (MaintenanceQueue = binary heap)
//   nextOpen()   pops the single most urgent UNASSIGNED ticket
//   worklist()   a technician's own tickets as a std::list:
//                IN_PROGRESS first, then ASSIGNED, each by urgency
//   accept()     technician takes a ticket -> equipment UNDER_MAINTENANCE
//   assign()     admin gives a ticket to a specific technician
//   start()      ASSIGNED -> IN_PROGRESS (assigned technician or admin)
//   resolve()    repaired   -> RESOLVED, equipment AVAILABLE again
//                              (unless another ticket for it is still open)
//                unrepaired -> UNREPAIRABLE, equipment RETIRED
//   escalate()   ++ticket (MaintenanceRequest::operator++): one level more urgent
#pragma once

#include <list>
#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/MaintenanceRequest.hpp"
#include "models/User.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "repositories/UserRepository.hpp"
#include "services/AuditTrail.hpp"
#include "services/NotificationService.hpp"

namespace crm::services {

struct DamageReport {
    long long equipmentId = 0;
    models::Priority priority = models::Priority::Medium;
    std::string description;
};

class MaintenanceService {
public:
    MaintenanceService(database::Database& db, repositories::MaintenanceRepository& maintenance,
                       repositories::EquipmentRepository& equipment, repositories::UserRepository& users,
                       NotificationService& notifications, AuditTrail& audit);

    models::MaintenanceRequest report(const models::User& actor, const DamageReport& report,
                                      const models::DateTime& now = models::DateTime::now());

    std::vector<models::MaintenanceRequest> queue(const models::User& actor) const;
    std::optional<models::MaintenanceRequest> nextOpen(const models::User& actor) const;
    std::list<models::MaintenanceRequest> worklist(const models::User& technician) const;
    std::vector<models::MaintenanceRequest> listMine(const models::User& reporter) const;
    std::vector<models::MaintenanceRequest> history(const models::User& actor,
                                                    std::optional<long long> equipmentId = std::nullopt) const;
    models::MaintenanceRequest get(const models::User& actor, long long ticketId) const;

    models::MaintenanceRequest accept(const models::User& technician, long long ticketId);
    models::MaintenanceRequest assign(const models::User& actor, long long ticketId, long long technicianId);
    models::MaintenanceRequest start(const models::User& actor, long long ticketId);
    models::MaintenanceRequest resolve(const models::User& actor, long long ticketId, const std::string& note,
                                       bool repaired, const models::DateTime& now = models::DateTime::now());
    models::MaintenanceRequest escalate(const models::User& actor, long long ticketId);

private:
    void requireAssigneeOrAdmin(const models::User& actor, const models::MaintenanceRequest& ticket) const;
    void moveEquipmentTo(long long equipmentId, models::EquipmentStatus status);  // only if allowed
    std::string equipmentName(long long equipmentId) const;

    database::Database& db_;
    repositories::MaintenanceRepository& maintenance_;
    repositories::EquipmentRepository& equipment_;
    repositories::UserRepository& users_;
    NotificationService& notifications_;
    AuditTrail& audit_;
};

}  // namespace crm::services
