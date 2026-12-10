// backend/src/models/MaintenanceRequest.cpp
#include "models/MaintenanceRequest.hpp"

#include <ostream>
#include <utility>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::InvalidStateTransitionException;
using exceptions::ValidationException;

MaintenanceRequest::MaintenanceRequest(long long id, long long equipmentId, long long reportedBy,
                                       Priority priority, std::string description,
                                       MaintenanceStatus status, DateTime reportedAt)
    : PersistentEntity(id),
      equipmentId_(equipmentId),
      reportedBy_(reportedBy),
      priority_(priority),
      status_(status),
      description_(util::trim(description)),
      reportedAt_(reportedAt) {
    if (equipmentId_ <= 0) throw ValidationException("A maintenance request needs an equipment id");
    if (reportedBy_ <= 0) throw ValidationException("A maintenance request needs a reporter");
    if (description_.empty()) throw ValidationException("Please describe the problem");
    if (description_.size() > kMaxDescriptionLength) {
        throw ValidationException("Description is too long");
    }
}

bool MaintenanceRequest::isOpen() const noexcept {
    return status_ == MaintenanceStatus::Open || status_ == MaintenanceStatus::Assigned ||
           status_ == MaintenanceStatus::InProgress;
}

void MaintenanceRequest::assignTo(long long technicianId) {
    if (technicianId <= 0) throw ValidationException("Technician id is required");
    if (status_ != MaintenanceStatus::Open && status_ != MaintenanceStatus::Assigned) {
        throw InvalidStateTransitionException("Only OPEN or ASSIGNED requests can be assigned (now " +
                                              toString(status_) + ")");
    }
    technicianId_ = technicianId;
    status_ = MaintenanceStatus::Assigned;
}

void MaintenanceRequest::startWork() {
    if (status_ != MaintenanceStatus::Assigned) {
        throw InvalidStateTransitionException("Work can only start on an ASSIGNED request (now " +
                                              toString(status_) + ")");
    }
    status_ = MaintenanceStatus::InProgress;
}

void MaintenanceRequest::resolve(const std::string& note, const DateTime& when) {
    close(MaintenanceStatus::Resolved, note, when);
}

void MaintenanceRequest::markUnrepairable(const std::string& note, const DateTime& when) {
    close(MaintenanceStatus::Unrepairable, note, when);
}

void MaintenanceRequest::close(MaintenanceStatus finalStatus, const std::string& note,
                               const DateTime& when) {
    if (status_ != MaintenanceStatus::Assigned && status_ != MaintenanceStatus::InProgress) {
        throw InvalidStateTransitionException(
            "A request must be assigned to a technician before it can be closed (now " +
            toString(status_) + ")");
    }
    const std::string cleaned = util::trim(note);
    if (cleaned.empty()) throw ValidationException("Please describe what was done");
    if (when < reportedAt_) throw ValidationException("Resolution time is before the report time");

    status_ = finalStatus;
    resolutionNote_ = cleaned;
    resolvedAt_ = when;
}

void MaintenanceRequest::restoreHistory(std::optional<long long> technicianId,
                                        std::string resolutionNote,
                                        std::optional<DateTime> resolvedAt) {
    technicianId_ = technicianId;
    resolutionNote_ = std::move(resolutionNote);
    resolvedAt_ = resolvedAt;
}

MaintenanceRequest& MaintenanceRequest::operator++() {
    if (!isOpen()) {
        throw InvalidStateTransitionException("The priority of a closed request cannot change");
    }
    if (priority_ != Priority::Critical) {
        // static_cast: enum -> int (+1) -> enum. Safe because the values are 1..4.
        priority_ = static_cast<Priority>(static_cast<int>(priority_) + 1);
    }
    return *this;
}

MaintenanceRequest MaintenanceRequest::operator++(int) {
    MaintenanceRequest before(*this);  // copy the current state
    ++(*this);                          // reuse the prefix version
    return before;
}

bool MaintenanceRequest::isMoreUrgentThan(const MaintenanceRequest& other) const noexcept {
    if (priority_ != other.priority_) return priority_ > other.priority_;
    if (reportedAt_ != other.reportedAt_) return reportedAt_ < other.reportedAt_;
    return id() < other.id();  // final tie-breaker keeps the order stable
}

std::ostream& operator<<(std::ostream& out, const MaintenanceRequest& request) {
    out << "Ticket#" << request.id() << " [" << toString(request.priority_) << "] equipment#"
        << request.equipmentId_ << ' ' << toString(request.status_);
    if (request.technicianId_) out << " tech#" << *request.technicianId_;
    return out << ": " << request.description_;
}

}  // namespace crm::models
