// backend/src/models/TimeSlot.cpp
#include "models/TimeSlot.hpp"

#include <algorithm>
#include <ostream>

#include "exceptions/AppException.hpp"

namespace crm::models {

TimeSlot::TimeSlot(const DateTime& start, const DateTime& end) : start_(start), end_(end) {
    if (!(start_ < end_)) {
        throw exceptions::ValidationException("End time (" + end_.toString() +
                                              ") must be after start time (" +
                                              start_.toString() + ")");
    }
}

TimeSlot TimeSlot::parse(const std::string& start, const std::string& end) {
    return TimeSlot(DateTime::parse(start), DateTime::parse(end));
}

std::optional<TimeSlot> intersect(const TimeSlot& a, const TimeSlot& b) {
    if (!a.overlaps(b)) return std::nullopt;
    return TimeSlot(std::max(a.start_, b.start_), std::min(a.end_, b.end_));
}

std::ostream& operator<<(std::ostream& out, const TimeSlot& slot) {
    return out << slot.start_ << " to " << slot.end_;
}

}  // namespace crm::models
