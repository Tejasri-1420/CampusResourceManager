// backend/include/models/Notification.hpp
//
// A message shown to one user, e.g. "Your booking #12 was approved".
#pragma once

#include <string>

#include "models/DateTime.hpp"
#include "models/Enums.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

class Notification : public PersistentEntity {
public:
    static constexpr std::size_t kMaxMessageLength = 500;

    // createdAt has a DEFAULT ARGUMENT that is a function call: it is
    // evaluated each time the constructor is called without that argument.
    Notification(long long id, long long userId, NotificationType type, std::string message,
                 bool read = false, DateTime createdAt = DateTime::now());

    long long userId() const noexcept { return userId_; }
    NotificationType type() const noexcept { return type_; }
    const std::string& message() const noexcept { return message_; }
    bool isRead() const noexcept { return read_; }
    const DateTime& createdAt() const noexcept { return createdAt_; }

    void markRead() noexcept { read_ = true; }

private:
    long long userId_;
    NotificationType type_;
    std::string message_;
    bool read_;
    DateTime createdAt_;
};

}  // namespace crm::models
