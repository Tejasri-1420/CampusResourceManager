#include "DateTime.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <tuple>

#include "Errors.hpp"

namespace labops {

static bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int daysInMonth(int y, int m) {
    const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && isLeapYear(y)) ? 29 : days[m - 1];
}

DateTime::DateTime(int year, int month, int day, int hour, int minute)
    : year_(year), month_(month), day_(day), hour_(hour), minute_(minute) {
    if (year < 2000 || year > 2100 || month < 1 || month > 12 || day < 1 ||
        day > daysInMonth(year, month) || hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        throw ValidationError("Invalid date or time");
    }
}

DateTime DateTime::parse(const std::string& text) {
    // Expected format: YYYY-MM-DD HH:MM  (a 'T' instead of the space is also fine)
    std::istringstream in(text);
    int y, mo, d, h, mi;
    char dash1, dash2, sep, colon;
    if (text.size() != 16 || !(in >> y >> dash1 >> mo >> dash2 >> d) || dash1 != '-' || dash2 != '-') {
        throw ValidationError("Date must look like 2026-12-11 14:00");
    }
    in.get(sep);
    if ((sep != ' ' && sep != 'T') || !(in >> h >> colon >> mi) || colon != ':') {
        throw ValidationError("Date must look like 2026-12-11 14:00");
    }
    return DateTime(y, mo, d, h, mi);
}

DateTime DateTime::now() {
    std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    static std::mutex m;  // std::localtime is not thread-safe, so only one thread at a time
    std::lock_guard<std::mutex> lock(m);
    std::tm local = *std::localtime(&t);
    return DateTime(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min);
}

std::string DateTime::toString() const {
    std::ostringstream out;
    out << *this;  // reuse operator<<
    return out.str();
}

bool DateTime::operator<(const DateTime& o) const {
    // std::tie compares year first, then month, and so on
    return std::tie(year_, month_, day_, hour_, minute_) <
           std::tie(o.year_, o.month_, o.day_, o.hour_, o.minute_);
}

bool DateTime::operator==(const DateTime& o) const {
    return std::tie(year_, month_, day_, hour_, minute_) ==
           std::tie(o.year_, o.month_, o.day_, o.hour_, o.minute_);
}

std::ostream& operator<<(std::ostream& out, const DateTime& t) {
    // Unit V: formatted output with setw and setfill ("2026-02-05 09:05")
    out << t.year_ << '-' << std::setfill('0') << std::setw(2) << t.month_ << '-' << std::setw(2)
        << t.day_ << ' ' << std::setw(2) << t.hour_ << ':' << std::setw(2) << t.minute_
        << std::setfill(' ');
    return out;
}

}  // namespace labops
