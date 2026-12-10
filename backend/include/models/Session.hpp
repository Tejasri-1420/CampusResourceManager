// backend/include/models/Session.hpp
//
// One logged-in browser. The browser holds a random token in a cookie; the
// database holds only the SHA-256 hash of that token (tokenHash), so the
// raw token never touches the disk.
#pragma once

#include <string>

#include "models/DateTime.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

class Session : public PersistentEntity {
public:
    Session(long long id, long long userId, std::string tokenHash, DateTime createdAt,
            DateTime expiresAt);

    long long userId() const noexcept { return userId_; }
    const std::string& tokenHash() const noexcept { return tokenHash_; }
    const DateTime& createdAt() const noexcept { return createdAt_; }
    const DateTime& expiresAt() const noexcept { return expiresAt_; }

    bool isExpired(const DateTime& now) const noexcept { return now >= expiresAt_; }

private:
    long long userId_;
    std::string tokenHash_;
    DateTime createdAt_;
    DateTime expiresAt_;
};

}  // namespace crm::models
