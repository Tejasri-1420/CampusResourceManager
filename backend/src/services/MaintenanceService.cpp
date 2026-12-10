// backend/src/services/MaintenanceService.cpp
#include "services/MaintenanceService.hpp"

#include "database/Transaction.hpp"
#include "exceptions/AppException.hpp"
#include "services/MaintenanceQueue.hpp"

namespace crm::services {

using exceptions::UnauthorizedAccessException;
using exceptions::ValidationException;
using models::EquipmentStatus;
using models::MaintenanceRequest;
using models::MaintenanceStatus;
using models::NotificationType;
using models::Permission;
using models::Role;
using models::User;

MaintenanceService::MaintenanceService(database::Database& db, repositories::MaintenanceRepository& maintenance,
                                       repositories::EquipmentRepository& equipment,
                                       repositories::UserRepository& users, NotificationService& notifications,
                                       AuditTrail& audit)
    : db_(db), maintenance_(maintenance), equipment_(equipment), users_(users), notifications_(notifications),
      audit_(audit) {}

// ------------------------------------------------------------------ helpers

std::string MaintenanceService::equipmentName(long long equipmentId) const {
    const auto item = equipment_.findById(equipmentId);
    return item ? item->name() : "Equipment #" + std::to_string(equipmentId);
}

void MaintenanceService::moveEquipmentTo(long long equipmentId, EquipmentStatus status) {
    models::Equipment item = equipment_.getById(equipmentId);
    if (item.status() != status && item.canTransitionTo(status)) {
        item.changeStatus(status);
        equipment_.update(item);
    }
}

void MaintenanceService::requireAssigneeOrAdmin(const User& actor, const MaintenanceRequest& ticket) const {
    actor.require(Permission::ManageMaintenance);
    const bool isAssignee = ticket.technicianId() && *ticket.technicianId() == actor.id();
    if (!isAssignee && !actor.can(Permission::ManageUsers)) {
        throw UnauthorizedAccessException("Only the assigned technician or an administrator can update this ticket");
    }
}

// ------------------------------------------------------------------- report

MaintenanceRequest MaintenanceService::report(const User& actor, const DamageReport& report,
                                              const models::DateTime& now) {
    actor.require(Permission::ReportDamage);
    database::Transaction transaction(db_);
    const models::Equipment item = equipment_.getById(report.equipmentId);
    if (item.status() == EquipmentStatus::Retired) {
        throw ValidationException(item.name() + " is retired and no longer maintained");
    }

    MaintenanceRequest ticket(0, item.id(), actor.id(), report.priority, report.description,
                              MaintenanceStatus::Open, now);
    maintenance_.insert(ticket);
    // Serious problems take the item out of service immediately.
    if (report.priority >= models::Priority::High) moveEquipmentTo(item.id(), EquipmentStatus::Damaged);

    const std::string summary = "Ticket #" + std::to_string(ticket.id()) + " [" +
                                models::toString(ticket.priority()) + "] " + item.name() + ": " +
                                ticket.description();
    audit_.record(actor, "MAINTENANCE_REPORTED", "MAINTENANCE", ticket.id(), summary);
    for (const auto& technician : users_.findByRole(Role::Technician)) {
        if (technician->isActive()) notifications_.notify(technician->id(), NotificationType::MaintenanceUpdate, "New " + summary);
    }
    notifications_.notify(actor.id(), NotificationType::MaintenanceUpdate,
                          "We received your report. " + summary);
    transaction.commit();
    return ticket;
}

// ------------------------------------------------------------------ reading

std::vector<MaintenanceRequest> MaintenanceService::queue(const User& actor) const {
    actor.require(Permission::ViewMaintenance);
    MaintenanceQueue heap;  // binary heap: most urgent on top
    for (const MaintenanceRequest& ticket : maintenance_.findOpen()) heap.push(ticket);
    return heap.inPriorityOrder();
}

std::optional<MaintenanceRequest> MaintenanceService::nextOpen(const User& actor) const {
    actor.require(Permission::ManageMaintenance);
    MaintenanceQueue heap;
    for (const MaintenanceRequest& ticket : maintenance_.findOpen()) {
        if (ticket.status() == MaintenanceStatus::Open) heap.push(ticket);  // unassigned only
    }
    if (heap.empty()) return std::nullopt;
    return heap.pop();  // O(log n)
}

std::list<MaintenanceRequest> MaintenanceService::worklist(const User& technician) const {
    technician.require(Permission::ManageMaintenance);
    // std::list: a doubly linked list. Two separate lists are built, each is
    // sorted by urgency (list::sort - lists can't use std::sort, which needs
    // random access), then splice() moves ALL nodes of `assigned` to the end
    // of `inProgress` in O(1): nodes are relinked, nothing is copied.
    std::list<MaintenanceRequest> inProgress;
    std::list<MaintenanceRequest> assigned;
    for (MaintenanceRequest& ticket : maintenance_.findByTechnician(technician.id())) {
        if (ticket.status() == MaintenanceStatus::InProgress) inProgress.push_back(std::move(ticket));
        else if (ticket.status() == MaintenanceStatus::Assigned) assigned.push_back(std::move(ticket));
    }
    const auto moreUrgentFirst = [](const MaintenanceRequest& a, const MaintenanceRequest& b) {
        return a.isMoreUrgentThan(b);
    };
    inProgress.sort(moreUrgentFirst);
    assigned.sort(moreUrgentFirst);
    inProgress.splice(inProgress.end(), assigned);
    return inProgress;
}

std::vector<MaintenanceRequest> MaintenanceService::listMine(const User& reporter) const {
    return maintenance_.findByReporter(reporter.id());
}

std::vector<MaintenanceRequest> MaintenanceService::history(const User& actor,
                                                            std::optional<long long> equipmentId) const {
    actor.require(Permission::ViewMaintenance);
    return equipmentId ? maintenance_.findByEquipment(*equipmentId) : maintenance_.findAll();
}

MaintenanceRequest MaintenanceService::get(const User& actor, long long ticketId) const {
    MaintenanceRequest ticket = maintenance_.getById(ticketId);
    if (ticket.reportedBy() != actor.id() && !actor.can(Permission::ViewMaintenance)) {
        throw UnauthorizedAccessException("You can only view tickets you reported");
    }
    return ticket;
}

// ------------------------------------------------------------------ workflow

MaintenanceRequest MaintenanceService::accept(const User& technician, long long ticketId) {
    if (technician.role() != Role::Technician) {
        throw UnauthorizedAccessException("Only technicians accept tickets; administrators use assign");
    }
    return assign(technician, ticketId, technician.id());
}

MaintenanceRequest MaintenanceService::assign(const User& actor, long long ticketId, long long technicianId) {
    actor.require(Permission::ManageMaintenance);
    if (technicianId != actor.id()) actor.require(Permission::ManageUsers);  // assigning others: admins
    const auto technician = users_.findById(technicianId);
    if (!technician || (*technician)->role() != Role::Technician || !(*technician)->isActive()) {
        throw ValidationException("User #" + std::to_string(technicianId) + " is not an active technician");
    }

    database::Transaction transaction(db_);
    MaintenanceRequest ticket = maintenance_.getById(ticketId);
    const bool takenBySomeoneElse = ticket.technicianId() && *ticket.technicianId() != technicianId;
    if (takenBySomeoneElse && !actor.can(Permission::ManageUsers)) {
        throw UnauthorizedAccessException("This ticket is already assigned to another technician");
    }
    ticket.assignTo(technicianId);  // InvalidStateTransition if already being worked on/closed
    maintenance_.update(ticket);
    moveEquipmentTo(ticket.equipmentId(), EquipmentStatus::UnderMaintenance);

    const std::string label = "Ticket #" + std::to_string(ticketId) + " (" + equipmentName(ticket.equipmentId()) + ")";
    audit_.record(actor, "MAINTENANCE_ASSIGNED", "MAINTENANCE", ticketId, (*technician)->fullName());
    notifications_.notify(ticket.reportedBy(), NotificationType::MaintenanceUpdate,
                          label + " was accepted by " + (*technician)->fullName() + ".");
    if (technicianId != actor.id()) {
        notifications_.notify(technicianId, NotificationType::MaintenanceUpdate, label + " was assigned to you.");
    }
    transaction.commit();
    return ticket;
}

MaintenanceRequest MaintenanceService::start(const User& actor, long long ticketId) {
    database::Transaction transaction(db_);
    MaintenanceRequest ticket = maintenance_.getById(ticketId);
    requireAssigneeOrAdmin(actor, ticket);
    ticket.startWork();
    maintenance_.update(ticket);
    audit_.record(actor, "MAINTENANCE_STARTED", "MAINTENANCE", ticketId);
    notifications_.notify(ticket.reportedBy(), NotificationType::MaintenanceUpdate,
                          "Work has started on ticket #" + std::to_string(ticketId) + " (" +
                              equipmentName(ticket.equipmentId()) + ").");
    transaction.commit();
    return ticket;
}

MaintenanceRequest MaintenanceService::resolve(const User& actor, long long ticketId, const std::string& note,
                                               bool repaired, const models::DateTime& now) {
    database::Transaction transaction(db_);
    MaintenanceRequest ticket = maintenance_.getById(ticketId);
    requireAssigneeOrAdmin(actor, ticket);
    if (repaired) {
        ticket.resolve(note, now);
    } else {
        ticket.markUnrepairable(note, now);
    }
    maintenance_.update(ticket);

    if (!repaired) {
        moveEquipmentTo(ticket.equipmentId(), EquipmentStatus::Retired);
    } else {
        // Only back in service if no OTHER ticket for this item is still open.
        bool otherOpenTickets = false;
        for (const MaintenanceRequest& other : maintenance_.findByEquipment(ticket.equipmentId())) {
            if (other.id() != ticketId && other.isOpen()) otherOpenTickets = true;
        }
        if (!otherOpenTickets) moveEquipmentTo(ticket.equipmentId(), EquipmentStatus::Available);
    }

    const std::string outcome = repaired ? "repaired" : "could not be repaired and was retired";
    audit_.record(actor, repaired ? "MAINTENANCE_RESOLVED" : "MAINTENANCE_UNREPAIRABLE", "MAINTENANCE",
                  ticketId, note);
    notifications_.notify(ticket.reportedBy(), NotificationType::MaintenanceUpdate,
                          equipmentName(ticket.equipmentId()) + " (ticket #" + std::to_string(ticketId) +
                              ") " + outcome + ": " + ticket.resolutionNote());
    transaction.commit();
    return ticket;
}

MaintenanceRequest MaintenanceService::escalate(const User& actor, long long ticketId) {
    actor.require(Permission::ManageMaintenance);
    MaintenanceRequest ticket = maintenance_.getById(ticketId);
    const std::string before = models::toString(ticket.priority());
    ++ticket;  // overloaded prefix ++: one level more urgent (stays at CRITICAL)
    maintenance_.update(ticket);
    audit_.record(actor, "MAINTENANCE_ESCALATED", "MAINTENANCE", ticketId,
                  before + " -> " + models::toString(ticket.priority()));
    return ticket;
}

}  // namespace crm::services
