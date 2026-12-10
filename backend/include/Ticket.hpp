#pragma once
// A repair ticket: someone reports a problem, a technician fixes it.
#include <string>

#include "DateTime.hpp"

namespace labops {

enum class Priority { Low = 1, Medium = 2, High = 3, Critical = 4 };
enum class TicketStatus { Open, InProgress, Resolved };

std::string priorityToString(Priority p);  // "LOW" ... "CRITICAL"
Priority priorityFromString(const std::string& text);
std::string ticketStatusToString(TicketStatus s);
TicketStatus ticketStatusFromString(const std::string& text);

struct Ticket {
    int id = 0;
    int resourceId = 0;
    int reportedBy = 0;
    int technicianId = 0;  // 0 = nobody has accepted it yet
    Priority priority = Priority::Medium;
    TicketStatus status = TicketStatus::Open;
    std::string problem;
    std::string resolution;
    DateTime reportedAt;

    // For display only (from the database view)
    std::string resourceName;
    std::string reporterName;
    std::string technicianName;

    // Unit II: operator overloading
    Ticket& operator++();    // ++ticket  : raise the priority one level (escalate)
    Ticket operator++(int);  // ticket++  : same, but returns the old value

    // "a < b" means a is LESS urgent than b. std::priority_queue uses this to
    // keep the most urgent ticket on top.
    bool operator<(const Ticket& other) const;
};

}  // namespace labops
