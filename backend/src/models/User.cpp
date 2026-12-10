// backend/src/models/User.cpp
#include "models/User.hpp"

#include <ostream>
#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::UnauthorizedAccessException;
using exceptions::ValidationException;

namespace {

constexpr std::size_t kMaxNameLength = 100;

// Deliberately simple check: one '@', something before it, a '.' after it,
// no spaces. Real verification happens by sending an email (out of scope).
bool looksLikeEmail(const std::string& email) {
    const auto at = email.find('@');
    if (at == std::string::npos || at == 0) return false;
    if (email.find('@', at + 1) != std::string::npos) return false;
    if (email.find(' ') != std::string::npos) return false;
    const auto dot = email.find('.', at + 2);
    return dot != std::string::npos && dot + 1 < email.size();
}

std::string validatedName(const std::string& rawName) {
    std::string name = util::trim(rawName);
    if (name.empty()) throw ValidationException("Full name is required");
    if (name.size() > kMaxNameLength) throw ValidationException("Full name is too long");
    return name;
}

}  // namespace

// CONSTRUCTOR with a member initializer list (the part after the colon):
// members are initialised directly instead of default-constructed first.
User::User(long long id, std::string fullName, std::string email, std::string department,
           bool active)
    : PersistentEntity(id),  // base class first (it rejects negative ids)
      fullName_(validatedName(fullName)),
      email_(normalizeEmail(email)),
      department_(util::trim(department)),
      active_(active) {
    if (!looksLikeEmail(email_)) throw ValidationException("Invalid email address: '" + email + "'");

    // Reached only if nothing above threw. If a constructor throws, the
    // object never existed and its destructor will NOT run - so counting
    // here (and not earlier) keeps liveObjects_ correct.
    ++liveObjects_;
}

User::~User() { --liveObjects_; }

void User::require(Permission permission) const {
    if (!active_) throw UnauthorizedAccessException("This account has been deactivated");
    if (!can(permission)) {
        throw UnauthorizedAccessException(roleName() + " accounts do not have the " +
                                          toString(permission) + " permission");
    }
}

std::string User::normalizeEmail(const std::string& email) {
    return util::toLower(util::trim(email));
}

User& User::setFullName(std::string fullName) {
    this->fullName_ = validatedName(fullName);  // `this->` written out for clarity
    return *this;
}

User& User::setDepartment(std::string department) {
    this->department_ = util::trim(department);
    return *this;
}

User& User::setActive(bool active) {
    this->active_ = active;
    return *this;
}

void User::printDetails(std::ostream& out) const {
    if (!department_.empty()) out << ", dept=" << department_;
    if (!active_) out << ", INACTIVE";
}

std::ostream& operator<<(std::ostream& out, const User& user) {
    out << user.roleName() << '#' << user.id() << ' ' << user.fullName_ << " <" << user.email_
        << '>';
    user.printDetails(out);  // virtual call: the derived class adds its own fields
    return out;
}

}  // namespace crm::models
