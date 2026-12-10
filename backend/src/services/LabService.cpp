// backend/src/services/LabService.cpp
#include "services/LabService.hpp"

#include <algorithm>
#include <iterator>

#include "exceptions/AppException.hpp"

namespace crm::services {

using models::Lab;
using models::Permission;
using models::User;

LabService::LabService(repositories::LabRepository& labs, repositories::BookingRepository& bookings,
                       AuditTrail& audit)
    : labs_(labs), bookings_(bookings), audit_(audit) {}

std::vector<Lab> LabService::list(const User& actor, bool includeInactive) const {
    actor.require(Permission::ViewLabs);
    if (includeInactive) {
        actor.require(Permission::ManageLabs);
        return labs_.findAll();
    }
    return labs_.findActive();
}

Lab LabService::get(const User& actor, long long id) const {
    actor.require(Permission::ViewLabs);
    Lab lab = labs_.getById(id);
    // Inactive labs are invisible to everyone except lab managers.
    if (!lab.isActive() && !actor.can(Permission::ManageLabs)) {
        throw exceptions::NotFoundException("Lab #" + std::to_string(id) + " was not found");
    }
    return lab;
}

std::vector<models::Booking> LabService::schedule(const User& actor, long long labId,
                                                  const models::DateTime& from,
                                                  const models::DateTime& to) const {
    get(actor, labId);  // permission + existence check
    const models::TimeSlot window(from, to);  // throws if `to` is not after `from`
    if (window.durationMinutes() > kMaxScheduleDays * 24LL * 60) {
        throw exceptions::ValidationException("A schedule can cover at most " +
                                              std::to_string(kMaxScheduleDays) + " days");
    }
    return bookings_.findScheduled(models::ResourceType::Lab, labId, window);  // incl. completed
}

Lab LabService::add(const User& actor, const LabDraft& draft) {
    actor.require(Permission::ManageLabs);
    Lab lab(0, draft.code, draft.name, draft.building, draft.capacity, draft.openTime,
            draft.closeTime, draft.active);
    if (labs_.findByCode(lab.code())) {
        throw exceptions::ConstraintViolationException("Lab code " + lab.code() + " is already in use", 0);
    }
    labs_.insert(lab);
    audit_.record(actor, "LAB_ADDED", "LAB", lab.id(), lab.code());
    return lab;
}

Lab LabService::update(const User& actor, long long id, const LabDraft& draft) {
    actor.require(Permission::ManageLabs);
    labs_.getById(id);  // 404 if missing
    Lab edited(id, draft.code, draft.name, draft.building, draft.capacity, draft.openTime,
               draft.closeTime, draft.active);
    labs_.update(edited);
    audit_.record(actor, "LAB_UPDATED", "LAB", id, edited.code());
    return edited;
}

void LabService::remove(const User& actor, long long id) {
    actor.require(Permission::ManageLabs);
    const Lab lab = labs_.getById(id);
    try {
        labs_.remove(id);
    } catch (const exceptions::ConstraintViolationException&) {
        throw exceptions::ConstraintViolationException(
            lab.code() + " still has equipment or bookings and cannot be deleted. Deactivate it instead.", 0);
    }
    audit_.record(actor, "LAB_DELETED", "LAB", id, lab.code());
}

}  // namespace crm::services
