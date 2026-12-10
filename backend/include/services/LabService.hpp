// backend/include/services/LabService.hpp
//
// Module 3: laboratories. Everyone with ViewLabs sees active labs and their
// schedule; Permission::ManageLabs (admins) may add, edit, deactivate and
// delete labs, and also sees inactive ones.
#pragma once

#include <string>
#include <vector>

#include "models/Booking.hpp"
#include "models/Lab.hpp"
#include "models/User.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "services/AuditTrail.hpp"

namespace crm::services {

struct LabDraft {
    std::string code;
    std::string name;
    std::string building;
    int capacity = 0;
    std::string openTime = "08:00";
    std::string closeTime = "18:00";
    bool active = true;
};

class LabService {
public:
    static constexpr int kMaxScheduleDays = 31;

    LabService(repositories::LabRepository& labs, repositories::BookingRepository& bookings,
               AuditTrail& audit);

    std::vector<models::Lab> list(const models::User& actor, bool includeInactive = false) const;
    models::Lab get(const models::User& actor, long long id) const;

    // Pending, approved and completed bookings of one lab between `from` and `to`.
    std::vector<models::Booking> schedule(const models::User& actor, long long labId,
                                          const models::DateTime& from, const models::DateTime& to) const;

    models::Lab add(const models::User& actor, const LabDraft& draft);
    models::Lab update(const models::User& actor, long long id, const LabDraft& draft);
    void remove(const models::User& actor, long long id);

private:
    repositories::LabRepository& labs_;
    repositories::BookingRepository& bookings_;
    AuditTrail& audit_;
};

}  // namespace crm::services
