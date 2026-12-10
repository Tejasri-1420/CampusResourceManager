// backend/include/services/AuditTrail.hpp
//
// One line for services to record "who did what to which record".
// When called inside a Transaction, the audit row is part of the same
// all-or-nothing change: if the action is rolled back, so is its audit entry.
#pragma once

#include <string>

#include "models/User.hpp"
#include "repositories/AuditLogRepository.hpp"

namespace crm::services {

class AuditTrail {
public:
    explicit AuditTrail(repositories::AuditLogRepository& repository) : repository_(repository) {}

    void record(const models::User& actor, const std::string& action, const std::string& entityType,
                long long entityId, const std::string& details = "") {
        models::AuditLog entry(0, actor.id(), action, entityType, entityId, details);
        repository_.append(entry);
    }

private:
    repositories::AuditLogRepository& repository_;
};

}  // namespace crm::services
