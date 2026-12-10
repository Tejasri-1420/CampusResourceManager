// backend/include/models/TimeSlot.hpp
//
// A half-open time range [start, end): it includes `start` but not `end`.
// So 10:00-12:00 and 12:00-14:00 do NOT overlap - one lab session can begin
// exactly when the previous one finishes.
//
// TimeSlot is an Abstract Data Type: callers use overlaps(), contains(),
// durationMinutes() and never touch the two DateTime fields directly.
// The constructor guarantees the invariant  start < end.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

#include "models/DateTime.hpp"

namespace crm::models {

class TimeSlot {
public:
    TimeSlot(const DateTime& start, const DateTime& end);  // throws if end <= start
    static TimeSlot parse(const std::string& start, const std::string& end);

    const DateTime& start() const noexcept { return start_; }
    const DateTime& end() const noexcept { return end_; }
    long long durationMinutes() const noexcept { return end_ - start_; }

    // The core of booking conflict detection. Two ranges overlap exactly when
    // each one starts before the other ends.
    bool overlaps(const TimeSlot& other) const noexcept {
        return start_ < other.end_ && other.start_ < end_;
    }

    bool contains(const DateTime& moment) const noexcept {
        return start_ <= moment && moment < end_;
    }

    bool operator==(const TimeSlot& other) const noexcept {
        return start_ == other.start_ && end_ == other.end_;
    }
    bool operator!=(const TimeSlot& other) const noexcept { return !(*this == other); }

    // FRIEND FUNCTIONS: not members, but allowed to read start_/end_.
    // intersect() returns the shared part of two slots, or nothing.
    friend std::optional<TimeSlot> intersect(const TimeSlot& a, const TimeSlot& b);
    friend std::ostream& operator<<(std::ostream& out, const TimeSlot& slot);

private:
    DateTime start_;
    DateTime end_;
};

// A friend declaration inside a class does not make the function visible to
// normal name lookup, so we also declare it here at namespace level.
std::optional<TimeSlot> intersect(const TimeSlot& a, const TimeSlot& b);

}  // namespace crm::models
