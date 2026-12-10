// backend/src/services/BookingService.cpp
#include "services/BookingService.hpp"

#include <algorithm>
#include <iterator>
#include <sstream>

#include "database/Transaction.hpp"
#include "exceptions/AppException.hpp"
#include "services/ConflictDetection.hpp"

namespace crm::services {

using exceptions::EquipmentUnavailableException;
using exceptions::InvalidStateTransitionException;
using exceptions::UnauthorizedAccessException;
using exceptions::ValidationException;
using models::Booking;
using models::BookingStatus;
using models::DateTime;
using models::NotificationType;
using models::Permission;
using models::ResourceType;
using models::User;

namespace {

std::string describeSlot(const models::TimeSlot& slot) {
    std::ostringstream text;
    text << slot;  // TimeSlot's overloaded operator<<
    return text.str();
}

}  // namespace

BookingService::BookingService(database::Database& db, repositories::BookingRepository& bookings,
                               repositories::EquipmentRepository& equipment,
                               repositories::LabRepository& labs, NotificationService& notifications,
                               AuditTrail& audit)
    : db_(db), bookings_(bookings), equipment_(equipment), labs_(labs), notifications_(notifications),
      audit_(audit) {}

std::string BookingService::describeResource(const Booking& booking) const {
    if (booking.resourceType() == ResourceType::Lab) {
        const auto lab = labs_.findById(booking.resourceId());
        return lab ? lab->code() + " " + lab->name() : "Lab #" + std::to_string(booking.resourceId());
    }
    const auto item = equipment_.findById(booking.resourceId());
    const std::string name = item ? item->name() : "Equipment #" + std::to_string(booking.resourceId());
    return name + " x" + std::to_string(booking.quantity());
}

int BookingService::bookableUnits(const Booking& booking) const {
    if (booking.resourceType() == ResourceType::Lab) {
        const models::Lab lab = labs_.getById(booking.resourceId());
        if (!lab.isActive()) throw EquipmentUnavailableException(lab.code() + " is not accepting bookings");
        if (!lab.isOpenDuring(booking.slot())) {
            throw ValidationException(lab.code() + " is open " + lab.openTime() + "-" + lab.closeTime() +
                                      "; a booking must fit inside one day's opening hours");
        }
        return 1;  // a lab is one indivisible resource
    }
    const models::Equipment item = equipment_.getById(booking.resourceId());
    if (!item) {  // Equipment::operator! -> "cannot be booked"
        throw EquipmentUnavailableException(item.name() + " is " + models::toString(item.status()) +
                                            " and cannot be booked");
    }
    if (booking.quantity() > item.quantityTotal()) {
        throw ValidationException("Only " + std::to_string(item.quantityTotal()) + " unit(s) of " +
                                  item.name() + " exist");
    }
    return item.quantityTotal();
}

// ------------------------------------------------------------------ create

Booking BookingService::create(const User& actor, const BookingRequest& request, const DateTime& now) {
    actor.require(request.resourceType == ResourceType::Lab ? Permission::ReserveLab
                                                            : Permission::CreateEquipmentBooking);
    const models::TimeSlot& slot = request.slot;
    if (!(now < slot.start())) throw ValidationException("A booking must start in the future");
    if (slot.start() - now > kMaxDaysAhead * 24LL * 60) {
        throw ValidationException("Bookings can be made at most " + std::to_string(kMaxDaysAhead) +
                                  " days in advance");
    }
    if (request.resourceType == ResourceType::Equipment && slot.durationMinutes() > kMaxEquipmentMinutes) {
        throw ValidationException("Equipment can be booked for at most 3 days at a time");
    }
    // Bring statuses up to date first: a booking that has already ended (or a
    // request whose start passed unapproved) is no longer "active", even if
    // no list page has marked it COMPLETED / CANCELLED yet.
    completeFinished(now);
    expireStaleRequests(now);
    if (bookings_.countActiveForUser(actor.id()) >= actor.maxActiveBookings()) {
        throw ValidationException("You already have " + std::to_string(actor.maxActiveBookings()) +
                                  " active bookings, the limit for " + actor.roleName() + " accounts");
    }

    Booking booking(0, actor.id(), request.resourceType, request.resourceId, request.quantity, slot,
                    request.purpose, BookingStatus::Pending, now);
    // Staff (anyone who may approve bookings) are approved straight away.
    const bool autoApprove = actor.can(Permission::ApproveBookings);

    database::Transaction transaction(db_);  // check + insert happen as ONE unit
    const int totalUnits = bookableUnits(booking);
    ensureNoConflict(bookings_.findActiveOverlapping(booking.resourceType(), booking.resourceId(), slot),
                     booking, totalUnits);
    if (autoApprove) booking.approve(actor.id(), "Approved automatically (staff booking)");
    bookings_.insert(booking);

    const std::string what = describeResource(booking) + ", " + describeSlot(slot);
    audit_.record(actor, "BOOKING_CREATED", "BOOKING", booking.id(), what);
    notifications_.notify(actor.id(), NotificationType::BookingCreated,
                          autoApprove ? "Booking #" + std::to_string(booking.id()) + " confirmed: " + what
                                      : "Request #" + std::to_string(booking.id()) + " submitted: " + what +
                                            ". It is waiting for approval.");
    transaction.commit();
    return booking;
}

// --------------------------------------------------------- approve / reject

Booking BookingService::approve(const User& actor, long long bookingId, const std::string& note,
                                const DateTime& now) {
    actor.require(Permission::ApproveBookings);
    database::Transaction transaction(db_);
    Booking booking = bookings_.getById(bookingId);
    if (booking.userId() == actor.id()) {
        throw UnauthorizedAccessException("You cannot approve your own booking");
    }
    if (!booking.canTransitionTo(BookingStatus::Approved)) {
        throw InvalidStateTransitionException("Only pending bookings can be approved (this one is " +
                                              models::toString(booking.status()) + ")");
    }
    if (!(now < booking.slot().start())) {
        throw InvalidStateTransitionException("This booking's start time has already passed");
    }
    // Things may have changed since the request: re-check everything.
    ensureNoConflict(bookings_.findActiveOverlapping(booking.resourceType(), booking.resourceId(),
                                                     booking.slot()),
                     booking, bookableUnits(booking));
    booking.approve(actor.id(), note);
    bookings_.update(booking);

    audit_.record(actor, "BOOKING_APPROVED", "BOOKING", bookingId, note);
    notifications_.notify(booking.userId(), NotificationType::BookingApproved,
                          "Your booking #" + std::to_string(bookingId) + " (" + describeResource(booking) +
                              ", " + describeSlot(booking.slot()) + ") was approved by " + actor.fullName() + ".");
    transaction.commit();
    return booking;
}

Booking BookingService::reject(const User& actor, long long bookingId, const std::string& reason) {
    actor.require(Permission::ApproveBookings);
    database::Transaction transaction(db_);
    Booking booking = bookings_.getById(bookingId);
    if (booking.userId() == actor.id()) {
        throw UnauthorizedAccessException("You cannot reject your own booking; cancel it instead");
    }
    booking.reject(actor.id(), reason);  // needs a reason; only from PENDING
    bookings_.update(booking);

    audit_.record(actor, "BOOKING_REJECTED", "BOOKING", bookingId, booking.decisionNote());
    notifications_.notify(booking.userId(), NotificationType::BookingRejected,
                          "Your booking #" + std::to_string(bookingId) + " (" + describeResource(booking) +
                              ") was rejected: " + booking.decisionNote());
    transaction.commit();
    return booking;
}

// ------------------------------------------------------------------ cancel

Booking BookingService::cancel(const User& actor, long long bookingId, const DateTime& now) {
    database::Transaction transaction(db_);
    Booking booking = bookings_.getById(bookingId);
    const bool ownBooking = booking.userId() == actor.id();
    // Your own: CANCEL_OWN_BOOKING. Someone else's: only booking oversight
    // (VIEW_ALL_BOOKINGS, administrators).
    actor.require(ownBooking ? Permission::CancelOwnBooking : Permission::ViewAllBookings);
    booking.cancel(now);  // approved bookings only before they start
    bookings_.update(booking);

    audit_.record(actor, "BOOKING_CANCELLED", "BOOKING", bookingId, describeResource(booking));
    notifications_.notify(booking.userId(), NotificationType::BookingCancelled,
                          "Booking #" + std::to_string(bookingId) + " (" + describeResource(booking) +
                              ") was cancelled" + (ownBooking ? "." : " by " + actor.fullName() + "."));
    transaction.commit();
    return booking;
}

// ----------------------------------------------------------------- reading

Booking BookingService::get(const User& actor, long long bookingId) const {
    Booking booking = bookings_.getById(bookingId);
    const bool allowed = booking.userId() == actor.id() || actor.can(Permission::ApproveBookings) ||
                         actor.can(Permission::ViewAllBookings);
    if (!allowed) throw UnauthorizedAccessException("You can only view your own bookings");
    return booking;
}

int BookingService::completeFinished(const DateTime& now) {
    database::Transaction transaction(db_);
    std::vector<Booking> finished = bookings_.findApprovedEndedBefore(now);
    for (Booking& booking : finished) {
        booking.complete(now);
        bookings_.update(booking);
    }
    transaction.commit();
    return static_cast<int>(finished.size());
}

int BookingService::expireStaleRequests(const DateTime& now) {
    database::Transaction transaction(db_);
    std::vector<Booking> stale = bookings_.findPendingStartedBefore(now);
    for (Booking& booking : stale) {
        booking.expire(now);
        bookings_.update(booking);
        notifications_.notify(booking.userId(), NotificationType::BookingCancelled,
                              "Request #" + std::to_string(booking.id()) + " (" + describeResource(booking) +
                                  ") expired because it was not approved before " +
                                  booking.slot().start().toString() + ".");
    }
    transaction.commit();
    return static_cast<int>(stale.size());
}

std::vector<Booking> BookingService::listMine(const User& actor, const DateTime& now) {
    completeFinished(now);
    expireStaleRequests(now);
    return bookings_.findByUser(actor.id());
}

std::vector<Booking> BookingService::listPendingApprovals(const User& actor, const DateTime& now) {
    actor.require(Permission::ApproveBookings);
    completeFinished(now);
    expireStaleRequests(now);
    const std::vector<Booking> pending = bookings_.findByStatus(BookingStatus::Pending);
    std::vector<Booking> others;  // your own requests are not yours to approve
    std::copy_if(pending.begin(), pending.end(), std::back_inserter(others),
                 [&actor](const Booking& booking) { return booking.userId() != actor.id(); });
    return others;
}

std::vector<Booking> BookingService::listAll(const User& actor, std::optional<BookingStatus> status,
                                             const DateTime& now) {
    actor.require(Permission::ViewAllBookings);
    completeFinished(now);
    expireStaleRequests(now);
    return status ? bookings_.findByStatus(*status) : bookings_.findAll();
}

}  // namespace crm::services
