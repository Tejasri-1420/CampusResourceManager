// backend/include/services/AuditTrail.hpp
//
// One line for services to record "who did what to which record", and the
// read side for administrators (Permission::ViewAuditLog).
// When record() is called inside a Transaction, the audit row is part of the
// same all-or-nothing change: if the action is rolled back, so is its entry.
#pragma once

#include <string>
#include <vector>

#include "models/User.hpp"
#include "repositories/AuditLogRepository.hpp"

namespace crm::services {

class AuditTrail {
public:
    static constexpr int kMaxEntries = 200;

    explicit AuditTrail(repositories::AuditLogRepository& repository) : repository_(repository) {}

    void record(const models::User& actor, const std::string& action, const std::string& entityType,
                long long entityId, const std::string& details = "") {
        models::AuditLog entry(0, actor.id(), action, entityType, entityId, details);
        repository_.append(entry);
    }

    // OVERLOAD for actions that aren't about one particular record (e.g. an export).
    void record(const models::User& actor, const std::string& action, const std::string& details) {
        models::AuditLog entry(0, actor.id(), action, "", std::nullopt, details);
        repository_.append(entry);
    }

    // Newest first. There is deliberately no way to edit or delete entries.
    std::vector<models::AuditLog> recent(const models::User& actor, int limit) const {
        actor.require(models::Permission::ViewAuditLog);
        return repository_.findRecent(limit < 1 ? 1 : (limit > kMaxEntries ? kMaxEntries : limit));
    }

private:
    repositories::AuditLogRepository& repository_;
};

}  // namespace crm::services
