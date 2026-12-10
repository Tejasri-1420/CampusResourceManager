// backend/src/repositories/NotificationRepository.cpp
#include "repositories/NotificationRepository.hpp"

namespace crm::repositories {

using models::DateTime;
using models::Notification;

Notification NotificationRepository::mapRow(const database::Statement& row) const {
    return Notification(row.columnInt64(0), row.columnInt64(1),
                        models::parseNotificationType(row.columnText(2)), row.columnText(3),
                        row.columnInt(4) != 0, DateTime::parse(row.columnText(5)));
}

long long NotificationRepository::insert(Notification& notification) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO notifications (user_id, type, message, is_read, created_at) "
        "VALUES (?, ?, ?, ?, ?)");
    statement.bindAll(notification.userId(), models::toString(notification.type()),
                      notification.message(), notification.isRead(),
                      notification.createdAt().toString());
    statement.run();
    const long long id = db_.lastInsertId();
    notification.assignId(id);
    return id;
}

void NotificationRepository::update(const Notification& notification) {
    auto guard = db_.lock();
    database::Statement statement = prepare("UPDATE notifications SET is_read = ? WHERE id = ?");
    statement.bindAll(notification.isRead(), notification.id());
    statement.run();
    requireChanged(notification.id());
}

std::vector<Notification> NotificationRepository::findByUser(long long userId, bool unreadOnly,
                                                             int limit) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        selectSql() + " WHERE user_id = ?" + (unreadOnly ? " AND is_read = 0" : "") +
        " ORDER BY id DESC LIMIT ?");
    statement.bindAll(userId, limit);
    return collect(statement);
}

int NotificationRepository::countUnread(long long userId) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare("SELECT COUNT(*) FROM notifications WHERE user_id = ? AND is_read = 0");
    statement.bind(1, userId);
    statement.step();
    return statement.columnInt(0);
}

bool NotificationRepository::markRead(long long notificationId, long long userId) {
    auto guard = db_.lock();
    database::Statement statement =
        prepare("UPDATE notifications SET is_read = 1 WHERE id = ? AND user_id = ?");
    statement.bindAll(notificationId, userId);
    statement.run();
    return db_.changes() > 0;
}

int NotificationRepository::markAllRead(long long userId) {
    auto guard = db_.lock();
    database::Statement statement =
        prepare("UPDATE notifications SET is_read = 1 WHERE user_id = ? AND is_read = 0");
    statement.bind(1, userId);
    statement.run();
    return db_.changes();
}

}  // namespace crm::repositories
