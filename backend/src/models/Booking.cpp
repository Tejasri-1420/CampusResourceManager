// backend/src/models/Booking.cpp
#include "models/Booking.hpp"

#include <ostream>
#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::InvalidStateTransitionException;
using exceptions::ValidationException;

Booking::Booking(long long id, long long userId, ResourceType resourceType, long long resourceId,
                 int quantity, TimeSlot slot, std::string purpose, BookingStatus status,
                 DateTime createdAt)
    : PersistentEntity(id),
      userId_(userId),
      resourceType_(resourceType),
      resourceId_(resourceId),
      quantity_(quantity),
      slot_(slot),
      purpose_(util::trim(purpose)),
      status_(status),
      createdAt_(createdAt) {
    if (userId_ <= 0) throw ValidationException("A booking must belong to a user");
    if (resourceId_ <= 0) throw ValidationException("A booking must reference a lab or equipment");
    if (quantity_ < 1) throw ValidationException("Quantity must be at least 1");
    if (resourceType_ == ResourceType::Lab && quantity_ != 1) {
        throw ValidationException("A lab booking reserves the whole lab, so quantity must be 1");
    }
    if (purpose_.size() > kMaxPurposeLength) throw ValidationException("Purpose is too long");
}

bool Booking::overlapsWith(const Booking& other) const noexcept {
    const bool sameBooking =
        this == &other || (isPersisted() && other.isPersisted() && id() == other.id());
    return !sameBooking && usesSameResourceAs(other) && isActive() && other.isActive() &&
           slot_.overlaps(other.slot_);
}

bool Booking::canTransitionTo(BookingStatus next) const noexcept {
    using S = BookingStatus;
    switch (status_) {
        case S::Pending:
            return next == S::Approved || next == S::Rejected || next == S::Cancelled;
        case S::Approved:
            return next == S::Cancelled || next == S::Completed;
        case S::Rejected:
        case S::Cancelled:
        case S::Completed:
            return false;
    }
    return false;
}

void Booking::requireTransition(BookingStatus next) const {
    if (!canTransitionTo(next)) {
        throw InvalidStateTransitionException("Booking cannot change from " + toString(status_) +
                                              " to " + toString(next));
    }
}

// Each action checks everything FIRST and changes fields LAST, so if it
// throws, the booking is left exactly as it was ("strong exception guarantee").

void Booking::approve(long long approverId, const std::string& note) {
    if (approverId <= 0) throw ValidationException("Approver id is required");
    requireTransition(BookingStatus::Approved);
    status_ = BookingStatus::Approved;
    decidedBy_ = approverId;
    decisionNote_ = util::trim(note);
}

void Booking::reject(long long approverId, const std::string& reason) {
    if (approverId <= 0) throw ValidationException("Approver id is required");
    const std::string cleaned = util::trim(reason);
    if (cleaned.empty()) throw ValidationException("Please give a reason for rejecting");
    requireTransition(BookingStatus::Rejected);
    status_ = BookingStatus::Rejected;
    decidedBy_ = approverId;
    decisionNote_ = cleaned;
}

void Booking::cancel(const DateTime& now) {
    requireTransition(BookingStatus::Cancelled);
    if (status_ == BookingStatus::Approved && now >= slot_.start()) {
        throw InvalidStateTransitionException(
            "An approved booking cannot be cancelled after it has started");
    }
    status_ = BookingStatus::Cancelled;
}

void Booking::complete(const DateTime& now) {
    requireTransition(BookingStatus::Completed);
    if (now < slot_.end()) {
        throw InvalidStateTransitionException("A booking cannot be completed before it ends");
    }
    status_ = BookingStatus::Completed;
}

void Booking::expire(const DateTime& now) {
    if (status_ != BookingStatus::Pending) {
        throw InvalidStateTransitionException("Only pending requests can expire");
    }
    if (now < slot_.start()) {
        throw InvalidStateTransitionException("A request can only expire once its start time has passed");
    }
    status_ = BookingStatus::Cancelled;
    decisionNote_ = "Expired: not approved before the start time";
}

void Booking::restoreDecision(std::optional<long long> decidedBy, std::string note) {
    decidedBy_ = decidedBy;
    decisionNote_ = std::move(note);
}

std::ostream& operator<<(std::ostream& out, const Booking& booking) {
    out << "Booking#" << booking.id() << ' ' << toString(booking.resourceType_) << '#'
        << booking.resourceId_;
    if (booking.resourceType_ == ResourceType::Equipment) out << " x" << booking.quantity_;
    return out << ' ' << booking.slot_ << " [" << toString(booking.status_) << "] by user#"
               << booking.userId_;
}

}  // namespace crm::models
