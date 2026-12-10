#include "BookingService.hpp"

#include <algorithm>
#include <utility>

namespace labops {

int BookingService::peakUsage(const std::vector<Booking>& bookings) {
    // Turn every booking into two events: +quantity when it starts and
    // -quantity when it ends. Walking through the events in time order and
    // keeping a running total gives the number of units in use at each moment.
    std::vector<std::pair<DateTime, int>> events;
    for (const Booking& b : bookings) {
        events.push_back({b.start, +b.quantity});
        events.push_back({b.end, -b.quantity});
    }
    // At the same minute, ends (-) come before starts (+): a booking ending at
    // 10:00 and one starting at 10:00 don't overlap.
    std::sort(events.begin(), events.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first < b.first;
        return a.second < b.second;
    });

    int inUse = 0, peak = 0;
    for (const auto& event : events) {
        inUse += event.second;
        peak = std::max(peak, inUse);
    }
    return peak;
}

void BookingService::checkUnitsFree(const Resource& resource, int quantity, const DateTime& start,
                                    const DateTime& end) const {
    // Pending and approved bookings of this resource that overlap [start, end)
    std::vector<Booking> overlapping = bookings_.findWhere(
        "resource_id = ? AND status IN ('PENDING', 'APPROVED') AND start_time < ? AND end_time > ?",
        {std::to_string(resource.id()), end.toString(), start.toString()});

    int free = resource.units() - peakUsage(overlapping);
    if (quantity > free) {
        throw ConflictError("Only " + std::to_string(std::max(free, 0)) + " of " + std::to_string(resource.units()) +
                            " unit(s) of " + resource.name() + " are free from " + start.toString() + " to " +
                            end.toString());
    }
}

Booking BookingService::create(const User& user, int resourceId, int quantity, const DateTime& start,
                               const DateTime& end, const std::string& purpose) {
    if (!(start < end)) throw ValidationError("The end time must be after the start time");
    if (start < DateTime::now()) throw ValidationError("You can't book a time in the past");
    if (quantity < 1) throw ValidationError("Quantity must be at least 1");

    auto resource = resources_.findById(resourceId);
    if (!*resource) {  // our overloaded operator!
        throw ConflictError(resource->name() + " is " + statusToString(resource->status()) + " and cannot be booked");
    }
    if (!resource->canBeBookedBy(user)) throw PermissionError("Only staff can book a whole lab");
    if (quantity > resource->units()) {
        throw ValidationError("There are only " + std::to_string(resource->units()) + " unit(s) in total");
    }

    std::lock_guard<std::mutex> lock(mutex_);  // check and save as one step

    // Bookings that already ended don't count towards the limit
    int active = bookings_.countWhere("user_id = ? AND status IN ('PENDING', 'APPROVED') AND end_time > ?",
                                      {std::to_string(user.id()), DateTime::now().toString()});
    if (active >= user.maxActiveBookings()) {
        throw ValidationError("You already have " + std::to_string(active) + " active bookings (the limit for a " +
                              user.title() + " is " + std::to_string(user.maxActiveBookings()) + ")");
    }
    checkUnitsFree(*resource, quantity, start, end);

    Booking booking;
    booking.userId = user.id();
    booking.resourceId = resourceId;
    booking.quantity = quantity;
    booking.start = start;
    booking.end = end;
    booking.purpose = purpose;
    // Polymorphism: Student says yes, everyone else says no
    booking.status = user.needsApproval() ? BookingStatus::Pending : BookingStatus::Approved;
    return bookings_.findById(bookings_.add(booking));
}

Booking BookingService::findPending(const User& approver, int bookingId) const {
    if (!approver.canApprove()) throw PermissionError("Only faculty and admins can approve bookings");
    Booking booking = bookings_.findById(bookingId);
    if (booking.status != BookingStatus::Pending) throw ConflictError("This booking is no longer waiting");
    return booking;
}

Booking BookingService::approve(const User& approver, int bookingId) {
    Booking booking = findPending(approver, bookingId);
    auto resource = resources_.findById(booking.resourceId);
    if (!*resource) {  // it may have broken since the request was made
        throw ConflictError(resource->name() + " is " + statusToString(resource->status()) + " and cannot be booked");
    }
    bookings_.setStatus(bookingId, BookingStatus::Approved);
    return bookings_.findById(bookingId);
}

Booking BookingService::reject(const User& approver, int bookingId, const std::string& reason) {
    findPending(approver, bookingId);
    if (reason.empty()) throw ValidationError("Please give a reason");
    bookings_.setStatus(bookingId, BookingStatus::Rejected, reason);
    return bookings_.findById(bookingId);
}

Booking BookingService::cancel(const User& user, int bookingId) {
    Booking booking = bookings_.findById(bookingId);
    if (booking.userId != user.id()) throw PermissionError("You can only cancel your own bookings");
    if (!booking.isActive()) throw ConflictError("This booking is already closed");
    bookings_.setStatus(bookingId, BookingStatus::Cancelled);
    return bookings_.findById(bookingId);
}

std::vector<Booking> BookingService::myBookings(const User& user) const {
    return bookings_.findWhere("user_id = ?", {std::to_string(user.id())}, "start_time DESC");
}

std::vector<Booking> BookingService::waitingForApproval(const User& approver) const {
    if (!approver.canApprove()) throw PermissionError("Only faculty and admins can approve bookings");
    return bookings_.findWhere("status = 'PENDING'", {}, "start_time");
}

}  // namespace labops
