// backend/include/repositories/AuditLogRepository.hpp
//
// Derives from AppendOnlyRepository, so the public interface is only:
// append(), findById(), getById(), findAll(), findPage(), count(), findRecent().
// `auditRepository.update(...)` or `.remove(...)` does not compile.
// The database triggers in schema.sql block UPDATE/DELETE as well.
#pragma once

#include <vector>

#include "models/AuditLog.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class AuditLogRepository : public AppendOnlyRepository<models::AuditLog> {
public:
    using AppendOnlyRepository::AppendOnlyRepository;

    std::vector<models::AuditLog> findRecent(int limit = 50) const;  // newest first

private:
    // Required by Repository's pure virtual functions, but kept PRIVATE.
    long long insert(models::AuditLog& entry) override;  // reached through append()
    void update(const models::AuditLog& entry) override;  // always throws

    const char* tableName() const noexcept override { return "audit_logs"; }
    const char* selectColumns() const noexcept override {
        return "id, user_id, action, entity_type, entity_id, details, created_at";
    }
    const char* entityLabel() const noexcept override { return "Audit entry"; }
    models::AuditLog mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
