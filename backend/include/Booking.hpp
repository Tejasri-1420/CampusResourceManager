#pragma once
// A request to use some units of a resource between two times.
#include <string>

#include "DateTime.hpp"

namespace labops {

enum class BookingStatus { Pending, Approved, Rejected, Cancelled };

std::string bookingStatusToString(BookingStatus s);
BookingStatus bookingStatusFromString(const std::string& text);

// A struct is a class whose members are public by default. A booking is
// mostly data, so a struct with a few helper functions is enough.
struct Booking {
    int id = 0;
    int userId = 0;
    int resourceId = 0;
    int quantity = 1;
    DateTime start;
    DateTime end;
    std::string purpose;
    BookingStatus status = BookingStatus::Pending;
    std::string note;  // reason given when a booking is rejected

    // Filled in from the database view, for display only
    std::string userName;
    std::string resourceName;

    // Two time ranges overlap when each one starts before the other ends.
    bool overlaps(const DateTime& from, const DateTime& to) const { return start < to && from < end; }
    bool isActive() const {
        return status == BookingStatus::Pending || status == BookingStatus::Approved;
    }
};

}  // namespace labops
