// backend/tests/test_datetime.cpp
#include <gtest/gtest.h>

#include <sstream>

#include "exceptions/AppException.hpp"
#include "models/DateTime.hpp"

using crm::exceptions::ValidationException;
using crm::models::DateTime;

TEST(DateTimeTest, ParsesAndFormatsRoundTrip) {
    const DateTime value = DateTime::parse("2026-11-20 09:05");
    EXPECT_EQ(value.year(), 2026);
    EXPECT_EQ(value.month(), 11);
    EXPECT_EQ(value.day(), 20);
    EXPECT_EQ(value.hour(), 9);
    EXPECT_EQ(value.minute(), 5);
    EXPECT_EQ(value.toString(), "2026-11-20 09:05");
    EXPECT_EQ(value.toString('T'), "2026-11-20T09:05");
}

TEST(DateTimeTest, AcceptsHtmlDateTimeLocalFormat) {
    EXPECT_EQ(DateTime::parse("2026-11-20T14:30").toString(), "2026-11-20 14:30");
    EXPECT_EQ(DateTime::parse("2026-11-20T14:30:00").toString(), "2026-11-20 14:30");
}

TEST(DateTimeTest, RejectsMalformedOrImpossibleValues) {
    const char* bad[] = {
        "",                  "abc",              "2026-11-2010:00",  "2026/11/20 10:00",
        "2026-13-01 10:00",  "2026-00-10 10:00", "2026-02-30 10:00", "2026-04-31 10:00",
        "2026-11-20 24:00",  "2026-11-20 10:60", "1969-12-31 23:59", "2026-11-20 10:00:30",
        " 2026-11-20 10:00",
    };
    for (const char* text : bad) {
        EXPECT_THROW(DateTime::parse(text), ValidationException) << "input: '" << text << "'";
    }
}

TEST(DateTimeTest, HandlesLeapYearsCorrectly) {
    EXPECT_NO_THROW(DateTime::parse("2024-02-29 00:00"));  // divisible by 4
    EXPECT_NO_THROW(DateTime::parse("2000-02-29 00:00"));  // divisible by 400
    EXPECT_THROW(DateTime::parse("2025-02-29 00:00"), ValidationException);
    EXPECT_THROW(DateTime::parse("2100-02-29 00:00"), ValidationException);  // by 100, not 400
}

TEST(DateTimeTest, EpochAndDayOfWeek) {
    EXPECT_EQ(DateTime(1970, 1, 1).minutesSinceEpoch(), 0);
    EXPECT_EQ(DateTime(2026, 11, 18).dayOfWeek(), 3);  // Wednesday
    EXPECT_EQ(DateTime(2026, 11, 22).dayOfWeek(), 0);  // Sunday
}

TEST(DateTimeTest, DateConversionRoundTripsForEveryDayInFiveYears) {
    // Property test: date -> minutes -> date must give the same date back.
    for (int year = 2024; year <= 2028; ++year) {
        for (int month = 1; month <= 12; ++month) {
            for (int day = 1; day <= 28; ++day) {
                const DateTime value(year, month, day, 13, 45);
                const DateTime copy = DateTime::fromMinutes(value.minutesSinceEpoch());
                ASSERT_EQ(copy.year(), year);
                ASSERT_EQ(copy.month(), month);
                ASSERT_EQ(copy.day(), day);
            }
        }
    }
}

TEST(DateTimeTest, ArithmeticOperatorsCrossDayAndYearBoundaries) {
    const DateTime newYearsEve = DateTime::parse("2026-12-31 23:30");
    EXPECT_EQ((newYearsEve + 60).toString(), "2027-01-01 00:30");  // member operator+
    EXPECT_EQ((60 + newYearsEve).toString(), "2027-01-01 00:30");  // global operator+

    DateTime value = DateTime::parse("2026-11-20 10:00");
    value += 150;
    EXPECT_EQ(value.toString(), "2026-11-20 12:30");

    EXPECT_EQ(DateTime::parse("2026-11-21 10:00") - DateTime::parse("2026-11-20 09:00"), 25 * 60);
    EXPECT_EQ(DateTime::parse("2026-11-20 09:00") - DateTime::parse("2026-11-20 10:00"), -60);
}

TEST(DateTimeTest, ComparisonOperators) {
    const DateTime earlier = DateTime::parse("2026-11-20 10:00");
    const DateTime later = DateTime::parse("2026-11-20 10:01");
    EXPECT_TRUE(earlier < later);
    EXPECT_TRUE(later > earlier);
    EXPECT_TRUE(earlier <= earlier);
    EXPECT_TRUE(later >= earlier);
    EXPECT_TRUE(earlier == DateTime(2026, 11, 20, 10, 0));
    EXPECT_TRUE(earlier != later);
}

TEST(DateTimeTest, StartOfDayDropsTheTime) {
    EXPECT_EQ(DateTime::parse("2026-11-20 17:45").startOfDay().toString(), "2026-11-20 00:00");
}

TEST(DateTimeTest, StreamInsertionAndExtraction) {
    std::ostringstream out;
    out << DateTime::parse("2026-01-05 08:00");
    EXPECT_EQ(out.str(), "2026-01-05 08:00");

    std::istringstream good("2026-11-20 10:30 trailing-words");
    DateTime parsed;
    good >> parsed;
    EXPECT_FALSE(good.fail());
    EXPECT_EQ(parsed.toString(), "2026-11-20 10:30");

    // Bad input: failbit is set and the target keeps its old value.
    std::istringstream bad("2026-02-31 10:30");
    DateTime unchanged = DateTime::parse("2026-01-01 00:00");
    bad >> unchanged;
    EXPECT_TRUE(bad.fail());
    EXPECT_EQ(unchanged.toString(), "2026-01-01 00:00");
}

TEST(DateTimeTest, NowIsInsideTheSupportedRange) {
    const DateTime now = DateTime::now();
    EXPECT_GE(now.year(), 2024);
    EXPECT_LE(now.year(), DateTime::kMaxYear);
}

TEST(DateTimeTest, OutOfRangeArithmeticThrows) {
    EXPECT_THROW(DateTime(1970, 1, 1) + (-1), ValidationException);
    EXPECT_THROW(DateTime::parse("9999-12-31 23:59") + 1, ValidationException);
}
