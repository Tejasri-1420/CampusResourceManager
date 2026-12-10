// backend/src/models/PersistentEntity.cpp
#include "models/PersistentEntity.hpp"

#include <stdexcept>
#include <string>

#include "exceptions/AppException.hpp"

namespace crm::models {

PersistentEntity::PersistentEntity(long long id) : id_(id) {
    if (id_ < 0) throw exceptions::ValidationException("Id cannot be negative");
}

void PersistentEntity::assignId(long long newId) {
    // These are programming errors (a bug in our code), not bad user input,
    // so they use the standard logic_error/invalid_argument types.
    if (isPersisted()) {
        throw std::logic_error("Id already assigned (" + std::to_string(id_) + ")");
    }
    if (newId <= 0) throw std::invalid_argument("Database ids must be positive");
    id_ = newId;
}

}  // namespace crm::models
