// backend/include/models/Lab.hpp
//
// A laboratory room with a capacity and daily opening hours. A lab booking
// must fit inside one day's opening hours.
#pragma once

#include <iosfwd>
#include <string>

#include "models/PersistentEntity.hpp"
#include "models/TimeSlot.hpp"

namespace crm::models {

class Lab : public PersistentEntity {
public:
    static constexpr int kMaxCapacity = 500;

    Lab(long long id, std::string code, std::string name, std::string building, int capacity,
        const std::string& openTime = "08:00", const std::string& closeTime = "18:00",
        bool active = true);

    // "HH:MM" <-> minutes after midnight (e.g. "08:30" <-> 510).
    static int parseClockTime(const std::string& text);
    static std::string formatClockTime(int minutesAfterMidnight);

    const std::string& code() const noexcept { return code_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& building() const noexcept { return building_; }
    int capacity() const noexcept { return capacity_; }
    std::string openTime() const { return formatClockTime(openMinute_); }
    std::string closeTime() const { return formatClockTime(closeMinute_); }
    bool isActive() const noexcept { return active_; }

    // True if the lab is active and the slot lies within ONE day's opening hours.
    bool isOpenDuring(const TimeSlot& slot) const noexcept;

    Lab& setName(std::string name);
    Lab& setBuilding(std::string building);
    Lab& setCapacity(int capacity);
    Lab& setOpeningHours(const std::string& openTime, const std::string& closeTime);
    Lab& setActive(bool active) noexcept;

    friend std::ostream& operator<<(std::ostream& out, const Lab& lab);

private:
    std::string code_;  // unique, e.g. "CSL-101"
    std::string name_;
    std::string building_;
    int capacity_;
    int openMinute_ = 0;
    int closeMinute_ = 0;
    bool active_;
};

}  // namespace crm::models
