// backend/include/models/User.hpp
//
// User is an ABSTRACT BASE CLASS: it has pure virtual functions (`= 0`), so
// you can never create a plain User - only a Student, Faculty, Technician or
// Admin. Code that does not care which role it has works with `User&` or
// `std::unique_ptr<User>`, and the correct derived function runs at runtime
// (runtime polymorphism).
//
// Security note: User deliberately has NO password-hash member. The hash is
// only handled inside AuthenticationService/UserRepository, so a User object
// can be logged or turned into JSON without any risk of leaking it.
#pragma once

#include <atomic>
#include <iosfwd>
#include <set>
#include <string>
#include <vector>

#include "models/Enums.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

using PermissionSet = std::set<Permission>;

// User gets id() / assignId() from PersistentEntity.
class User : public PersistentEntity {
public:
    User(long long id, std::string fullName, std::string email, std::string department,
         bool active = true);

    // VIRTUAL DESTRUCTOR: deleting a Student through a User* (which is what
    // std::unique_ptr<User> does) must run ~Student() first, then ~User().
    // Without `virtual`, only ~User() would run - undefined behaviour.
    virtual ~User();

    // Users are not copyable: copying through a base class reference would
    // "slice off" the derived part. Ownership is passed with unique_ptr.
    User(const User&) = delete;
    User& operator=(const User&) = delete;

    // ---- PURE VIRTUAL functions: each role MUST provide its own version.
    virtual Role role() const noexcept = 0;
    virtual const PermissionSet& permissions() const = 0;
    virtual std::vector<std::string> dashboardWidgets() const = 0;

    // ---- VIRTUAL function with a default: roles MAY override it.
    // How many PENDING/APPROVED bookings this user can hold at once.
    virtual int maxActiveBookings() const noexcept { return 0; }

    // ---- Non-virtual functions built on the virtual ones.
    bool can(Permission permission) const { return active_ && permissions().count(permission) != 0; }
    void require(Permission permission) const;  // throws UnauthorizedAccessException
    std::string roleName() const { return toString(role()); }

    // ---- Accessors (const member functions). id() is inherited.
    const std::string& fullName() const noexcept { return fullName_; }
    const std::string& email() const noexcept { return email_; }
    const std::string& department() const noexcept { return department_; }
    bool isActive() const noexcept { return active_; }

    // ---- Setters return *this (a reference to the object itself, via the
    // `this` pointer) so calls can be chained: user.setFullName(a).setActive(b);
    User& setFullName(std::string fullName);
    User& setDepartment(std::string department);
    User& setActive(bool active);

    // `this` is a pointer to the current object; comparing addresses tells
    // us whether two references point to the very same object.
    bool isSameUser(const User& other) const noexcept {
        return this == &other || (isPersisted() && id() == other.id());
    }

    // ---- STATIC members belong to the class, not to any one object.
    static int liveObjects() noexcept { return liveObjects_.load(); }
    static std::string normalizeEmail(const std::string& email);

    friend std::ostream& operator<<(std::ostream& out, const User& user);

protected:
    // Hook for operator<<: each role appends its own fields. Protected so
    // only derived classes (and the friend operator) can call it.
    virtual void printDetails(std::ostream& out) const;

    // PROTECTED data members: accessible in Student/Faculty/... but hidden
    // from all other code.
    std::string fullName_;
    std::string email_;
    std::string department_;
    bool active_;

private:
    // Counts User objects currently alive (all roles). std::atomic because
    // the web server creates users on several threads at the same time.
    // `inline static` (C++17) defines it right here - no .cpp line needed.
    inline static std::atomic<int> liveObjects_{0};
};

}  // namespace crm::models
