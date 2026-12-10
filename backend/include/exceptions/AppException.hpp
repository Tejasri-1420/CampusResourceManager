// backend/include/exceptions/AppException.hpp
//
// All application errors. Every class derives (indirectly) from
// std::exception, so they fit into the C++ standard exception hierarchy:
//
//   std::exception
//     └─ std::runtime_error
//          └─ AppException            (httpStatus() + machine-readable code())
//               ├─ ValidationException             400  bad input
//               ├─ InvalidUserException            401  wrong login / unknown session
//               ├─ UnauthorizedAccessException     403  logged in, but not allowed
//               ├─ NotFoundException               404  record does not exist
//               ├─ BookingConflictException        409  time slot already taken
//               ├─ EquipmentUnavailableException   409  damaged / retired / in repair
//               ├─ InvalidStateTransitionException 409  e.g. approving a cancelled booking
//               ├─ TooManyRequestsException        429  too many failed logins
//               └─ DatabaseException               500  SQLite failure
//                    └─ ConstraintViolationException 409 UNIQUE/FK/CHECK rule broken
//
// The route layer (Phase 4) catches AppException once and turns it into a
// JSON response with httpStatus() as the HTTP status code.
#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace crm::exceptions {

class AppException : public std::runtime_error {
public:
    int httpStatus() const noexcept { return httpStatus_; }
    const std::string& code() const noexcept { return code_; }

protected:
    // Protected: code must throw a specific subclass, never a vague AppException.
    AppException(int httpStatus, std::string code, const std::string& message)
        : std::runtime_error(message), httpStatus_(httpStatus), code_(std::move(code)) {}

private:
    int httpStatus_;
    std::string code_;
};

class ValidationException : public AppException {
public:
    explicit ValidationException(const std::string& message)
        : AppException(400, "VALIDATION_ERROR", message) {}
};

class InvalidUserException : public AppException {
public:
    explicit InvalidUserException(const std::string& message = "Invalid email or password")
        : AppException(401, "INVALID_USER", message) {}
};

class UnauthorizedAccessException : public AppException {
public:
    explicit UnauthorizedAccessException(const std::string& message)
        : AppException(403, "FORBIDDEN", message) {}
};

class NotFoundException : public AppException {
public:
    explicit NotFoundException(const std::string& message)
        : AppException(404, "NOT_FOUND", message) {}
};

class BookingConflictException : public AppException {
public:
    explicit BookingConflictException(const std::string& message)
        : AppException(409, "BOOKING_CONFLICT", message) {}
};

class EquipmentUnavailableException : public AppException {
public:
    explicit EquipmentUnavailableException(const std::string& message)
        : AppException(409, "EQUIPMENT_UNAVAILABLE", message) {}
};

class InvalidStateTransitionException : public AppException {
public:
    explicit InvalidStateTransitionException(const std::string& message)
        : AppException(409, "INVALID_STATE_TRANSITION", message) {}
};

class TooManyRequestsException : public AppException {
public:
    explicit TooManyRequestsException(const std::string& message)
        : AppException(429, "TOO_MANY_REQUESTS", message) {}
};

class DatabaseException : public AppException {
public:
    explicit DatabaseException(const std::string& message, int sqliteCode = 0)
        : AppException(500, "DATABASE_ERROR", message), sqliteCode_(sqliteCode) {}

    // The (extended) SQLite result code, e.g. 2067 = SQLITE_CONSTRAINT_UNIQUE.
    int sqliteCode() const noexcept { return sqliteCode_; }

protected:
    DatabaseException(int httpStatus, std::string code, const std::string& message, int sqliteCode)
        : AppException(httpStatus, std::move(code), message), sqliteCode_(sqliteCode) {}

private:
    int sqliteCode_;
};

// A UNIQUE, FOREIGN KEY, CHECK or NOT NULL rule in schema.sql was broken,
// e.g. a duplicate email or deleting a lab that still holds equipment.
class ConstraintViolationException : public DatabaseException {
public:
    ConstraintViolationException(const std::string& message, int sqliteCode)
        : DatabaseException(409, "CONSTRAINT_VIOLATION", message, sqliteCode) {}
};

}  // namespace crm::exceptions
