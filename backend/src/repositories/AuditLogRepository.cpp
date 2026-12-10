// backend/src/repositories/AuditLogRepository.cpp
#include "repositories/AuditLogRepository.hpp"

#include <stdexcept>

namespace crm::repositories {

using models::AuditLog;
using models::DateTime;

AuditLog AuditLogRepository::mapRow(const database::Statement& row) const {
    return AuditLog(row.columnInt64(0), row.columnOptionalInt64(1), row.columnText(2),
                    row.columnText(3), row.columnOptionalInt64(4), row.columnText(5),
                    DateTime::parse(row.columnText(6)));
}

long long AuditLogRepository::insert(AuditLog& entry) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO audit_logs (user_id, action, entity_type, entity_id, details, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?)");
    statement.bindAll(entry.userId(), entry.action(), entry.entityType(), entry.entityId(),
                      entry.details(), entry.createdAt().toString());
    statement.run();
    const long long id = db_.lastInsertId();
    entry.assignId(id);
    return id;
}

void AuditLogRepository::update(const AuditLog&) {
    throw std::logic_error("Audit log entries are immutable");
}

std::vector<AuditLog> AuditLogRepository::findRecent(int limit) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " ORDER BY id DESC LIMIT ?");
    statement.bind(1, limit);
    return collect(statement);
}

}  // namespace crm::repositories
