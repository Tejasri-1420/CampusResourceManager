#include "MaintenanceService.hpp"

#include <queue>

namespace labops {

void MaintenanceService::checkCanRepair(const User& user) const {
    if (!user.canRepair()) throw PermissionError("Only technicians and admins can work on repairs");
}

Ticket MaintenanceService::report(const User& user, int resourceId, Priority priority, const std::string& problem) {
    if (problem.empty()) throw ValidationError("Please describe the problem");
    auto resource = resources_.findById(resourceId);
    if (resource->status() == Status::Retired) throw ConflictError(resource->name() + " has been retired");

    Ticket ticket;
    ticket.resourceId = resourceId;
    ticket.reportedBy = user.id();
    ticket.priority = priority;
    ticket.problem = problem;
    ticket.reportedAt = DateTime::now();
    int id = tickets_.add(ticket);

    if (priority >= Priority::High) resources_.setStatus(resourceId, Status::Damaged);
    return tickets_.findById(id);
}

std::vector<Ticket> MaintenanceService::queue(const User& technician) const {
    checkCanRepair(technician);
    // std::priority_queue keeps the "largest" ticket on top. Ticket::operator<
    // decides what "largest" means: highest priority, then oldest.
    std::priority_queue<Ticket> pq;
    for (const Ticket& t : tickets_.findWhere("status != 'RESOLVED'")) pq.push(t);

    std::vector<Ticket> ordered;
    while (!pq.empty()) {
        ordered.push_back(pq.top());
        pq.pop();
    }
    return ordered;
}

Ticket MaintenanceService::takeNext(const User& technician) {
    for (const Ticket& t : queue(technician)) {
        if (t.status == TicketStatus::Open) return accept(technician, t.id);  // first open = most urgent
    }
    throw NotFoundError("There are no open tickets");
}

Ticket MaintenanceService::accept(const User& technician, int ticketId) {
    checkCanRepair(technician);
    std::lock_guard<std::mutex> lock(mutex_);
    Ticket ticket = tickets_.findById(ticketId);
    if (ticket.status != TicketStatus::Open) throw ConflictError("Someone has already accepted this ticket");
    ticket.technicianId = technician.id();
    ticket.status = TicketStatus::InProgress;
    tickets_.update(ticket);
    return tickets_.findById(ticketId);
}

Ticket MaintenanceService::escalate(const User& technician, int ticketId) {
    checkCanRepair(technician);
    Ticket ticket = tickets_.findById(ticketId);
    if (ticket.status == TicketStatus::Resolved) throw ConflictError("This ticket is already resolved");
    if (ticket.priority == Priority::Critical) throw ConflictError("This ticket is already critical");
    ++ticket;  // our overloaded operator++
    tickets_.update(ticket);
    if (ticket.priority >= Priority::High) resources_.setStatus(ticket.resourceId, Status::Damaged);
    return tickets_.findById(ticketId);
}

Ticket MaintenanceService::resolve(const User& technician, int ticketId, bool repaired, const std::string& workDone) {
    checkCanRepair(technician);
    Ticket ticket = tickets_.findById(ticketId);
    if (ticket.status != TicketStatus::InProgress) throw ConflictError("Accept the ticket before resolving it");
    if (ticket.technicianId != technician.id() && !technician.canManage()) {
        throw PermissionError("This ticket belongs to another technician");
    }
    if (workDone.empty()) throw ValidationError("Please describe the work done");

    ticket.status = TicketStatus::Resolved;
    ticket.resolution = workDone;
    tickets_.update(ticket);
    // Repaired: back in service. Not repairable: retired for good.
    resources_.setStatus(ticket.resourceId, repaired ? Status::Available : Status::Retired);
    return tickets_.findById(ticketId);
}

std::vector<Ticket> MaintenanceService::myReports(const User& user) const {
    return tickets_.findWhere("reported_by = ?", {std::to_string(user.id())}, "id DESC");
}

}  // namespace labops
