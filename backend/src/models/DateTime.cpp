// backend/src/models/DateTime.cpp
#include "models/DateTime.hpp"

#include <cctype>
#include <ctime>
#include <iomanip>
#include <istream>
#include <ostream>
#include <sstream>

#include "exceptions/AppException.hpp"

namespace crm::models {

using exceptions::ValidationException;

namespace {

// Converts a calendar date to "days since 1970-01-01" and back.
// Public-domain algorithms by Howard Hinnant (used inside std::chrono).
constexpr long long daysFromCivil(int year, unsigned month, unsigned day) noexcept {
    year -= month <= 2 ? 1 : 0;
    const long long era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yearOfEra = static_cast<unsigned>(year - era * 400);
    const unsigned dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return era * 146097 + static_cast<long long>(dayOfEra) - 719468;
}

struct CivilDate {
    int year;
    int month;
    int day;
};

constexpr CivilDate civilFromDays(long long days) noexcept {
    days += 719468;
    const long long era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned dayOfEra = static_cast<unsigned>(days - era * 146097);
    const unsigned yearOfEra =
        (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const long long year = static_cast<long long>(yearOfEra) + era * 400;
    const unsigned dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const unsigned mp = (5 * dayOfYear + 2) / 153;
    const unsigned day = dayOfYear - (153 * mp + 2) / 5 + 1;
    const unsigned month = mp < 10 ? mp + 3 : mp - 9;
    return {static_cast<int>(year + (month <= 2 ? 1 : 0)), static_cast<int>(month),
            static_cast<int>(day)};
}

constexpr bool isLeapYear(int year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

constexpr int daysInMonth(int year, int month) noexcept {
    constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && isLeapYear(year) ? 29 : kDays[month - 1];
}

constexpr long long kMinutesPerDay = 24 * 60;
constexpr long long kMaxMinutes =
    daysFromCivil(DateTime::kMaxYear, 12, 31) * kMinutesPerDay + kMinutesPerDay - 1;

// Reads `count` digits starting at text[pos]; returns -1 if any is not a digit.
int readDigits(const std::string& text, std::size_t pos, std::size_t count) {
    int value = 0;
    for (std::size_t i = pos; i < pos + count; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return -1;
        value = value * 10 + (text[i] - '0');
    }
    return value;
}

}  // namespace

DateTime::DateTime(int year, int month, int day, int hour, int minute) {
    if (year < kMinYear || year > kMaxYear) {
        throw ValidationException("year must be between " + std::to_string(kMinYear) + " and " +
                                  std::to_string(kMaxYear));
    }
    if (month < 1 || month > 12) throw ValidationException("month must be between 1 and 12");
    if (day < 1 || day > daysInMonth(year, month)) {
        throw ValidationException("day " + std::to_string(day) + " does not exist in month " +
                                  std::to_string(month) + " of " + std::to_string(year));
    }
    if (hour < 0 || hour > 23) throw ValidationException("hour must be between 0 and 23");
    if (minute < 0 || minute > 59) throw ValidationException("minute must be between 0 and 59");

    const long long days =
        daysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day));
    minutes_ = days * kMinutesPerDay + hour * 60LL + minute;
}

DateTime DateTime::parse(const std::string& text) {
    // Accepted: "YYYY-MM-DD HH:MM", "YYYY-MM-DDTHH:MM", and either with ":00" seconds.
    const bool hasZeroSeconds = text.size() == 19 && text.compare(16, 3, ":00") == 0;
    const bool shapeOk = (text.size() == 16 || hasZeroSeconds) && text[4] == '-' &&
                         text[7] == '-' && (text[10] == ' ' || text[10] == 'T') &&
                         text[13] == ':';
    const int year = shapeOk ? readDigits(text, 0, 4) : -1;
    const int month = shapeOk ? readDigits(text, 5, 2) : -1;
    const int day = shapeOk ? readDigits(text, 8, 2) : -1;
    const int hour = shapeOk ? readDigits(text, 11, 2) : -1;
    const int minute = shapeOk ? readDigits(text, 14, 2) : -1;

    if (year < 0 || month < 0 || day < 0 || hour < 0 || minute < 0) {
        throw ValidationException("Invalid date/time '" + text + "': expected YYYY-MM-DD HH:MM");
    }
    try {
        return DateTime(year, month, day, hour, minute);
    } catch (const ValidationException& error) {
        // Catch, add context (the original text), and throw a new exception.
        throw ValidationException("Invalid date/time '" + text + "': " + error.what());
    }
}

DateTime DateTime::now() {
    const std::time_t seconds = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &seconds);  // thread-safe version on Windows
#else
    localtime_r(&seconds, &local);  // thread-safe version on Linux/macOS
#endif
    return DateTime(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour,
                    local.tm_min);
}

DateTime DateTime::fromMinutes(long long minutesSinceEpoch) {
    if (minutesSinceEpoch < 0 || minutesSinceEpoch > kMaxMinutes) {
        throw ValidationException("DateTime value out of range");
    }
    DateTime result;
    result.minutes_ = minutesSinceEpoch;
    return result;
}

int DateTime::year() const noexcept { return civilFromDays(minutes_ / kMinutesPerDay).year; }
int DateTime::month() const noexcept { return civilFromDays(minutes_ / kMinutesPerDay).month; }
int DateTime::day() const noexcept { return civilFromDays(minutes_ / kMinutesPerDay).day; }

int DateTime::dayOfWeek() const noexcept {
    // 1970-01-01 was a Thursday (4).
    return static_cast<int>((minutes_ / kMinutesPerDay + 4) % 7);
}

DateTime DateTime::startOfDay() const noexcept {
    DateTime result;
    result.minutes_ = minutes_ - minutes_ % kMinutesPerDay;
    return result;
}

std::string DateTime::toString(char dateTimeSeparator) const {
    const CivilDate date = civilFromDays(minutes_ / kMinutesPerDay);
    // Formatted output: setfill('0') + setw(n) pads numbers with leading zeros.
    std::ostringstream out;
    out << std::setfill('0') << std::setw(4) << date.year << '-' << std::setw(2) << date.month
        << '-' << std::setw(2) << date.day << dateTimeSeparator << std::setw(2) << hour() << ':'
        << std::setw(2) << minute();
    return out.str();
}

DateTime DateTime::operator+(long long minutes) const {
    return fromMinutes(minutes_ + minutes);  // throws if the result is out of range
}

DateTime& DateTime::operator+=(long long minutes) {
    *this = *this + minutes;
    return *this;
}

std::ostream& operator<<(std::ostream& out, const DateTime& value) {
    return out << value.toString();
}

std::istream& operator>>(std::istream& in, DateTime& value) {
    // Reads two whitespace-separated words: "2026-11-20" and "10:30".
    // Streams report errors with a "fail" flag instead of exceptions, so
    // bad input sets failbit and leaves `value` unchanged.
    std::string datePart;
    std::string timePart;
    if (!(in >> datePart >> timePart)) return in;
    try {
        value = DateTime::parse(datePart + ' ' + timePart);
    } catch (const ValidationException&) {
        in.setstate(std::ios::failbit);
    }
    return in;
}

}  // namespace crm::models
