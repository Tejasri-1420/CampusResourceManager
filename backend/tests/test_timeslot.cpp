// backend/tests/test_timeslot.cpp
//
// These cases are exactly the booking-conflict rules the BookingService will
// rely on, so they are tested in both directions (a vs b and b vs a).
#include <gtest/gtest.h>

#include <sstream>

#include "exceptions/AppException.hpp"
#include "models/TimeSlot.hpp"

using crm::exceptions::ValidationException;
using crm::models::DateTime;
using crm::models::TimeSlot;

namespace {
TimeSlot slot(const char* start, const char* end) {
    return TimeSlot::parse(std::string("2026-11-20 ") + start, std::string("2026-11-20 ") + end);
}
}  // namespace

TEST(TimeSlotTest, RejectsEmptyOrBackwardsSlots) {
    EXPECT_THROW(slot("10:00", "10:00"), ValidationException);
    EXPECT_THROW(slot("12:00", "10:00"), ValidationException);
    EXPECT_NO_THROW(slot("10:00", "10:01"));
}

TEST(TimeSlotTest, DurationInMinutes) {
    EXPECT_EQ(slot("09:30", "11:00").durationMinutes(), 90);
}

struct OverlapCase {
    const char* name;
    TimeSlot a;
    TimeSlot b;
    bool expected;
};

TEST(TimeSlotTest, OverlapRulesAreSymmetric) {
    const OverlapCase cases[] = {
        {"partial overlap", slot("10:00", "12:00"), slot("11:00", "13:00"), true},
        {"one inside the other", slot("09:00", "17:00"), slot("10:00", "11:00"), true},
        {"identical", slot("10:00", "12:00"), slot("10:00", "12:00"), true},
        {"same start", slot("10:00", "11:00"), slot("10:00", "12:00"), true},
        {"same end", slot("11:00", "12:00"), slot("10:00", "12:00"), true},
        {"touching (back to back)", slot("10:00", "12:00"), slot("12:00", "14:00"), false},
        {"completely separate", slot("08:00", "09:00"), slot("15:00", "16:00"), false},
        {"one minute overlap", slot("10:00", "12:01"), slot("12:00", "14:00"), true},
    };
    for (const auto& c : cases) {
        EXPECT_EQ(c.a.overlaps(c.b), c.expected) << c.name;
        EXPECT_EQ(c.b.overlaps(c.a), c.expected) << c.name << " (reversed)";
    }
}

TEST(TimeSlotTest, OverlapAcrossMidnight) {
    const TimeSlot night = TimeSlot::parse("2026-11-20 22:00", "2026-11-21 02:00");
    const TimeSlot earlyMorning = TimeSlot::parse("2026-11-21 01:00", "2026-11-21 03:00");
    EXPECT_TRUE(night.overlaps(earlyMorning));
}

TEST(TimeSlotTest, ContainsIncludesStartButNotEnd) {
    const TimeSlot s = slot("10:00", "12:00");
    EXPECT_TRUE(s.contains(DateTime::parse("2026-11-20 10:00")));
    EXPECT_TRUE(s.contains(DateTime::parse("2026-11-20 11:59")));
    EXPECT_FALSE(s.contains(DateTime::parse("2026-11-20 12:00")));
    EXPECT_FALSE(s.contains(DateTime::parse("2026-11-20 09:59")));
}

TEST(TimeSlotTest, IntersectReturnsSharedPartOrNothing) {
    const auto shared = intersect(slot("10:00", "12:00"), slot("11:00", "13:00"));
    ASSERT_TRUE(shared.has_value());
    EXPECT_EQ(*shared, slot("11:00", "12:00"));

    EXPECT_FALSE(intersect(slot("10:00", "12:00"), slot("12:00", "13:00")).has_value());
}

TEST(TimeSlotTest, StreamInsertion) {
    std::ostringstream out;
    out << slot("10:00", "12:00");
    EXPECT_EQ(out.str(), "2026-11-20 10:00 to 2026-11-20 12:00");
}
