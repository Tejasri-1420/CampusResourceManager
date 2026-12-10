#pragma once
// A date and time to the minute, written as "YYYY-MM-DD HH:MM".
#include <iosfwd>
#include <string>

namespace labops {

class DateTime {
public:
    DateTime() = default;
    DateTime(int year, int month, int day, int hour = 0, int minute = 0);  // default arguments

    static DateTime parse(const std::string& text);  // throws ValidationError if invalid
    static DateTime now();                           // the computer's local time

    std::string toString() const;  // "2026-12-11 14:00"

    // Unit II: operator overloading, so we can write  if (start < end) ...
    bool operator<(const DateTime& other) const;
    bool operator==(const DateTime& other) const;
    bool operator!=(const DateTime& other) const { return !(*this == other); }
    bool operator>(const DateTime& other) const { return other < *this; }
    bool operator<=(const DateTime& other) const { return !(other < *this); }

    // friend: operator<< is not a member, but it may read our private fields
    friend std::ostream& operator<<(std::ostream& out, const DateTime& t);

private:
    int year_ = 2000, month_ = 1, day_ = 1, hour_ = 0, minute_ = 0;
};

}  // namespace labops
