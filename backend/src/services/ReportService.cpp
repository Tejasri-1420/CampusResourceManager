// backend/src/services/ReportService.cpp
#include "services/ReportService.hpp"

#include <algorithm>

#include "exceptions/AppException.hpp"
#include "util/Algorithms.hpp"

namespace crm::services {

using models::Booking;
using models::BookingStatus;
using models::DateTime;
using models::Permission;

ReportService::ReportService(repositories::LabRepository& labs, repositories::EquipmentRepository& equipment,
                             repositories::BookingRepository& bookings,
                             repositories::MaintenanceRepository& maintenance, repositories::UserRepository& users)
    : labs_(labs), equipment_(equipment), bookings_(bookings), maintenance_(maintenance), users_(users) {}

SystemSummary ReportService::summary(const models::User& actor, const DateTime& now) const {
    actor.require(Permission::ViewAnalytics);
    SystemSummary result;

    const auto labs = labs_.findAll();
    result.labsTotal = static_cast<int>(labs.size());
    result.labsActive = static_cast<int>(
        std::count_if(labs.begin(), labs.end(), [](const models::Lab& lab) { return lab.isActive(); }));

    const auto items = equipment_.findAll();
    const auto inUse = bookings_.equipmentUnitsInUseAt(now);
    result.equipmentItems = static_cast<int>(items.size());
    for (const auto& item : items) result.equipmentUnits += item.quantityTotal();
    // One function template, four different element and key types:
    result.equipmentByStatus = util::countBy(items, [&inUse](const models::Equipment& item) {
        const auto found = inUse.find(item.id());
        return item.effectiveStatus(found == inUse.end() ? 0 : found->second);
    });
    result.bookingsByStatus = util::countBy(bookings_.findAll(), [](const Booking& b) { return b.status(); });

    const auto tickets = maintenance_.findAll();
    result.maintenanceByStatus =
        util::countBy(tickets, [](const models::MaintenanceRequest& t) { return t.status(); });
    for (const auto& ticket : tickets) {
        if (ticket.isOpen()) ++result.openTicketsByPriority[ticket.priority()];
    }
    result.usersByRole = util::countBy(users_.findAll(), [](const auto& user) { return user->role(); });
    return result;
}

std::vector<LabUtilization> ReportService::labUtilization(const models::User& actor, const DateTime& from,
                                                          const DateTime& to) const {
    actor.require(Permission::ViewAnalytics);
    const models::TimeSlot window(from.startOfDay(), to.startOfDay() + 24 * 60);  // whole days
    const long long days = window.durationMinutes() / (24 * 60);
    if (days > 366) throw exceptions::ValidationException("The period can be at most one year");

    // Bookings that really used (or will use) a lab.
    std::vector<Booking> labBookings;
    for (Booking& booking : bookings_.findAll()) {
        const bool counts = booking.status() == BookingStatus::Approved || booking.status() == BookingStatus::Completed;
        if (counts && booking.resourceType() == models::ResourceType::Lab) labBookings.push_back(std::move(booking));
    }

    std::vector<LabUtilization> result;
    for (const models::Lab& lab : labs_.findActive()) {
        LabUtilization row{lab};
        const long long openMinutesPerDay =
            models::Lab::parseClockTime(lab.closeTime()) - models::Lab::parseClockTime(lab.openTime());
        row.availableMinutes = openMinutesPerDay * days;
        for (const Booking& booking : labBookings) {
            if (booking.resourceId() != lab.id()) continue;
            // Only the part of the booking that falls inside the window counts.
            if (const auto shared = models::intersect(booking.slot(), window)) {
                row.bookedMinutes += shared->durationMinutes();
            }
        }
        row.percent = row.availableMinutes > 0
                          ? 100.0 * static_cast<double>(row.bookedMinutes) / static_cast<double>(row.availableMinutes)
                          : 0.0;
        result.push_back(std::move(row));
    }
    std::sort(result.begin(), result.end(),
              [](const LabUtilization& a, const LabUtilization& b) { return a.percent > b.percent; });
    return result;
}

}  // namespace crm::services
