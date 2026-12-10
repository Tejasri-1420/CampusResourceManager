// backend/src/models/Notification.cpp
#include "models/Notification.hpp"

#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

Notification::Notification(long long id, long long userId, NotificationType type,
                           std::string message, bool read, DateTime createdAt)
    : PersistentEntity(id),
      userId_(userId),
      type_(type),
      message_(util::trim(message)),
      read_(read),
      createdAt_(createdAt) {
    if (userId_ <= 0) throw exceptions::ValidationException("Notification needs a recipient");
    if (message_.empty()) throw exceptions::ValidationException("Notification message is empty");
    if (message_.size() > kMaxMessageLength) {
        throw exceptions::ValidationException("Notification message is too long");
    }
}

}  // namespace crm::models
