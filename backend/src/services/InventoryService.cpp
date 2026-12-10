// backend/src/services/InventoryService.cpp
#include "services/InventoryService.hpp"

#include "exceptions/AppException.hpp"

namespace crm::services {

using models::Equipment;
using models::Permission;
using models::User;

InventoryService::InventoryService(repositories::EquipmentRepository& equipment,
                                   repositories::LabRepository& labs,
                                   repositories::BookingRepository& bookings, AuditTrail& audit)
    : equipment_(equipment), labs_(labs), bookings_(bookings), audit_(audit) {}

// ------------------------------------------------------------------ viewing

std::optional<Equipment> InventoryService::search(const User& actor, long long id) const {
    actor.require(Permission::ViewEquipment);
    return equipment_.search(id);
}

std::vector<Equipment> InventoryService::search(const User& actor, const std::string& text) const {
    actor.require(Permission::ViewEquipment);
    return equipment_.search(text);
}

std::vector<Equipment> InventoryService::search(const User& actor, const std::string& text,
                                                const std::string& category) const {
    actor.require(Permission::ViewEquipment);
    return equipment_.search(text, category);
}

std::vector<Equipment> InventoryService::listByLab(const User& actor, long long labId) const {
    actor.require(Permission::ViewEquipment);
    requireLabExists(labId);  // an unknown lab is a 404, not an empty list (found by the robustness tests)
    return equipment_.findByLab(labId);
}

Equipment InventoryService::get(const User& actor, long long id) const {
    actor.require(Permission::ViewEquipment);
    return equipment_.getById(id);
}

std::map<long long, int> InventoryService::unitsInUseAt(const models::DateTime& moment) const {
    return bookings_.equipmentUnitsInUseAt(moment);
}

// ----------------------------------------------------------------- managing

void InventoryService::requireLabExists(const std::optional<long long>& labId) const {
    if (labId && !labs_.findById(*labId)) {
        throw exceptions::NotFoundException("Lab #" + std::to_string(*labId) + " was not found");
    }
}

Equipment InventoryService::add(const User& actor, const EquipmentDraft& draft) {
    actor.require(Permission::ManageEquipment);
    requireLabExists(draft.labId);
    Equipment item(0, draft.assetTag, draft.name, draft.category, draft.labId, draft.quantityTotal,
                   models::EquipmentStatus::Available, draft.conditionNote);
    if (equipment_.findByAssetTag(item.assetTag())) {
        throw exceptions::ConstraintViolationException("Asset tag " + item.assetTag() + " is already in use", 0);
    }
    equipment_.insert(item);
    audit_.record(actor, "EQUIPMENT_ADDED", "EQUIPMENT", item.id(), item.assetTag() + " " + item.name());
    return item;
}

Equipment InventoryService::update(const User& actor, long long id, const EquipmentDraft& draft) {
    actor.require(Permission::ManageEquipment);
    const Equipment existing = equipment_.getById(id);
    requireLabExists(draft.labId);
    // Build the edited version; the physical status is changed only through
    // changeStatus() / the maintenance workflow, never by a plain edit.
    Equipment edited(id, draft.assetTag, draft.name, draft.category, draft.labId, draft.quantityTotal,
                     existing.status(), draft.conditionNote);
    equipment_.update(edited);
    audit_.record(actor, "EQUIPMENT_UPDATED", "EQUIPMENT", id, edited.assetTag());
    return edited;
}

Equipment InventoryService::changeStatus(const User& actor, long long id, models::EquipmentStatus status) {
    actor.require(Permission::ManageEquipment);
    Equipment item = equipment_.getById(id);
    const std::string previous = models::toString(item.status());
    item.changeStatus(status);  // InvalidStateTransitionException (409) if not allowed
    equipment_.update(item);
    audit_.record(actor, "EQUIPMENT_STATUS_CHANGED", "EQUIPMENT", id,
                  previous + " -> " + models::toString(status));
    return item;
}

void InventoryService::remove(const User& actor, long long id) {
    actor.require(Permission::ManageEquipment);
    const Equipment item = equipment_.getById(id);
    try {
        equipment_.remove(id);
    } catch (const exceptions::ConstraintViolationException&) {
        // The database refused (ON DELETE RESTRICT): bookings or tickets refer
        // to this item. Replace the technical error with advice the user can act on.
        throw exceptions::ConstraintViolationException(
            item.name() + " has booking or maintenance history and cannot be deleted. Retire it instead.", 0);
    }
    audit_.record(actor, "EQUIPMENT_DELETED", "EQUIPMENT", id, item.assetTag() + " " + item.name());
}

}  // namespace crm::services
