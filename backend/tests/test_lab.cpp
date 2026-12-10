// backend/tests/test_lab.cpp
#include <gtest/gtest.h>

#include <sstream>

#include "exceptions/AppException.hpp"
#include "models/Lab.hpp"

using namespace crm::models;
using crm::exceptions::ValidationException;

namespace {
Lab networksLab() { return Lab(1, "csl-101", "Networks Lab", "Block A", 40, "08:00", "18:00"); }
TimeSlot on20th(const char* start, const char* end) {
    return TimeSlot::parse(std::string("2026-11-20 ") + start, std::string("2026-11-20 ") + end);
}
}  // namespace

TEST(LabTest, ValidatesFields) {
    EXPECT_EQ(networksLab().code(), "CSL-101");
    EXPECT_THROW(Lab(0, "", "Lab", "", 10), ValidationException);
    EXPECT_THROW(Lab(0, "CSL 1", "Lab", "", 10), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "", "", 10), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "Lab", "", 0), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "Lab", "", Lab::kMaxCapacity + 1), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "Lab", "", 10, "18:00", "08:00"), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "Lab", "", 10, "8:00", "18:00"), ValidationException);
    EXPECT_THROW(Lab(0, "CSL-1", "Lab", "", 10, "08:00", "25:00"), ValidationException);
    EXPECT_NO_THROW(Lab(0, "CSL-1", "Lab", "", 10, "00:00", "24:00"));
}

TEST(LabTest, ClockTimeConversion) {
    EXPECT_EQ(Lab::parseClockTime("08:30"), 510);
    EXPECT_EQ(Lab::formatClockTime(510), "08:30");
    EXPECT_EQ(networksLab().closeTime(), "18:00");
}

TEST(LabTest, IsOpenDuringRespectsOpeningHours) {
    const Lab lab = networksLab();
    EXPECT_TRUE(lab.isOpenDuring(on20th("08:00", "18:00")));   // exactly the opening hours
    EXPECT_TRUE(lab.isOpenDuring(on20th("10:00", "12:00")));
    EXPECT_FALSE(lab.isOpenDuring(on20th("07:59", "09:00")));  // starts too early
    EXPECT_FALSE(lab.isOpenDuring(on20th("17:00", "18:01")));  // ends too late
    EXPECT_FALSE(lab.isOpenDuring(TimeSlot::parse("2026-11-20 17:00", "2026-11-21 09:00")));
}

TEST(LabTest, InactiveLabIsNeverOpen) {
    Lab lab = networksLab();
    lab.setActive(false);
    EXPECT_FALSE(lab.isOpenDuring(on20th("10:00", "11:00")));
}

TEST(LabTest, FailedHoursChangeLeavesOldHours) {
    Lab lab = networksLab();
    EXPECT_THROW(lab.setOpeningHours("09:00", "08:00"), ValidationException);
    EXPECT_EQ(lab.openTime(), "08:00");
    lab.setOpeningHours("09:00", "17:00").setCapacity(30);
    EXPECT_EQ(lab.openTime(), "09:00");
    EXPECT_EQ(lab.capacity(), 30);
}

TEST(LabTest, StreamInsertion) {
    std::ostringstream out;
    out << networksLab();
    EXPECT_EQ(out.str(), "CSL-101 Networks Lab (Block A), capacity 40, open 08:00-18:00");
}
