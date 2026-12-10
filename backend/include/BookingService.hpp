#pragma once
// The booking rules: conflict detection, limits and approvals.
#include <mutex>
#include <string>
#include <vector>

#include "Repositories.hpp"

namespace labops {

class BookingService {
public:
    BookingService(ResourceRepository& resources, BookingRepository& bookings)
        : resources_(resources), bookings_(bookings) {}

    Booking create(const User& user, int resourceId, int quantity, const DateTime& start, const DateTime& end,
                   const std::string& purpose);
    Booking approve(const User& approver, int bookingId);
    Booking reject(const User& approver, int bookingId, const std::string& reason);
    Booking cancel(const User& user, int bookingId);

    std::vector<Booking> myBookings(const User& user) const;
    std::vector<Booking> waitingForApproval(const User& approver) const;

    // The most units in use at the same moment, across the given bookings.
    // Static: it only needs its argument (used by create() and by the tests).
    static int peakUsage(const std::vector<Booking>& bookings);

private:
    void checkUnitsFree(const Resource& resource, int quantity, const DateTime& start, const DateTime& end) const;
    Booking findPending(const User& approver, int bookingId) const;

    ResourceRepository& resources_;
    BookingRepository& bookings_;
    std::mutex mutex_;  // two people can't book the last unit at the same moment
};

}  // namespace labops
