// backend/include/services/BookingService.hpp
//
// Module 4: bookings and approvals. The rules:
//
//   Who may book     students: equipment only (CreateEquipmentBooking)
//                    faculty/admin: equipment and labs (ReserveLab)
//   Approval         student requests start PENDING and need someone with
//                    ApproveBookings (faculty/admin); staff bookings are
//                    approved automatically. Nobody approves their own.
//   Availability     damaged/retired/in-repair equipment can't be booked
//                    (Equipment::operator!); labs must be active and the
//                    booking must fit inside one day's opening hours.
//   Timing           must start in the future, at most 90 days ahead,
//                    equipment at most 3 days long.
//   Limits           each role has maxActiveBookings() (virtual function).
//   Conflicts        checked with ensureNoConflict() INSIDE a Transaction,
//                    together with the insert, so two requests arriving at
//                    the same moment can never both take the last unit.
//                    Re-checked when a request is approved.
//
// Every time-dependent method takes `now` (default: the real clock), so the
// tests can use fixed dates.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "database/Database.hpp"
#include "models/Booking.hpp"
#include "models/User.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "services/AuditTrail.hpp"
#include "services/NotificationService.hpp"

namespace crm::services {

struct BookingRequest {
    models::ResourceType resourceType = models::ResourceType::Equipment;
    long long resourceId = 0;
    int quantity = 1;
    models::TimeSlot slot;
    std::string purpose;
};

class BookingService {
public:
    static constexpr int kMaxDaysAhead = 90;
    static constexpr long long kMaxEquipmentMinutes = 3 * 24 * 60;

    BookingService(database::Database& db, repositories::BookingRepository& bookings,
                   repositories::EquipmentRepository& equipment, repositories::LabRepository& labs,
                   NotificationService& notifications, AuditTrail& audit);

    models::Booking create(const models::User& actor, const BookingRequest& request,
                           const models::DateTime& now = models::DateTime::now());
    models::Booking approve(const models::User& actor, long long bookingId, const std::string& note = "",
                            const models::DateTime& now = models::DateTime::now());
    models::Booking reject(const models::User& actor, long long bookingId, const std::string& reason);
    models::Booking cancel(const models::User& actor, long long bookingId,
                           const models::DateTime& now = models::DateTime::now());

    models::Booking get(const models::User& actor, long long bookingId) const;
    std::vector<models::Booking> listMine(const models::User& actor,
                                          const models::DateTime& now = models::DateTime::now());
    std::vector<models::Booking> listPendingApprovals(const models::User& actor,
                                                      const models::DateTime& now = models::DateTime::now());
    std::vector<models::Booking> listAll(const models::User& actor,
                                         std::optional<models::BookingStatus> status = std::nullopt,
                                         const models::DateTime& now = models::DateTime::now());

    // Marks APPROVED bookings that have ended as COMPLETED. Runs before every
    // list, so the status users see is always up to date.
    int completeFinished(const models::DateTime& now);
    // Cancels PENDING requests whose start time passed before anyone approved
    // them, and tells the requester. Also runs before every list.
    int expireStaleRequests(const models::DateTime& now);

    std::string describeResource(const models::Booking& booking) const;  // "CSL-102 Networks Lab"

private:
    int bookableUnits(const models::Booking& booking) const;  // throws if not bookable now

    database::Database& db_;
    repositories::BookingRepository& bookings_;
    repositories::EquipmentRepository& equipment_;
    repositories::LabRepository& labs_;
    NotificationService& notifications_;
    AuditTrail& audit_;
};

}  // namespace crm::services
