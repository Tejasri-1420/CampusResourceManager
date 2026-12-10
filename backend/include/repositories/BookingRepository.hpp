// backend/include/repositories/BookingRepository.hpp
//
// The C++ Booking stores (resourceType, resourceId); the table stores
// lab_id OR equipment_id. This repository is the only place that knows
// about that difference.
#pragma once

#include <map>
#include <vector>

#include "models/Booking.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class BookingRepository : public Repository<models::Booking> {
public:
    using Repository::Repository;

    long long insert(models::Booking& booking) override;
    void update(const models::Booking& booking) override;  // status + decision

    // PENDING/APPROVED bookings of one resource whose time overlaps `slot`.
    // The SQL narrows the list using the indexes; ensureNoConflict() then
    // does the exact peak-usage calculation in C++.
    std::vector<models::Booking> findActiveOverlapping(models::ResourceType type,
                                                       long long resourceId,
                                                       const models::TimeSlot& slot) const;

    // Everything that occupies (or occupied) the resource in `slot`:
    // PENDING, APPROVED and COMPLETED. Used for schedules, where past
    // bookings must still show; conflict checks use findActiveOverlapping.
    std::vector<models::Booking> findScheduled(models::ResourceType type, long long resourceId,
                                               const models::TimeSlot& slot) const;

    std::vector<models::Booking> findByUser(long long userId) const;
    std::vector<models::Booking> findByStatus(models::BookingStatus status) const;
    int countActiveForUser(long long userId) const;  // for maxActiveBookings()

    // equipment id -> units held by APPROVED bookings at `moment` (std::map
    // so InventoryService can look up any item in O(log n)).
    std::map<long long, int> equipmentUnitsInUseAt(const models::DateTime& moment) const;
    // APPROVED bookings whose end time has passed (to be marked COMPLETED).
    std::vector<models::Booking> findApprovedEndedBefore(const models::DateTime& moment) const;
    // PENDING requests whose start time has passed (nobody approved them in time).
    std::vector<models::Booking> findPendingStartedBefore(const models::DateTime& moment) const;

protected:
    const char* tableName() const noexcept override { return "bookings"; }
    const char* selectColumns() const noexcept override {
        return "id, user_id, resource_type, lab_id, equipment_id, quantity, start_time, end_time, "
               "purpose, status, decided_by, decision_note, created_at";
    }
    const char* entityLabel() const noexcept override { return "Booking"; }
    models::Booking mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
