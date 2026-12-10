// backend/src/services/ConflictDetection.cpp
#include "services/ConflictDetection.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

#include "exceptions/AppException.hpp"

namespace crm::services {

using models::Booking;
using models::DateTime;

int peakReservedUnits(const std::vector<Booking>& existing, const Booking& candidate) {
    // (time, change in units in use)
    std::vector<std::pair<DateTime, int>> events;
    for (const Booking& other : existing) {
        if (!candidate.overlapsWith(other)) continue;
        // Only the part inside the candidate's window matters.
        const auto shared = models::intersect(candidate.slot(), other.slot());
        events.emplace_back(shared->start(), +other.quantity());
        events.emplace_back(shared->end(), -other.quantity());
    }

    std::sort(events.begin(), events.end(), [](const auto& a, const auto& b) {
        if (a.first == b.first) return a.second < b.second;  // ends (-) before starts (+)
        return a.first < b.first;
    });

    int inUse = 0;
    int peak = 0;
    for (const auto& [time, change] : events) {
        inUse += change;
        peak = std::max(peak, inUse);
    }
    return peak;
}

void ensureNoConflict(const std::vector<Booking>& existing, const Booking& candidate,
                      int totalUnits) {
    if (totalUnits <= 0) {
        throw exceptions::EquipmentUnavailableException("This resource has no bookable units");
    }
    const int peak = peakReservedUnits(existing, candidate);
    if (peak + candidate.quantity() <= totalUnits) return;

    std::ostringstream message;
    if (candidate.resourceType() == models::ResourceType::Lab) {
        message << "The lab is already reserved during " << candidate.slot();
    } else {
        message << "Only " << std::max(0, totalUnits - peak) << " of " << totalUnits
                << " unit(s) are free during " << candidate.slot() << ", but "
                << candidate.quantity() << " were requested";
    }
    throw exceptions::BookingConflictException(message.str());
}

}  // namespace crm::services
