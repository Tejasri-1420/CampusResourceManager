// backend/tests/test_records.cpp
// PersistentEntity, Notification and AuditLog.
#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>

#include "exceptions/AppException.hpp"
#include "models/AuditLog.hpp"
#include "models/Lab.hpp"
#include "models/Notification.hpp"

using namespace crm::models;
using crm::exceptions::ValidationException;

TEST(PersistentEntityTest, IdIsAssignedExactlyOnce) {
    Lab lab(0, "CSL-1", "Lab", "", 10);
    EXPECT_FALSE(lab.isPersisted());
    lab.assignId(15);
    EXPECT_TRUE(lab.isPersisted());
    EXPECT_EQ(lab.id(), 15);
    EXPECT_THROW(lab.assignId(16), std::logic_error);

    Lab other(0, "CSL-2", "Lab", "", 10);
    EXPECT_THROW(other.assignId(0), std::invalid_argument);
    EXPECT_THROW(Lab(-1, "CSL-3", "Lab", "", 10), ValidationException);
}

TEST(NotificationTest, ValidatesAndMarksRead) {
    Notification note(0, 3, NotificationType::BookingApproved, "  Booking #12 approved ");
    EXPECT_EQ(note.message(), "Booking #12 approved");
    EXPECT_FALSE(note.isRead());
    note.markRead();
    EXPECT_TRUE(note.isRead());

    EXPECT_THROW(Notification(0, 0, NotificationType::System, "hi"), ValidationException);
    EXPECT_THROW(Notification(0, 3, NotificationType::System, " "), ValidationException);
}

TEST(AuditLogTest, ValidatesActionFormat) {
    EXPECT_NO_THROW(AuditLog(0, 3, "BOOKING_APPROVED", "booking", 12, ""));
    EXPECT_THROW(AuditLog(0, 3, "booking approved", "booking", 12, ""), ValidationException);
    EXPECT_THROW(AuditLog(0, 3, "", "booking", 12, ""), ValidationException);
    EXPECT_THROW(AuditLog(0, 0, "LOGIN", "", std::nullopt, ""), ValidationException);
}

TEST(AuditLogTest, StreamInsertionFormatsOneLine) {
    const DateTime when = DateTime::parse("2026-11-18 10:05");
    std::ostringstream out;
    out << AuditLog(1, 3, "BOOKING_APPROVED", "booking", 12, "approved by HOD", when);
    EXPECT_EQ(out.str(), "2026-11-18 10:05 | user#3 | BOOKING_APPROVED | BOOKING#12 | approved by HOD");

    std::ostringstream systemOut;
    systemOut << AuditLog(2, std::nullopt, "DATABASE_INITIALISED", "", std::nullopt, "", when);
    EXPECT_EQ(systemOut.str(), "2026-11-18 10:05 | system | DATABASE_INITIALISED");
}
