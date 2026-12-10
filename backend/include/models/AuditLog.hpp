// backend/include/models/AuditLog.hpp
//
// One line of the audit trail: WHO did WHAT to WHICH record, and WHEN.
// An AuditLog is IMMUTABLE: it has getters but no setters, because history
// must never be edited. (Phase 3 also stops the repository from updating or
// deleting audit rows.)
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

#include "models/DateTime.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

class AuditLog : public PersistentEntity {
public:
    // action: UPPER_SNAKE_CASE such as "BOOKING_APPROVED".
    // userId: empty for actions done by the system itself.
    AuditLog(long long id, std::optional<long long> userId, std::string action,
             std::string entityType, std::optional<long long> entityId, std::string details,
             DateTime createdAt = DateTime::now());

    const std::optional<long long>& userId() const noexcept { return userId_; }
    const std::string& action() const noexcept { return action_; }
    const std::string& entityType() const noexcept { return entityType_; }
    const std::optional<long long>& entityId() const noexcept { return entityId_; }
    const std::string& details() const noexcept { return details_; }
    const DateTime& createdAt() const noexcept { return createdAt_; }

    // "2026-11-18 10:05 | user#3 | BOOKING_APPROVED | BOOKING#12 | details"
    friend std::ostream& operator<<(std::ostream& out, const AuditLog& entry);

private:
    std::optional<long long> userId_;
    std::string action_;
    std::string entityType_;
    std::optional<long long> entityId_;
    std::string details_;
    DateTime createdAt_;
};

}  // namespace crm::models
