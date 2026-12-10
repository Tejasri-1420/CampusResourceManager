// backend/src/models/AuditLog.cpp
#include "models/AuditLog.hpp"

#include <algorithm>
#include <cctype>
#include <ostream>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::ValidationException;

namespace {

bool isUpperSnakeCase(const std::string& text) {
    return !text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) {
        return std::isupper(c) != 0 || std::isdigit(c) != 0 || c == '_';
    });
}

}  // namespace

AuditLog::AuditLog(long long id, std::optional<long long> userId, std::string action,
                   std::string entityType, std::optional<long long> entityId,
                   std::string details, DateTime createdAt)
    : PersistentEntity(id),
      userId_(userId),
      action_(util::trim(action)),
      entityType_(util::toUpper(util::trim(entityType))),
      entityId_(entityId),
      details_(util::trim(details)),
      createdAt_(createdAt) {
    if (!isUpperSnakeCase(action_) || action_.size() > 64) {
        throw ValidationException("Audit action must be UPPER_SNAKE_CASE, got '" + action_ + "'");
    }
    if (userId_ && *userId_ <= 0) throw ValidationException("Audit user id must be positive");
    if (details_.size() > 1000) details_.resize(1000);  // never fail an audit write for length
}

std::ostream& operator<<(std::ostream& out, const AuditLog& entry) {
    out << entry.createdAt_ << " | ";
    if (entry.userId_) {
        out << "user#" << *entry.userId_;
    } else {
        out << "system";
    }
    out << " | " << entry.action_;
    if (!entry.entityType_.empty()) {
        out << " | " << entry.entityType_;
        if (entry.entityId_) out << '#' << *entry.entityId_;
    }
    if (!entry.details_.empty()) out << " | " << entry.details_;
    return out;
}

}  // namespace crm::models
