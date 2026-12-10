// backend/tests/test_booking_service.cpp
//
// BookingService with the seed data and a FIXED "now" of 19 Nov 2026 08:00.
// Seed bookings used below:
//   #1 APPROVED  student 6, Arduino kits (equipment 4) x3, 20 Nov 10:00-12:00
//   #2 PENDING   student 7, oscilloscopes (equipment 1) x2, 21 Nov 14:00-16:00
//   #3 APPROVED  faculty 2, Networks Lab (lab 2), 20 Nov 09:00-11:00
//   #4 PENDING   faculty 3, Programming Lab (lab 1), 24 Nov 13:00-16:00
//   #8 PENDING   student 8, sensor packs (equipment 6) x2, 23 Nov 09:00-11:00
#include <gtest/gtest.h>

#include "TestContext.hpp"
#include "exceptions/AppException.hpp"

using namespace crm::exceptions;
using namespace crm::models;
using crm::services::BookingRequest;
using crm::testing::ContextTest;
using crm::testing::countRows;

namespace {
const DateTime kNow = DateTime::parse("2026-11-19 08:00");

BookingRequest equipmentRequest(long long equipmentId, int quantity, const char* start, const char* end) {
    return BookingRequest{ResourceType::Equipment, equipmentId, quantity, TimeSlot::parse(start, end), "Project work"};
}
BookingRequest labRequest(long long labId, const char* start, const char* end) {
    return BookingRequest{ResourceType::Lab, labId, 1, TimeSlot::parse(start, end), "Practical class"};
}
}  // namespace

class BookingServiceTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        student = loginUser("asha.raman@campus.edu");      // id 6
        otherStudent = loginUser("karthik.s@campus.edu");  // id 7
        faculty = loginUser("meena.iyer@campus.edu");      // id 2
        faculty3 = loginUser("arjun.rao@campus.edu");      // id 3
        technician = loginUser("suresh.babu@campus.edu");  // id 4
        admin = loginUser("admin@campus.edu");             // id 1
    }
    crm::services::BookingService& bookings() { return context->bookingService; }
    long long bookingCount() { return countRows(db, "SELECT COUNT(*) FROM bookings"); }

    std::unique_ptr<User> student, otherStudent, faculty, faculty3, technician, admin;
};

// ------------------------------------------------------------------ create

TEST_F(BookingServiceTest, StudentRequestStartsPendingAndIsNotified) {
    const int unreadBefore = context->notificationService.unreadCount(*student);
    const Booking booking = bookings().create(
        *student, equipmentRequest(3, 2, "2026-11-25 10:00", "2026-11-25 12:00"), kNow);
    EXPECT_TRUE(booking.isPersisted());
    EXPECT_EQ(booking.status(), BookingStatus::Pending);
    EXPECT_EQ(context->notificationService.unreadCount(*student), unreadBefore + 1);
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM audit_logs WHERE action = 'BOOKING_CREATED'"), 1);
}

TEST_F(BookingServiceTest, StaffBookingsAreApprovedAutomatically) {
    const Booking booking = bookings().create(*faculty, labRequest(1, "2026-11-25 10:00", "2026-11-25 12:00"), kNow);
    EXPECT_EQ(booking.status(), BookingStatus::Approved);
    EXPECT_EQ(booking.decidedBy(), faculty->id());
}

TEST_F(BookingServiceTest, RolesDecideWhatCanBeBooked) {
    EXPECT_THROW(bookings().create(*student, labRequest(1, "2026-11-25 10:00", "2026-11-25 12:00"), kNow),
                 UnauthorizedAccessException);  // students can't reserve labs
    EXPECT_THROW(bookings().create(*technician, equipmentRequest(3, 1, "2026-11-25 10:00", "2026-11-25 12:00"), kNow),
                 UnauthorizedAccessException);  // technicians don't book
}

TEST_F(BookingServiceTest, LabMustBeOpenAndActive) {
    // ECL-201 (lab 3) is open 09:00-17:00
    EXPECT_THROW(bookings().create(*faculty, labRequest(3, "2026-11-25 08:00", "2026-11-25 10:00"), kNow),
                 ValidationException);
    EXPECT_THROW(bookings().create(*faculty, labRequest(3, "2026-11-25 16:00", "2026-11-26 10:00"), kNow),
                 ValidationException);
    Lab lab = context->labs.getById(3);
    lab.setActive(false);
    context->labs.update(lab);
    EXPECT_THROW(bookings().create(*faculty, labRequest(3, "2026-11-25 10:00", "2026-11-25 12:00"), kNow),
                 EquipmentUnavailableException);
}

TEST_F(BookingServiceTest, DamagedRetiredOrInRepairEquipmentCannotBeBooked) {
    for (long long id : {12LL /*damaged*/, 15LL /*retired*/, 11LL /*under maintenance*/}) {
        try {
            bookings().create(*student, equipmentRequest(id, 1, "2026-11-25 10:00", "2026-11-25 12:00"), kNow);
            FAIL() << "equipment " << id << " should not be bookable";
        } catch (const EquipmentUnavailableException& error) {
            EXPECT_EQ(error.httpStatus(), 409);
        }
    }
}

TEST_F(BookingServiceTest, TimingAndQuantityRules) {
    // more units than exist (20 multimeters)
    EXPECT_THROW(bookings().create(*student, equipmentRequest(3, 21, "2026-11-25 10:00", "2026-11-25 12:00"), kNow),
                 ValidationException);
    // in the past
    EXPECT_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-18 10:00", "2026-11-18 12:00"), kNow),
                 ValidationException);
    // more than 90 days ahead
    EXPECT_THROW(bookings().create(*student, equipmentRequest(3, 1, "2027-03-01 10:00", "2027-03-01 12:00"), kNow),
                 ValidationException);
    // equipment for more than 3 days
    EXPECT_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-25 10:00", "2026-11-29 10:00"), kNow),
                 ValidationException);
}

TEST_F(BookingServiceTest, ConflictIsDetectedAndNothingIsSaved) {
    // 25 Arduino kits; booking #1 already holds 3 from 10:00 to 12:00 on 20 Nov.
    const long long before = bookingCount();
    try {
        bookings().create(*otherStudent, equipmentRequest(4, 23, "2026-11-20 11:00", "2026-11-20 12:00"), kNow);
        FAIL() << "expected a conflict";
    } catch (const BookingConflictException& error) {
        EXPECT_NE(std::string(error.what()).find("22 of 25"), std::string::npos);
    }
    EXPECT_EQ(bookingCount(), before);  // the transaction rolled back
    EXPECT_NO_THROW(bookings().create(*otherStudent, equipmentRequest(4, 22, "2026-11-20 11:00", "2026-11-20 12:00"), kNow));
}

TEST_F(BookingServiceTest, ActiveBookingLimitComesFromTheRole) {
    // Student 6 already has booking #1 active; the student limit is 3.
    bookings().create(*student, equipmentRequest(3, 1, "2026-11-25 10:00", "2026-11-25 11:00"), kNow);
    bookings().create(*student, equipmentRequest(3, 1, "2026-11-26 10:00", "2026-11-26 11:00"), kNow);
    try {
        bookings().create(*student, equipmentRequest(3, 1, "2026-11-27 10:00", "2026-11-27 11:00"), kNow);
        FAIL();
    } catch (const ValidationException& error) {
        EXPECT_NE(std::string(error.what()).find("limit for STUDENT"), std::string::npos);
    }
}

TEST_F(BookingServiceTest, FinishedBookingsDoNotCountTowardsTheLimit) {
    // Regression test (found in Phase 8 while rehearsing the demo): booking #1
    // ended on 20 Nov but stays APPROVED in the table until something marks it
    // COMPLETED. It must not block new requests: on 22 Nov the student has NO
    // active bookings, so three new ones are allowed.
    const DateTime later = DateTime::parse("2026-11-22 08:00");
    EXPECT_NO_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-25 10:00", "2026-11-25 11:00"), later));
    EXPECT_NO_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-26 10:00", "2026-11-26 11:00"), later));
    EXPECT_NO_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-27 10:00", "2026-11-27 11:00"), later));
    EXPECT_EQ(context->bookings.getById(1).status(), BookingStatus::Completed);
    EXPECT_THROW(bookings().create(*student, equipmentRequest(3, 1, "2026-11-28 10:00", "2026-11-28 11:00"), later),
                 ValidationException);  // the 4th is still over the limit
}

// -------------------------------------------------------- approve / reject

TEST_F(BookingServiceTest, FacultyApprovesStudentRequestsAndTheStudentIsNotified) {
    const int unreadBefore = context->notificationService.unreadCount(*otherStudent);
    const Booking approved = bookings().approve(*faculty, 2, "OK for the assignment", kNow);
    EXPECT_EQ(approved.status(), BookingStatus::Approved);
    EXPECT_EQ(context->bookings.getById(2).decidedBy(), faculty->id());
    EXPECT_EQ(context->notificationService.unreadCount(*otherStudent), unreadBefore + 1);
}

TEST_F(BookingServiceTest, ApprovalPermissions) {
    EXPECT_THROW(bookings().approve(*student, 2, "", kNow), UnauthorizedAccessException);
    EXPECT_THROW(bookings().approve(*faculty3, 4, "", kNow), UnauthorizedAccessException);  // own booking
    EXPECT_EQ(bookings().approve(*admin, 4, "", kNow).status(), BookingStatus::Approved);
}

TEST_F(BookingServiceTest, ApprovalRechecksAvailability) {
    // The oscilloscopes break after the request was made.
    context->inventoryService.changeStatus(*admin, 1, EquipmentStatus::Damaged);
    EXPECT_THROW(bookings().approve(*faculty, 2, "", kNow), EquipmentUnavailableException);
    EXPECT_EQ(context->bookings.getById(2).status(), BookingStatus::Pending);  // unchanged
}

TEST_F(BookingServiceTest, OnlyFuturePendingBookingsCanBeApproved) {
    EXPECT_THROW(bookings().approve(*faculty, 6, "", kNow), InvalidStateTransitionException);  // rejected
    EXPECT_THROW(bookings().approve(*faculty, 2, "", DateTime::parse("2026-11-21 15:00")),
                 InvalidStateTransitionException);  // already started
}

TEST_F(BookingServiceTest, RejectionNeedsAReasonAndIsFinal) {
    EXPECT_THROW(bookings().reject(*faculty, 8, "  "), ValidationException);
    const Booking rejected = bookings().reject(*faculty, 8, "Sensor packs reserved for the IoT workshop");
    EXPECT_EQ(rejected.status(), BookingStatus::Rejected);
    EXPECT_THROW(bookings().approve(*admin, 8, "", kNow), InvalidStateTransitionException);
}

// ------------------------------------------------------------------ cancel

TEST_F(BookingServiceTest, CancellationRules) {
    EXPECT_THROW(bookings().cancel(*student, 2, kNow), UnauthorizedAccessException);  // not hers
    EXPECT_EQ(bookings().cancel(*otherStudent, 2, kNow).status(), BookingStatus::Cancelled);
    EXPECT_EQ(bookings().cancel(*admin, 8, kNow).status(), BookingStatus::Cancelled);  // admin oversight
    // Booking #1 is approved and has started at 10:30 on 20 Nov.
    EXPECT_THROW(bookings().cancel(*student, 1, DateTime::parse("2026-11-20 10:30")),
                 InvalidStateTransitionException);
}

// ----------------------------------------------------------------- reading

TEST_F(BookingServiceTest, ListsRespectRoles) {
    EXPECT_EQ(bookings().listMine(*student, kNow).size(), 2u);  // #1 and #7

    const auto pending = bookings().listPendingApprovals(*faculty3, kNow);
    EXPECT_EQ(pending.size(), 2u);  // #2 and #8, NOT faculty 3's own #4
    for (const Booking& booking : pending) EXPECT_NE(booking.userId(), faculty3->id());

    EXPECT_THROW(bookings().listAll(*faculty, std::nullopt, kNow), UnauthorizedAccessException);
    EXPECT_EQ(bookings().listAll(*admin, BookingStatus::Pending, kNow).size(), 3u);
    EXPECT_THROW(bookings().listPendingApprovals(*student, kNow), UnauthorizedAccessException);
}

TEST_F(BookingServiceTest, FinishedBookingsBecomeCompleted) {
    EXPECT_EQ(bookings().completeFinished(DateTime::parse("2026-12-10 09:00")), 2);  // #1 and #3
    EXPECT_EQ(context->bookings.getById(1).status(), BookingStatus::Completed);
    EXPECT_EQ(context->bookings.getById(2).status(), BookingStatus::Pending);  // pending stays pending
}

TEST_F(BookingServiceTest, UnapprovedRequestsExpireWhenTheirStartTimePasses) {
    const int unreadBefore = context->notificationService.unreadCount(*otherStudent);
    // 22 Nov: #2 (21 Nov) has started; #8 (23 Nov) and #4 (24 Nov) are still in the future.
    EXPECT_EQ(bookings().expireStaleRequests(DateTime::parse("2026-11-22 08:00")), 1);
    const Booking expired = context->bookings.getById(2);
    EXPECT_EQ(expired.status(), BookingStatus::Cancelled);
    EXPECT_NE(expired.decisionNote().find("Expired"), std::string::npos);
    EXPECT_EQ(context->notificationService.unreadCount(*otherStudent), unreadBefore + 1);
    EXPECT_EQ(context->bookings.getById(8).status(), BookingStatus::Pending);

    // Lists run the clean-up themselves, so approvers never see stale requests.
    EXPECT_TRUE(bookings().listPendingApprovals(*faculty, DateTime::parse("2026-12-10 09:00")).empty());
}

TEST(BookingExpiryModelTest, OnlyStartedPendingRequestsCanExpire) {
    const auto slot = TimeSlot::parse("2026-11-20 10:00", "2026-11-20 11:00");
    Booking pending(1, 5, ResourceType::Equipment, 3, 1, slot, "");
    EXPECT_THROW(pending.expire(DateTime::parse("2026-11-20 09:59")), InvalidStateTransitionException);
    pending.expire(DateTime::parse("2026-11-20 10:00"));
    EXPECT_EQ(pending.status(), BookingStatus::Cancelled);
    Booking approved(2, 5, ResourceType::Equipment, 3, 1, slot, "", BookingStatus::Approved);
    EXPECT_THROW(approved.expire(DateTime::parse("2026-11-21 10:00")), InvalidStateTransitionException);
}

TEST_F(BookingServiceTest, ViewingSomeoneElsesBooking) {
    EXPECT_THROW(bookings().get(*student, 2), UnauthorizedAccessException);
    EXPECT_NO_THROW(bookings().get(*otherStudent, 2));  // owner
    EXPECT_NO_THROW(bookings().get(*faculty, 2));       // approver
    EXPECT_THROW(bookings().get(*student, 999), NotFoundException);
}
