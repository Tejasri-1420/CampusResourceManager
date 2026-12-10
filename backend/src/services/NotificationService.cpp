// backend/src/services/NotificationService.cpp
#include "services/NotificationService.hpp"

#include "exceptions/AppException.hpp"

namespace crm::services {

NotificationService::NotificationService(repositories::NotificationRepository& notifications)
    : notifications_(notifications) {}

void NotificationService::notify(long long userId, models::NotificationType type,
                                 const std::string& message) {
    constexpr std::size_t kLimit = models::Notification::kMaxMessageLength;
    const std::string text = message.size() <= kLimit ? message : message.substr(0, kLimit - 3) + "...";
    models::Notification notification(0, userId, type, text);
    notifications_.insert(notification);
}

std::vector<models::Notification> NotificationService::listFor(const models::User& user,
                                                               bool unreadOnly) const {
    return notifications_.findByUser(user.id(), unreadOnly);
}

int NotificationService::unreadCount(const models::User& user) const {
    return notifications_.countUnread(user.id());
}

void NotificationService::markRead(const models::User& user, long long notificationId) {
    // The WHERE clause includes user_id, so another user's id simply "isn't found".
    if (!notifications_.markRead(notificationId, user.id())) {
        throw exceptions::NotFoundException("Notification #" + std::to_string(notificationId) +
                                            " was not found");
    }
}

int NotificationService::markAllRead(const models::User& user) {
    return notifications_.markAllRead(user.id());
}

}  // namespace crm::services
