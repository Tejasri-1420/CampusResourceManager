#pragma once
// Our own exception classes (Unit V: user-defined exceptions).
// Each one knows which HTTP status code the server should send back.
#include <stdexcept>
#include <string>

namespace labops {

class AppError : public std::runtime_error {
public:
    AppError(const std::string& message, int httpStatus)
        : std::runtime_error(message), status_(httpStatus) {}
    int httpStatus() const { return status_; }

private:
    int status_;
};

// Bad input, e.g. an end time before the start time
class ValidationError : public AppError {
public:
    explicit ValidationError(const std::string& m) : AppError(m, 400) {}
};

// Not logged in, or wrong password
class LoginError : public AppError {
public:
    explicit LoginError(const std::string& m) : AppError(m, 401) {}
};

// Logged in, but your role is not allowed to do this
class PermissionError : public AppError {
public:
    explicit PermissionError(const std::string& m) : AppError(m, 403) {}
};

class NotFoundError : public AppError {
public:
    explicit NotFoundError(const std::string& m) : AppError(m, 404) {}
};

// The request clashes with existing data, e.g. not enough units are free
class ConflictError : public AppError {
public:
    explicit ConflictError(const std::string& m) : AppError(m, 409) {}
};

}  // namespace labops
