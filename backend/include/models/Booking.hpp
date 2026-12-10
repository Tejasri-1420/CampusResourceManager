// backend/include/models/Booking.hpp
//
// A request to use a lab (whole room) or some units of an equipment item
// during a TimeSlot.
//
// Booking state machine (enforced here, in C++):
//
//   PENDING --approve()--> APPROVED --complete()--> COMPLETED   (after the end)
//      |                      |
//      |--reject()--> REJECTED
//      |                      |
//      +--cancel()--> CANCELLED <--cancel()-- (APPROVED, only before it starts)
//
// REJECTED, CANCELLED and COMPLETED are final. Any other change throws
// InvalidStateTransitionException (HTTP 409).
//
// Who may approve/cancel is checked by BookingService (Phase 4), which knows
// the acting User; this class only knows the rules of the booking itself.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

#include "models/DateTime.hpp"
#include "models/Enums.hpp"
#include "models/PersistentEntity.hpp"
#include "models/TimeSlot.hpp"

namespace crm::models {

class Booking : public PersistentEntity {
public:
    static constexpr std::size_t kMaxPurposeLength = 500;

    Booking(long long id, long long userId, ResourceType resourceType, long long resourceId,
            int quantity, TimeSlot slot, std::string purpose,
            BookingStatus status = BookingStatus::Pending, DateTime createdAt = DateTime::now());

    long long userId() const noexcept { return userId_; }
    ResourceType resourceType() const noexcept { return resourceType_; }
    long long resourceId() const noexcept { return resourceId_; }
    int quantity() const noexcept { return quantity_; }
    const TimeSlot& slot() const noexcept { return slot_; }
    const std::string& purpose() const noexcept { return purpose_; }
    BookingStatus status() const noexcept { return status_; }
    const std::optional<long long>& decidedBy() const noexcept { return decidedBy_; }
    const std::string& decisionNote() const noexcept { return decisionNote_; }
    const DateTime& createdAt() const noexcept { return createdAt_; }

    // PENDING or APPROVED: still holds (or wants) the resource.
    bool isActive() const noexcept {
        return status_ == BookingStatus::Pending || status_ == BookingStatus::Approved;
    }

    bool usesSameResourceAs(const Booking& other) const noexcept {
        return resourceType_ == other.resourceType_ && resourceId_ == other.resourceId_;
    }

    // Same resource, both active, time slots overlap, and not the same booking.
    bool overlapsWith(const Booking& other) const noexcept;

    bool canTransitionTo(BookingStatus next) const noexcept;

    void approve(long long approverId, const std::string& note = "");
    void reject(long long approverId, const std::string& reason);  // reason is required
    void cancel(const DateTime& now);
    void complete(const DateTime& now);
    // A PENDING request nobody approved before its start time -> CANCELLED,
    // with an explanatory note. Throws if it is not pending or hasn't started.
    void expire(const DateTime& now);

    // Used only by the repository when loading an existing row.
    void restoreDecision(std::optional<long long> decidedBy, std::string note);

    friend std::ostream& operator<<(std::ostream& out, const Booking& booking);

private:
    void requireTransition(BookingStatus next) const;  // throws if not allowed

    long long userId_;
    ResourceType resourceType_;
    long long resourceId_;
    int quantity_;
    TimeSlot slot_;
    std::string purpose_;
    BookingStatus status_;
    std::optional<long long> decidedBy_;
    std::string decisionNote_;
    DateTime createdAt_;
};

}  // namespace crm::models
