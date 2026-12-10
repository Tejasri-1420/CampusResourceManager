// backend/include/services/InventoryService.hpp
//
// Module 2: equipment inventory. Everyone may view and search (the
// overloaded search() functions); only Permission::ManageEquipment (admins)
// may add, edit, retire or delete items.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "models/DateTime.hpp"
#include "models/Equipment.hpp"
#include "models/User.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "services/AuditTrail.hpp"

namespace crm::services {

// The fields an admin types into the "add / edit equipment" form.
struct EquipmentDraft {
    std::string assetTag;
    std::string name;
    std::string category;
    std::optional<long long> labId;
    int quantityTotal = 0;
    std::string conditionNote;
};

class InventoryService {
public:
    InventoryService(repositories::EquipmentRepository& equipment, repositories::LabRepository& labs,
                     repositories::BookingRepository& bookings, AuditTrail& audit);

    // ---- viewing (Permission::ViewEquipment). FUNCTION OVERLOADING:
    std::optional<models::Equipment> search(const models::User& actor, long long id) const;
    std::vector<models::Equipment> search(const models::User& actor, const std::string& text) const;
    std::vector<models::Equipment> search(const models::User& actor, const std::string& text,
                                          const std::string& category) const;
    std::vector<models::Equipment> listByLab(const models::User& actor, long long labId) const;
    models::Equipment get(const models::User& actor, long long id) const;

    // Units held by approved bookings right now -> used for "BOOKED" and
    // "N available now" (decision D5: Booked is calculated, not stored).
    std::map<long long, int> unitsInUseAt(const models::DateTime& moment) const;

    // ---- managing (Permission::ManageEquipment)
    models::Equipment add(const models::User& actor, const EquipmentDraft& draft);
    models::Equipment update(const models::User& actor, long long id, const EquipmentDraft& draft);
    models::Equipment changeStatus(const models::User& actor, long long id,
                                   models::EquipmentStatus status);
    void remove(const models::User& actor, long long id);  // only items without history

private:
    void requireLabExists(const std::optional<long long>& labId) const;

    repositories::EquipmentRepository& equipment_;
    repositories::LabRepository& labs_;
    repositories::BookingRepository& bookings_;
    AuditTrail& audit_;
};

}  // namespace crm::services
