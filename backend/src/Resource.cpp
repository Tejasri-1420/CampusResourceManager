#include "Resource.hpp"

#include <ostream>
#include <utility>

#include "Errors.hpp"
#include "User.hpp"

namespace labops {

std::string statusToString(Status s) {
    switch (s) {
        case Status::Available: return "AVAILABLE";
        case Status::Damaged: return "DAMAGED";
        case Status::Retired: return "RETIRED";
    }
    return "AVAILABLE";
}

Status statusFromString(const std::string& text) {
    if (text == "AVAILABLE") return Status::Available;
    if (text == "DAMAGED") return Status::Damaged;
    if (text == "RETIRED") return Status::Retired;
    throw ValidationError("Unknown status: " + text);
}

Resource::Resource(int id, std::string code, std::string name, std::string location, int units, Status status)
    : id_(id), code_(std::move(code)), name_(std::move(name)), location_(std::move(location)),
      units_(units), status_(status) {
    if (code_.empty() || name_.empty()) throw ValidationError("Code and name are required");
    if (units_ < 1) throw ValidationError("There must be at least 1 unit");
}

std::string Resource::describe() const { return code_ + " " + name_; }

bool Resource::canBeBookedBy(const User&) const { return true; }

std::ostream& operator<<(std::ostream& out, const Resource& r) {
    // describe() is virtual, so this prints the Equipment or Lab version
    return out << r.describe() << " [" << statusToString(r.status_) << "]";
}

Equipment::Equipment(int id, std::string code, std::string name, std::string location, int units,
                     Status status, std::string category)
    : Resource(id, std::move(code), std::move(name), std::move(location), units, status),
      category_(std::move(category)) {}

std::string Equipment::describe() const {
    return Resource::describe() + " (" + std::to_string(units_) + " units, " + category_ + ")";
}

Lab::Lab(int id, std::string code, std::string name, std::string location, int seats, Status status)
    : Resource(id, std::move(code), std::move(name), std::move(location), 1, status), seats_(seats) {}

std::string Lab::describe() const {
    return Resource::describe() + " (lab, " + std::to_string(seats_) + " seats)";
}

bool Lab::canBeBookedBy(const User& user) const { return !user.needsApproval(); }

}  // namespace labops
