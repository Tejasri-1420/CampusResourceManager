// backend/include/repositories/SessionRepository.hpp
#pragma once

#include <optional>
#include <string>

#include "models/Session.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class SessionRepository : public Repository<models::Session> {
public:
    using Repository::Repository;

    long long insert(models::Session& session) override;
    void update(const models::Session& session) override;  // expiry time

    std::optional<models::Session> findByTokenHash(const std::string& tokenHash) const;
    bool removeByTokenHash(const std::string& tokenHash);
    int removeForUser(long long userId);              // log a user out everywhere
    int removeExpired(const models::DateTime& now);   // housekeeping

protected:
    const char* tableName() const noexcept override { return "sessions"; }
    const char* selectColumns() const noexcept override {
        return "id, user_id, token_hash, created_at, expires_at";
    }
    const char* entityLabel() const noexcept override { return "Session"; }
    models::Session mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
