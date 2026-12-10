// backend/src/models/Session.cpp
#include "models/Session.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "exceptions/AppException.hpp"

namespace crm::models {

Session::Session(long long id, long long userId, std::string tokenHash, DateTime createdAt,
                 DateTime expiresAt)
    : PersistentEntity(id),
      userId_(userId),
      tokenHash_(std::move(tokenHash)),
      createdAt_(createdAt),
      expiresAt_(expiresAt) {
    using exceptions::ValidationException;
    if (userId_ <= 0) throw ValidationException("A session must belong to a user");
    const bool isSha256Hex =
        tokenHash_.size() == 64 && std::all_of(tokenHash_.begin(), tokenHash_.end(), [](unsigned char c) {
            return std::isxdigit(c) != 0;
        });
    if (!isSha256Hex) throw ValidationException("Session token hash must be 64 hex characters");
    if (!(createdAt_ < expiresAt_)) throw ValidationException("A session must expire after it starts");
}

}  // namespace crm::models
