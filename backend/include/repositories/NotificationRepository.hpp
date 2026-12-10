// backend/include/repositories/NotificationRepository.hpp
#pragma once

#include <vector>

#include "models/Notification.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class NotificationRepository : public Repository<models::Notification> {
public:
    using Repository::Repository;

    long long insert(models::Notification& notification) override;
    void update(const models::Notification& notification) override;  // read flag

    // Newest first, at most `limit` rows.
    std::vector<models::Notification> findByUser(long long userId, bool unreadOnly = false,
                                                 int limit = 50) const;
    int countUnread(long long userId) const;

    // Only marks it if it belongs to `userId` - a user can never touch
    // someone else's notification, even by guessing its id.
    bool markRead(long long notificationId, long long userId);
    int markAllRead(long long userId);

protected:
    const char* tableName() const noexcept override { return "notifications"; }
    const char* selectColumns() const noexcept override {
        return "id, user_id, type, message, is_read, created_at";
    }
    const char* entityLabel() const noexcept override { return "Notification"; }
    models::Notification mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
