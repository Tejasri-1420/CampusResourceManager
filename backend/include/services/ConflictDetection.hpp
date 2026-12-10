// backend/include/services/ConflictDetection.hpp
//
// Booking conflict detection: the core business rule of the project.
//
// The question: "if we add `candidate`, will the resource ever be
// over-reserved?" For a lab the capacity is 1 (the whole room). For
// equipment it is the number of units.
//
// Why not just add up every overlapping booking? Example with 2 projectors:
//   A uses 1 projector 09-10, B uses 1 projector 11-12, candidate wants 1 for 09-12.
//   Simple sum: 1 + 1 + 1 = 3 > 2  -> wrongly rejected!
//   Reality   : at any single moment at most 1 other projector is in use,
//               so 1 + 1 = 2 <= 2 -> fine.
// So we compute the PEAK number of units in use at the same time
// (a "sweep-line" algorithm):
//   1. For every overlapping booking, add two events: (+units at start),
//      (-units at end), clipped to the candidate's window.
//   2. Sort events by time; at equal times process the "-" (end) first,
//      because a booking ending at 12:00 frees its units for one starting at 12:00.
//   3. Walk through the events keeping a running total; remember the maximum.
// Time complexity: O(k log k) for k overlapping bookings (the sort).
//
// These are free functions (no class needed: there is no state to keep).
#pragma once

#include <vector>

#include "models/Booking.hpp"

namespace crm::services {

// Peak units held by OTHER active bookings during the candidate's slot.
int peakReservedUnits(const std::vector<models::Booking>& existing,
                      const models::Booking& candidate);

// Throws BookingConflictException if candidate does not fit in totalUnits,
// or EquipmentUnavailableException if totalUnits <= 0.
void ensureNoConflict(const std::vector<models::Booking>& existing,
                      const models::Booking& candidate, int totalUnits);

}  // namespace crm::services
