// backend/tests/test_booking.cpp
#include <gtest/gtest.h>

#include <vector>

#include "exceptions/AppException.hpp"
#include "models/Booking.hpp"
#include "services/ConflictDetection.hpp"

using namespace crm::models;
using crm::exceptions::BookingConflictException;
using crm::exceptions::EquipmentUnavailableException;
using crm::exceptions::InvalidStateTransitionException;
using crm::exceptions::ValidationException;
using crm::services::ensureNoConflict;
using crm::services::peakReservedUnits;

namespace {

TimeSlot at(const char* start, const char* end) {
    return TimeSlot::parse(std::string("2026-11-20 ") + start, std::string("2026-11-20 ") + end);
}

Booking labBooking(long long id, const char* start, const char* end,
                   BookingStatus status = BookingStatus::Approved, long long labId = 1) {
    return Booking(id, 10 + id, ResourceType::Lab, labId, 1, at(start, end), "Lab session", status);
}

Booking kitBooking(long long id, int units, const char* start, const char* end,
                   BookingStatus status = BookingStatus::Approved) {
    return Booking(id, 10 + id, ResourceType::Equipment, 5, units, at(start, end), "Project", status);
}

const DateTime kBefore = DateTime::parse("2026-11-19 09:00");
const DateTime kDuring = DateTime::parse("2026-11-20 10:30");
const DateTime kAfter = DateTime::parse("2026-11-20 18:00");

}  // namespace

// ------------------------------------------------------------- validation

TEST(BookingTest, ValidatesFields) {
    EXPECT_THROW(Booking(0, 0, ResourceType::Lab, 1, 1, at("10:00", "11:00"), ""), ValidationException);
    EXPECT_THROW(Booking(0, 1, ResourceType::Lab, 0, 1, at("10:00", "11:00"), ""), ValidationException);
    EXPECT_THROW(Booking(0, 1, ResourceType::Equipment, 5, 0, at("10:00", "11:00"), ""),
                 ValidationException);
    EXPECT_THROW(Booking(0, 1, ResourceType::Lab, 1, 2, at("10:00", "11:00"), ""), ValidationException);
    EXPECT_THROW(Booking(0, 1, ResourceType::Lab, 1, 1, at("10:00", "11:00"),
                         std::string(Booking::kMaxPurposeLength + 1, 'x')),
                 ValidationException);
    const Booking ok(0, 1, ResourceType::Equipment, 5, 3, at("10:00", "11:00"), "  Robotics  ");
    EXPECT_EQ(ok.status(), BookingStatus::Pending);
    EXPECT_EQ(ok.purpose(), "Robotics");
}

// ---------------------------------------------------------- state machine

TEST(BookingStateTest, ApproveThenComplete) {
    Booking booking = labBooking(1, "10:00", "12:00", BookingStatus::Pending);
    booking.approve(99, "ok");
    EXPECT_EQ(booking.status(), BookingStatus::Approved);
    EXPECT_EQ(booking.decidedBy(), 99);
    EXPECT_THROW(booking.complete(kDuring), InvalidStateTransitionException);  // not over yet
    booking.complete(kAfter);
    EXPECT_EQ(booking.status(), BookingStatus::Completed);
}

TEST(BookingStateTest, RejectNeedsAReason) {
    Booking booking = labBooking(1, "10:00", "12:00", BookingStatus::Pending);
    EXPECT_THROW(booking.reject(99, "   "), ValidationException);
    EXPECT_EQ(booking.status(), BookingStatus::Pending);  // unchanged
    booking.reject(99, "Lab reserved for exams");
    EXPECT_EQ(booking.status(), BookingStatus::Rejected);
    EXPECT_EQ(booking.decisionNote(), "Lab reserved for exams");
}

TEST(BookingStateTest, FinalStatesCannotChange) {
    Booking rejected = labBooking(1, "10:00", "12:00", BookingStatus::Rejected);
    EXPECT_THROW(rejected.approve(99), InvalidStateTransitionException);
    EXPECT_THROW(rejected.cancel(kBefore), InvalidStateTransitionException);

    Booking cancelled = labBooking(2, "10:00", "12:00", BookingStatus::Cancelled);
    EXPECT_THROW(cancelled.approve(99), InvalidStateTransitionException);

    Booking completed = labBooking(3, "10:00", "12:00", BookingStatus::Completed);
    EXPECT_THROW(completed.cancel(kBefore), InvalidStateTransitionException);
}

TEST(BookingStateTest, CancellationRules) {
    Booking pending = labBooking(1, "10:00", "12:00", BookingStatus::Pending);
    pending.cancel(kAfter);  // a pending request can always be withdrawn
    EXPECT_EQ(pending.status(), BookingStatus::Cancelled);

    Booking approved = labBooking(2, "10:00", "12:00");
    approved.cancel(kBefore);
    EXPECT_EQ(approved.status(), BookingStatus::Cancelled);

    Booking started = labBooking(3, "10:00", "12:00");
    EXPECT_THROW(started.cancel(kDuring), InvalidStateTransitionException);
    EXPECT_EQ(started.status(), BookingStatus::Approved);

    Booking pendingComplete = labBooking(4, "10:00", "12:00", BookingStatus::Pending);
    EXPECT_THROW(pendingComplete.complete(kAfter), InvalidStateTransitionException);
}

// ---------------------------------------------------------------- overlap

TEST(BookingOverlapTest, OnlyActiveBookingsOfTheSameResourceCompete) {
    const Booking a = labBooking(1, "10:00", "12:00");
    EXPECT_TRUE(a.overlapsWith(labBooking(2, "11:00", "13:00", BookingStatus::Pending)));
    EXPECT_FALSE(a.overlapsWith(labBooking(3, "11:00", "13:00", BookingStatus::Cancelled)));
    EXPECT_FALSE(a.overlapsWith(labBooking(4, "11:00", "13:00", BookingStatus::Rejected)));
    EXPECT_FALSE(a.overlapsWith(labBooking(5, "11:00", "13:00", BookingStatus::Approved, 2)));
    EXPECT_FALSE(a.overlapsWith(labBooking(6, "12:00", "13:00")));  // back to back
    EXPECT_FALSE(a.overlapsWith(a));                                 // itself
    EXPECT_FALSE(a.overlapsWith(labBooking(1, "10:00", "12:00")));   // same id = same booking
    // Equipment #1 and Lab #1 are different resources.
    EXPECT_FALSE(a.overlapsWith(Booking(9, 2, ResourceType::Equipment, 1, 1, at("10:00", "12:00"), "")));
}

// ---------------------------------------------------- conflict detection

TEST(ConflictDetectionTest, LabDoubleBookingIsRejected) {
    const std::vector<Booking> existing{labBooking(1, "10:00", "12:00")};
    const Booking request(0, 50, ResourceType::Lab, 1, 1, at("11:30", "13:00"), "Project");
    try {
        ensureNoConflict(existing, request, 1);
        FAIL() << "expected a conflict";
    } catch (const BookingConflictException& error) {
        EXPECT_EQ(error.httpStatus(), 409);
        EXPECT_NE(std::string(error.what()).find("already reserved"), std::string::npos);
    }
}

TEST(ConflictDetectionTest, BackToBackAndCancelledBookingsDoNotConflict) {
    const std::vector<Booking> existing{
        labBooking(1, "10:00", "12:00"),
        labBooking(2, "12:00", "14:00", BookingStatus::Cancelled),
        labBooking(3, "14:00", "16:00"),
    };
    const Booking request(0, 50, ResourceType::Lab, 1, 1, at("12:00", "14:00"), "Project");
    EXPECT_NO_THROW(ensureNoConflict(existing, request, 1));
}

TEST(ConflictDetectionTest, EquipmentConflictsDependOnQuantity) {
    // 3 Arduino kits in total; 2 are reserved 10:00-12:00.
    const std::vector<Booking> existing{kitBooking(1, 2, "10:00", "12:00")};
    EXPECT_NO_THROW(ensureNoConflict(existing, kitBooking(0, 1, "11:00", "13:00",
                                                          BookingStatus::Pending), 3));
    EXPECT_THROW(ensureNoConflict(existing, kitBooking(0, 2, "11:00", "13:00",
                                                       BookingStatus::Pending), 3),
                 BookingConflictException);
}

TEST(ConflictDetectionTest, PeakUsageIsUsedNotTheSimpleSum) {
    // 2 projectors. A uses 1 at 09-10, B uses 1 at 11-12: never both at once.
    const std::vector<Booking> existing{kitBooking(1, 1, "09:00", "10:00"),
                                        kitBooking(2, 1, "11:00", "12:00")};
    const Booking candidate = kitBooking(0, 1, "09:00", "12:00", BookingStatus::Pending);
    EXPECT_EQ(peakReservedUnits(existing, candidate), 1);  // a simple sum would say 2
    EXPECT_NO_THROW(ensureNoConflict(existing, candidate, 2));

    // Now make A and B overlap each other: the peak becomes 2.
    const std::vector<Booking> overlapping{kitBooking(1, 1, "09:00", "11:30"),
                                           kitBooking(2, 1, "11:00", "12:00")};
    EXPECT_EQ(peakReservedUnits(overlapping, candidate), 2);
    EXPECT_THROW(ensureNoConflict(overlapping, candidate, 2), BookingConflictException);
}

TEST(ConflictDetectionTest, EndAndStartAtTheSameMinuteFreeTheUnit) {
    // A ends at 10:00 and B starts at 10:00: only 1 unit is ever in use.
    const std::vector<Booking> existing{kitBooking(1, 1, "09:00", "10:00"),
                                        kitBooking(2, 1, "10:00", "11:00")};
    EXPECT_EQ(peakReservedUnits(existing, kitBooking(0, 1, "09:00", "11:00", BookingStatus::Pending)), 1);
}

TEST(ConflictDetectionTest, NoUnitsMeansUnavailable) {
    EXPECT_THROW(ensureNoConflict({}, kitBooking(0, 1, "09:00", "10:00", BookingStatus::Pending), 0),
                 EquipmentUnavailableException);
}
