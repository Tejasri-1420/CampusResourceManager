// backend/tests/test_exceptions_enums.cpp
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "exceptions/AppException.hpp"
#include "models/Enums.hpp"

using namespace crm::exceptions;
using namespace crm::models;

// ---------------------------------------------------------------- exceptions

TEST(ExceptionTest, EachExceptionCarriesItsHttpStatusAndCode) {
    EXPECT_EQ(ValidationException("x").httpStatus(), 400);
    EXPECT_EQ(InvalidUserException().httpStatus(), 401);
    EXPECT_EQ(UnauthorizedAccessException("x").httpStatus(), 403);
    EXPECT_EQ(NotFoundException("x").httpStatus(), 404);
    EXPECT_EQ(BookingConflictException("x").httpStatus(), 409);
    EXPECT_EQ(EquipmentUnavailableException("x").httpStatus(), 409);
    EXPECT_EQ(InvalidStateTransitionException("x").httpStatus(), 409);
    EXPECT_EQ(DatabaseException("x").httpStatus(), 500);

    EXPECT_EQ(BookingConflictException("x").code(), "BOOKING_CONFLICT");
    EXPECT_STREQ(InvalidUserException().what(), "Invalid email or password");
}

TEST(ExceptionTest, CustomExceptionsBelongToTheStandardHierarchy) {
    // Catchable as every base class, from most to least specific.
    EXPECT_THROW(throw BookingConflictException("slot taken"), BookingConflictException);
    EXPECT_THROW(throw BookingConflictException("slot taken"), AppException);
    EXPECT_THROW(throw BookingConflictException("slot taken"), std::runtime_error);
    EXPECT_THROW(throw BookingConflictException("slot taken"), std::exception);
}

namespace {

int handlerCallsBeforeRethrow = 0;

// Simulates a layer that must react to an error (e.g. roll back a database
// transaction) but cannot decide the response, so it RETHROWS it.
void bookAndRethrow() {
    try {
        throw BookingConflictException("Lab CSL-101 is already booked 10:00-12:00");
    } catch (const AppException&) {
        ++handlerCallsBeforeRethrow;  // clean-up would happen here
        throw;  // `throw;` rethrows the ORIGINAL object, keeping its real type
    }
}

}  // namespace

TEST(ExceptionTest, RethrowPreservesTheOriginalExceptionType) {
    handlerCallsBeforeRethrow = 0;
    try {
        bookAndRethrow();
        FAIL() << "expected an exception";
    } catch (const BookingConflictException& error) {  // still the derived type
        EXPECT_EQ(error.httpStatus(), 409);
        EXPECT_EQ(handlerCallsBeforeRethrow, 1);
    }
}

TEST(ExceptionTest, CatchOrderMostDerivedFirst) {
    auto classify = [](auto&& thrower) -> std::string {
        try {
            thrower();
        } catch (const BookingConflictException&) {
            return "conflict";
        } catch (const AppException& error) {
            return "app:" + std::to_string(error.httpStatus());
        } catch (const std::exception&) {
            return "std";
        }
        return "none";
    };
    EXPECT_EQ(classify([] { throw BookingConflictException("x"); }), "conflict");
    EXPECT_EQ(classify([] { throw NotFoundException("x"); }), "app:404");
    EXPECT_EQ(classify([] { throw std::out_of_range("x"); }), "std");
}

// --------------------------------------------------------------------- enums

TEST(EnumTest, EveryValueRoundTripsThroughText) {
    for (Role v : {Role::Student, Role::Faculty, Role::Technician, Role::Admin}) {
        EXPECT_EQ(parseRole(toString(v)), v);
    }
    for (Permission v : allPermissions()) {
        EXPECT_EQ(parsePermission(toString(v)), v);
    }
    for (EquipmentStatus v : {EquipmentStatus::Available, EquipmentStatus::Booked,
                              EquipmentStatus::UnderMaintenance, EquipmentStatus::Damaged,
                              EquipmentStatus::Retired}) {
        EXPECT_EQ(parseEquipmentStatus(toString(v)), v);
    }
    for (BookingStatus v : {BookingStatus::Pending, BookingStatus::Approved,
                            BookingStatus::Rejected, BookingStatus::Cancelled,
                            BookingStatus::Completed}) {
        EXPECT_EQ(parseBookingStatus(toString(v)), v);
    }
    for (ResourceType v : {ResourceType::Lab, ResourceType::Equipment}) {
        EXPECT_EQ(parseResourceType(toString(v)), v);
    }
    for (Priority v : {Priority::Low, Priority::Medium, Priority::High, Priority::Critical}) {
        EXPECT_EQ(parsePriority(toString(v)), v);
    }
    for (MaintenanceStatus v : {MaintenanceStatus::Open, MaintenanceStatus::Assigned,
                                MaintenanceStatus::InProgress, MaintenanceStatus::Resolved,
                                MaintenanceStatus::Unrepairable}) {
        EXPECT_EQ(parseMaintenanceStatus(toString(v)), v);
    }
    for (NotificationType v :
         {NotificationType::BookingCreated, NotificationType::BookingApproved,
          NotificationType::BookingRejected, NotificationType::BookingCancelled,
          NotificationType::MaintenanceUpdate, NotificationType::System}) {
        EXPECT_EQ(parseNotificationType(toString(v)), v);
    }
}

TEST(EnumTest, ParsingIsCaseInsensitiveAndTrimsSpaces) {
    EXPECT_EQ(parseRole("  faculty "), Role::Faculty);
    EXPECT_EQ(parseEquipmentStatus("under_maintenance"), EquipmentStatus::UnderMaintenance);
}

TEST(EnumTest, UnknownTextThrowsValidationException) {
    EXPECT_THROW(parseRole("superuser"), ValidationException);
    EXPECT_THROW(parsePriority(""), ValidationException);
    EXPECT_THROW(parseBookingStatus("APPROVED!"), ValidationException);
}

TEST(EnumTest, PriorityValuesAreOrderedByUrgency) {
    EXPECT_LT(static_cast<int>(Priority::Low), static_cast<int>(Priority::Medium));
    EXPECT_LT(static_cast<int>(Priority::High), static_cast<int>(Priority::Critical));
    EXPECT_TRUE(Priority::High < Priority::Critical);  // scoped enums compare directly
}
