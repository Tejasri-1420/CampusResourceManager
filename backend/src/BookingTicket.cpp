// Small helper functions for Booking and Ticket.
#include "Booking.hpp"
#include "Errors.hpp"
#include "Ticket.hpp"

namespace labops {

std::string bookingStatusToString(BookingStatus s) {
    switch (s) {
        case BookingStatus::Pending: return "PENDING";
        case BookingStatus::Approved: return "APPROVED";
        case BookingStatus::Rejected: return "REJECTED";
        case BookingStatus::Cancelled: return "CANCELLED";
    }
    return "PENDING";
}

BookingStatus bookingStatusFromString(const std::string& text) {
    if (text == "PENDING") return BookingStatus::Pending;
    if (text == "APPROVED") return BookingStatus::Approved;
    if (text == "REJECTED") return BookingStatus::Rejected;
    if (text == "CANCELLED") return BookingStatus::Cancelled;
    throw ValidationError("Unknown booking status: " + text);
}

std::string priorityToString(Priority p) {
    switch (p) {
        case Priority::Low: return "LOW";
        case Priority::Medium: return "MEDIUM";
        case Priority::High: return "HIGH";
        case Priority::Critical: return "CRITICAL";
    }
    return "MEDIUM";
}

Priority priorityFromString(const std::string& text) {
    if (text == "LOW") return Priority::Low;
    if (text == "MEDIUM") return Priority::Medium;
    if (text == "HIGH") return Priority::High;
    if (text == "CRITICAL") return Priority::Critical;
    throw ValidationError("Priority must be LOW, MEDIUM, HIGH or CRITICAL");
}

std::string ticketStatusToString(TicketStatus s) {
    switch (s) {
        case TicketStatus::Open: return "OPEN";
        case TicketStatus::InProgress: return "IN_PROGRESS";
        case TicketStatus::Resolved: return "RESOLVED";
    }
    return "OPEN";
}

TicketStatus ticketStatusFromString(const std::string& text) {
    if (text == "OPEN") return TicketStatus::Open;
    if (text == "IN_PROGRESS") return TicketStatus::InProgress;
    if (text == "RESOLVED") return TicketStatus::Resolved;
    throw ValidationError("Unknown ticket status: " + text);
}

Ticket& Ticket::operator++() {
    if (priority != Priority::Critical) {
        // static_cast converts between the enum and its number (Unit IV: casts)
        priority = static_cast<Priority>(static_cast<int>(priority) + 1);
    }
    return *this;  // "this" points to the object the operator was called on
}

Ticket Ticket::operator++(int) {
    Ticket old = *this;
    ++(*this);
    return old;
}

bool Ticket::operator<(const Ticket& other) const {
    if (priority != other.priority) return priority < other.priority;
    // Same priority: the NEWER ticket is "less urgent", so older ones come first.
    return other.reportedAt < reportedAt || (reportedAt == other.reportedAt && other.id < id);
}

}  // namespace labops
