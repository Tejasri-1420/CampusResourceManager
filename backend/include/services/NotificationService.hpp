// backend/include/services/NotificationService.hpp
//
// Module 8 (notifications). Other services call notify(); users read and
// clear only THEIR OWN notifications.
#pragma once

#include <string>
#include <vector>

#include "models/Notification.hpp"
#include "models/User.hpp"
#include "repositories/NotificationRepository.hpp"

namespace crm::services {

class NotificationService {
public:
    explicit NotificationService(repositories::NotificationRepository& notifications);

    // Long messages are shortened to fit (a notification must never make the
    // real action fail).
    void notify(long long userId, models::NotificationType type, const std::string& message);

    std::vector<models::Notification> listFor(const models::User& user, bool unreadOnly = false) const;
    int unreadCount(const models::User& user) const;
    void markRead(const models::User& user, long long notificationId);  // 404 if not theirs
    int markAllRead(const models::User& user);

private:
    repositories::NotificationRepository& notifications_;
};

}  // namespace crm::services
