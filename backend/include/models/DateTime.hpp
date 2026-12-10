// backend/include/models/DateTime.hpp
//
// DateTime is a small VALUE TYPE: a calendar date + time to the minute, in
// campus local time. Internally it stores one number (minutes since
// 1970-01-01 00:00), which makes comparing and subtracting trivial.
//
// Text format everywhere (database, JSON, logs): "YYYY-MM-DD HH:MM".
// parse() also accepts "YYYY-MM-DDTHH:MM", which is what an HTML
// <input type="datetime-local"> sends.
//
// Operator overloading shown here:
//   member   : ==  <  +(minutes)  +=  -(DateTime)
//   global   : !=  >  <=  >=  +(minutes, DateTime)
//   friends  : <<  >>
#pragma once

#include <iosfwd>
#include <string>

namespace crm::models {

class DateTime {
public:
    static constexpr int kMinYear = 1970;
    static constexpr int kMaxYear = 9999;

    // Default constructor: 1970-01-01 00:00. Needed so a DateTime can be the
    // target of `stream >> dateTime` and live inside containers.
    DateTime() noexcept = default;

    // Validates every field; throws ValidationException on bad values
    // (e.g. 2026-02-30). hour and minute have DEFAULT ARGUMENTS.
    DateTime(int year, int month, int day, int hour = 0, int minute = 0);

    static DateTime parse(const std::string& text);
    static DateTime now();
    static DateTime fromMinutes(long long minutesSinceEpoch);

    // Inline const member functions.
    long long minutesSinceEpoch() const noexcept { return minutes_; }
    int hour() const noexcept { return static_cast<int>((minutes_ % kMinutesPerDay) / 60); }
    int minute() const noexcept { return static_cast<int>(minutes_ % 60); }
    int year() const noexcept;
    int month() const noexcept;
    int day() const noexcept;
    int dayOfWeek() const noexcept;  // 0 = Sunday ... 6 = Saturday

    DateTime startOfDay() const noexcept;
    std::string toString(char dateTimeSeparator = ' ') const;

    // ---- member operators: the left operand is `*this`
    bool operator==(const DateTime& other) const noexcept { return minutes_ == other.minutes_; }
    bool operator<(const DateTime& other) const noexcept { return minutes_ < other.minutes_; }
    DateTime operator+(long long minutes) const;
    DateTime& operator+=(long long minutes);
    long long operator-(const DateTime& other) const noexcept { return minutes_ - other.minutes_; }

    // ---- stream operators must be non-members (the left operand is a
    // stream, not a DateTime); `friend` lets them read private members.
    friend std::ostream& operator<<(std::ostream& out, const DateTime& value);
    friend std::istream& operator>>(std::istream& in, DateTime& value);

private:
    static constexpr long long kMinutesPerDay = 24 * 60;
    long long minutes_ = 0;
};

// ---- global operators, written in terms of the member ones.
inline bool operator!=(const DateTime& a, const DateTime& b) noexcept { return !(a == b); }
inline bool operator>(const DateTime& a, const DateTime& b) noexcept { return b < a; }
inline bool operator<=(const DateTime& a, const DateTime& b) noexcept { return !(b < a); }
inline bool operator>=(const DateTime& a, const DateTime& b) noexcept { return !(a < b); }

// `30 + dateTime` cannot be a member: its left operand is an int.
inline DateTime operator+(long long minutes, const DateTime& value) { return value + minutes; }

}  // namespace crm::models
