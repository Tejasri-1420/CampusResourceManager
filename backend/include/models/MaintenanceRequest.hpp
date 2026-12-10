// backend/include/models/MaintenanceRequest.hpp
//
// A repair ticket for one equipment item.
//
//   OPEN --assignTo()--> ASSIGNED --startWork()--> IN_PROGRESS
//                           |                         |
//                           +--resolve() / markUnrepairable()--> RESOLVED | UNREPAIRABLE
//
// UNARY operator overloading:
//   ++ticket   (prefix)  escalates priority one level, returns the ticket itself
//   ticket++   (postfix) escalates too, but returns a COPY of the old value.
//              The unused `int` parameter is how C++ tells postfix from prefix.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

#include "models/DateTime.hpp"
#include "models/Enums.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

class MaintenanceRequest : public PersistentEntity {
public:
    static constexpr std::size_t kMaxDescriptionLength = 1000;

    MaintenanceRequest(long long id, long long equipmentId, long long reportedBy,
                       Priority priority, std::string description,
                       MaintenanceStatus status = MaintenanceStatus::Open,
                       DateTime reportedAt = DateTime::now());

    long long equipmentId() const noexcept { return equipmentId_; }
    long long reportedBy() const noexcept { return reportedBy_; }
    const std::optional<long long>& technicianId() const noexcept { return technicianId_; }
    Priority priority() const noexcept { return priority_; }
    MaintenanceStatus status() const noexcept { return status_; }
    const std::string& description() const noexcept { return description_; }
    const std::string& resolutionNote() const noexcept { return resolutionNote_; }
    const DateTime& reportedAt() const noexcept { return reportedAt_; }
    const std::optional<DateTime>& resolvedAt() const noexcept { return resolvedAt_; }

    bool isOpen() const noexcept;  // OPEN, ASSIGNED or IN_PROGRESS

    void assignTo(long long technicianId);  // OPEN or ASSIGNED -> ASSIGNED
    void startWork();                        // ASSIGNED -> IN_PROGRESS
    void resolve(const std::string& note, const DateTime& when);
    void markUnrepairable(const std::string& note, const DateTime& when);

    // Used only by the repository when loading an existing row.
    void restoreHistory(std::optional<long long> technicianId, std::string resolutionNote,
                        std::optional<DateTime> resolvedAt);

    MaintenanceRequest& operator++();    // prefix:  ++ticket
    MaintenanceRequest operator++(int);  // postfix: ticket++

    // Higher priority first; same priority -> reported earlier first.
    bool isMoreUrgentThan(const MaintenanceRequest& other) const noexcept;

    friend std::ostream& operator<<(std::ostream& out, const MaintenanceRequest& request);

private:
    void close(MaintenanceStatus finalStatus, const std::string& note, const DateTime& when);

    long long equipmentId_;
    long long reportedBy_;
    std::optional<long long> technicianId_;
    Priority priority_;
    MaintenanceStatus status_;
    std::string description_;
    std::string resolutionNote_;
    DateTime reportedAt_;
    std::optional<DateTime> resolvedAt_;
};

}  // namespace crm::models
