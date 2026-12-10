// backend/src/models/Lab.cpp
#include "models/Lab.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <ostream>
#include <sstream>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::ValidationException;

namespace {

std::string validatedCode(const std::string& raw) {
    std::string code = util::toUpper(util::trim(raw));
    if (code.empty() || code.size() > 20) throw ValidationException("Lab code must be 1-20 characters");
    const bool allowed = std::all_of(code.begin(), code.end(), [](unsigned char c) {
        return std::isalnum(c) != 0 || c == '-';
    });
    if (!allowed) throw ValidationException("Lab code may only contain letters, digits and '-'");
    return code;
}

std::string validatedName(const std::string& raw) {
    std::string name = util::trim(raw);
    if (name.empty()) throw ValidationException("Lab name is required");
    if (name.size() > 100) throw ValidationException("Lab name is too long");
    return name;
}

int validatedCapacity(int capacity) {
    if (capacity < 1 || capacity > Lab::kMaxCapacity) {
        throw ValidationException("Capacity must be between 1 and " +
                                  std::to_string(Lab::kMaxCapacity));
    }
    return capacity;
}

}  // namespace

Lab::Lab(long long id, std::string code, std::string name, std::string building, int capacity,
         const std::string& openTime, const std::string& closeTime, bool active)
    : PersistentEntity(id),
      code_(validatedCode(code)),
      name_(validatedName(name)),
      building_(util::trim(building)),
      capacity_(validatedCapacity(capacity)),
      active_(active) {
    setOpeningHours(openTime, closeTime);
}

int Lab::parseClockTime(const std::string& text) {
    const std::string t = util::trim(text);
    const bool shapeOk = t.size() == 5 && t[2] == ':' && std::isdigit(static_cast<unsigned char>(t[0])) &&
                         std::isdigit(static_cast<unsigned char>(t[1])) &&
                         std::isdigit(static_cast<unsigned char>(t[3])) &&
                         std::isdigit(static_cast<unsigned char>(t[4]));
    if (!shapeOk) throw ValidationException("Time must look like HH:MM, got '" + text + "'");
    const int hour = (t[0] - '0') * 10 + (t[1] - '0');
    const int minute = (t[3] - '0') * 10 + (t[4] - '0');
    // 24:00 is allowed as a closing time meaning "midnight at the end of the day".
    if (minute > 59 || hour > 24 || (hour == 24 && minute != 0)) {
        throw ValidationException("Invalid time '" + text + "'");
    }
    return hour * 60 + minute;
}

std::string Lab::formatClockTime(int minutesAfterMidnight) {
    std::ostringstream out;
    out << std::setfill('0') << std::setw(2) << minutesAfterMidnight / 60 << ':' << std::setw(2)
        << minutesAfterMidnight % 60;
    return out.str();
}

bool Lab::isOpenDuring(const TimeSlot& slot) const noexcept {
    if (!active_) return false;
    const DateTime dayStart = slot.start().startOfDay();
    const long long startOffset = slot.start() - dayStart;  // minutes after midnight
    const long long endOffset = slot.end() - dayStart;      // > 1440 if it runs past midnight
    return startOffset >= openMinute_ && endOffset <= closeMinute_;
}

Lab& Lab::setName(std::string name) {
    name_ = validatedName(name);
    return *this;
}

Lab& Lab::setBuilding(std::string building) {
    building_ = util::trim(building);
    return *this;
}

Lab& Lab::setCapacity(int capacity) {
    capacity_ = validatedCapacity(capacity);
    return *this;
}

Lab& Lab::setOpeningHours(const std::string& openTime, const std::string& closeTime) {
    const int open = parseClockTime(openTime);
    const int close = parseClockTime(closeTime);
    if (open >= close) throw ValidationException("Closing time must be after opening time");
    openMinute_ = open;  // assigned only after both values are valid
    closeMinute_ = close;
    return *this;
}

Lab& Lab::setActive(bool active) noexcept {
    active_ = active;
    return *this;
}

std::ostream& operator<<(std::ostream& out, const Lab& lab) {
    out << lab.code_ << ' ' << lab.name_;
    if (!lab.building_.empty()) out << " (" << lab.building_ << ')';
    out << ", capacity " << lab.capacity_ << ", open " << lab.openTime() << '-' << lab.closeTime();
    if (!lab.active_) out << ", INACTIVE";
    return out;
}

}  // namespace crm::models
