#pragma once
// Problem reports and the technicians' repair queue.
#include <mutex>
#include <string>
#include <vector>

#include "Repositories.hpp"

namespace labops {

class MaintenanceService {
public:
    MaintenanceService(ResourceRepository& resources, TicketRepository& tickets)
        : resources_(resources), tickets_(tickets) {}

    // Anyone can report a problem. HIGH or CRITICAL takes the item out of service.
    Ticket report(const User& user, int resourceId, Priority priority, const std::string& problem);

    // Technicians and admins only:
    std::vector<Ticket> queue(const User& technician) const;  // unresolved tickets, most urgent first
    Ticket takeNext(const User& technician);                   // accept the ticket at the top of the queue
    Ticket accept(const User& technician, int ticketId);
    Ticket escalate(const User& technician, int ticketId);
    Ticket resolve(const User& technician, int ticketId, bool repaired, const std::string& workDone);

    std::vector<Ticket> myReports(const User& user) const;

private:
    void checkCanRepair(const User& user) const;

    ResourceRepository& resources_;
    TicketRepository& tickets_;
    std::mutex mutex_;  // two technicians can't accept the same ticket at once
};

}  // namespace labops
