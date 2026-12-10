// backend/src/services/ReportService.cpp
#include "services/ReportService.hpp"

#include <algorithm>
#include <sstream>

#include "exceptions/AppException.hpp"
#include "util/Algorithms.hpp"
#include "util/StringUtils.hpp"

namespace crm::services {

using models::Booking;
using models::BookingStatus;
using models::DateTime;
using models::EquipmentStatus;
using models::MaintenanceRequest;
using models::MaintenanceStatus;
using models::Permission;
using models::ResourceType;

namespace {

constexpr long long kMinutesPerDay = 24 * 60;

bool usesResource(const Booking& booking) {
    return booking.status() == BookingStatus::Approved || booking.status() == BookingStatus::Completed;
}

bool isClosed(MaintenanceStatus status) {
    return status == MaintenanceStatus::Resolved || status == MaintenanceStatus::Unrepairable;
}

// "2026-11-20 10:00" -> "2026-11-20"
std::string dayOf(const DateTime& moment) { return moment.toString().substr(0, 10); }

}  // namespace

ReportKind parseReportKind(const std::string& text) {
    const std::string kind = util::toLower(util::trim(text));
    if (kind == "usage") return ReportKind::Usage;
    if (kind == "maintenance") return ReportKind::Maintenance;
    if (kind == "inventory") return ReportKind::Inventory;
    if (kind == "audit") return ReportKind::Audit;
    throw exceptions::ValidationException("Unknown report '" + text + "' (use usage, maintenance, inventory or audit)");
}

ReportService::ReportService(repositories::LabRepository& labs, repositories::EquipmentRepository& equipment,
                             repositories::BookingRepository& bookings,
                             repositories::MaintenanceRepository& maintenance, repositories::UserRepository& users,
                             repositories::AuditLogRepository& audit)
    : labs_(labs), equipment_(equipment), bookings_(bookings), maintenance_(maintenance), users_(users), audit_(audit) {}

models::TimeSlot ReportService::wholeDays(const DateTime& from, const DateTime& to) {
    if (to < from) throw exceptions::ValidationException("The end date must not be before the start date");
    const models::TimeSlot window(from.startOfDay(), to.startOfDay() + kMinutesPerDay);
    if (window.durationMinutes() / kMinutesPerDay > 366) {
        throw exceptions::ValidationException("The period can be at most 366 days");
    }
    return window;
}

// ================================================================= summary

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
    result.maintenanceByStatus = util::countBy(tickets, [](const MaintenanceRequest& t) { return t.status(); });
    for (const auto& ticket : tickets) {
        if (ticket.isOpen()) ++result.openTicketsByPriority[ticket.priority()];
    }
    result.usersByRole = util::countBy(users_.findAll(), [](const auto& user) { return user->role(); });
    return result;
}

// ========================================================= lab utilization

std::vector<LabUtilization> ReportService::labUtilization(const models::User& actor, const DateTime& from,
                                                          const DateTime& to) const {
    actor.require(Permission::ViewAnalytics);
    const models::TimeSlot window = wholeDays(from, to);
    const long long days = window.durationMinutes() / kMinutesPerDay;

    std::vector<Booking> labBookings;
    for (Booking& booking : bookings_.findAll()) {
        if (usesResource(booking) && booking.resourceType() == ResourceType::Lab) labBookings.push_back(std::move(booking));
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

// =================================================================== usage

UsageReport ReportService::usage(const models::User& actor, const DateTime& from, const DateTime& to) const {
    actor.require(Permission::ViewAnalytics);
    const models::TimeSlot window = wholeDays(from, to);
    UsageReport report;
    report.labs = labUtilization(actor, from, to);

    // Every day of the period starts at 0, so charts have no gaps.
    for (DateTime day = window.start(); day < window.end(); day += kMinutesPerDay) report.bookingsPerDay[dayOf(day)] = 0;

    std::map<long long, EquipmentUsage> byItem;  // equipment id -> usage
    for (const models::Equipment& item : equipment_.findAll()) byItem.emplace(item.id(), EquipmentUsage{item});

    for (const Booking& booking : bookings_.findAll()) {
        if (window.contains(booking.slot().start())) {
            ++report.bookingsByStatus[booking.status()];
            if (booking.status() != BookingStatus::Rejected && booking.status() != BookingStatus::Cancelled) {
                ++report.bookingsPerDay[dayOf(booking.slot().start())];
            }
        }
        if (booking.resourceType() != ResourceType::Equipment || !usesResource(booking)) continue;
        const auto shared = models::intersect(booking.slot(), window);
        const auto found = byItem.find(booking.resourceId());
        if (!shared || found == byItem.end()) continue;
        ++found->second.bookings;
        found->second.unitHours += booking.quantity() * static_cast<double>(shared->durationMinutes()) / 60.0;
    }
    for (auto& [id, row] : byItem) report.equipment.push_back(std::move(row));
    std::sort(report.equipment.begin(), report.equipment.end(), [](const EquipmentUsage& a, const EquipmentUsage& b) {
        return a.unitHours != b.unitHours ? a.unitHours > b.unitHours : a.item.name() < b.item.name();
    });
    return report;
}

// ============================================================= maintenance

MaintenanceReport ReportService::maintenance(const models::User& actor, const DateTime& from,
                                             const DateTime& to) const {
    actor.require(Permission::ViewAnalytics);
    const models::TimeSlot window = wholeDays(from, to);
    MaintenanceReport report;

    std::map<long long, TechnicianStats> technicians;
    for (const auto& user : users_.findByRole(models::Role::Technician)) {
        technicians.emplace(user->id(), TechnicianStats{user->id(), user->fullName()});
    }
    std::map<long long, int> ticketsPerItem;
    std::map<models::Priority, std::pair<double, int>> hoursByPriority;  // total hours, count
    double totalHours = 0.0;
    int timedTickets = 0;

    for (const MaintenanceRequest& ticket : maintenance_.findAll()) {
        // Technician workload: open now, and closed inside the period.
        if (ticket.technicianId()) {
            const auto tech = technicians.find(*ticket.technicianId());
            if (tech != technicians.end()) {
                if (ticket.isOpen()) ++tech->second.openNow;
                if (isClosed(ticket.status()) && ticket.resolvedAt() && window.contains(*ticket.resolvedAt())) {
                    ++tech->second.closedInPeriod;
                }
            }
        }
        if (!window.contains(ticket.reportedAt())) continue;
        ++report.reported;
        ++report.byPriority[ticket.priority()];
        ++report.byStatus[ticket.status()];
        ++ticketsPerItem[ticket.equipmentId()];
        if (isClosed(ticket.status()) && ticket.resolvedAt()) {
            ++report.closed;
            const double hours = static_cast<double>(*ticket.resolvedAt() - ticket.reportedAt()) / 60.0;
            totalHours += hours;
            ++timedTickets;
            auto& [sum, count] = hoursByPriority[ticket.priority()];
            sum += hours;
            ++count;
        }
    }
    report.averageResolutionHours = timedTickets > 0 ? totalHours / timedTickets : 0.0;
    for (const auto& [priority, totals] : hoursByPriority) {
        report.averageHoursByPriority[priority] = totals.first / totals.second;
    }
    for (auto& [id, stats] : technicians) report.technicians.push_back(std::move(stats));

    const auto names = equipment_.findAllById();
    for (const auto& [equipmentId, count] : ticketsPerItem) {
        const auto found = names.find(equipmentId);
        report.mostReportedEquipment.emplace_back(found == names.end() ? "#" + std::to_string(equipmentId)
                                                                       : found->second.name(), count);
    }
    std::sort(report.mostReportedEquipment.begin(), report.mostReportedEquipment.end(),
              [](const auto& a, const auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    if (report.mostReportedEquipment.size() > 5) report.mostReportedEquipment.resize(5);
    return report;
}

// =============================================================== inventory

InventoryReport ReportService::inventory(const models::User& actor, const DateTime& now) const {
    actor.require(Permission::ViewAnalytics);
    InventoryReport report;
    const auto labs = labs_.findAllById();
    const auto inUse = bookings_.equipmentUnitsInUseAt(now);
    const auto openTickets = util::countBy(maintenance_.findOpen(),
                                           [](const MaintenanceRequest& t) { return t.equipmentId(); });
    std::map<std::string, CategoryTotals> categories;

    for (const models::Equipment& item : equipment_.findAll()) {
        InventoryRow row{item, "", 0, 0, item.status()};
        if (item.labId()) {
            const auto lab = labs.find(*item.labId());
            if (lab != labs.end()) row.labCode = lab->second.code();
        }
        row.unitsInUse = util::countOf(inUse, item.id());
        row.openTickets = util::countOf(openTickets, item.id());
        row.effectiveStatus = item.effectiveStatus(row.unitsInUse);

        CategoryTotals& totals = categories[item.category()];
        totals.category = item.category();
        ++totals.items;
        totals.units += item.quantityTotal();
        totals.availableNow += item.availableUnits(row.unitsInUse);
        if (!item.isBookable()) ++totals.outOfService;
        report.rows.push_back(std::move(row));
    }
    std::sort(report.rows.begin(), report.rows.end(), [](const InventoryRow& a, const InventoryRow& b) {
        return a.item.category() != b.item.category() ? a.item.category() < b.item.category() : a.item < b.item;
    });
    for (auto& [name, totals] : categories) report.categories.push_back(std::move(totals));
    return report;
}

// ================================================================= exports

ReportTable ReportService::usageTable(const models::User& actor, const DateTime& from, const DateTime& to) const {
    const UsageReport report = usage(actor, from, to);
    ReportTable table;
    table.title = "Usage report " + dayOf(from) + " to " + dayOf(to);
    table.headers = {"Type", "Code / asset tag", "Name", "Bookings", "Booked hours", "Unit-hours", "Utilization %"};
    table.numeric = {false, false, false, true, true, true, true};
    for (const LabUtilization& lab : report.labs) {
        table.rows.push_back({"Lab", lab.lab.code(), lab.lab.name(), "",
                              formatNumber(static_cast<double>(lab.bookedMinutes) / 60.0), "",
                              formatNumber(lab.percent)});
    }
    for (const EquipmentUsage& item : report.equipment) {
        table.rows.push_back({"Equipment", item.item.assetTag(), item.item.name(), std::to_string(item.bookings), "",
                              formatNumber(item.unitHours), ""});
    }
    return table;
}

ReportTable ReportService::maintenanceTable(const models::User& actor, const DateTime& from,
                                            const DateTime& to) const {
    maintenance(actor, from, to);  // permission + date validation
    const models::TimeSlot window = wholeDays(from, to);
    const auto names = equipment_.findAllById();
    const auto people = users_.findAllById();
    const auto nameOf = [&people](std::optional<long long> id) -> std::string {
        if (!id) return "";
        const auto found = people.find(*id);
        return found == people.end() ? "" : found->second->fullName();
    };

    ReportTable table;
    table.title = "Maintenance report " + dayOf(from) + " to " + dayOf(to);
    table.headers = {"Ticket", "Equipment", "Priority", "Status", "Reported", "Reported by", "Technician",
                     "Closed", "Hours to close", "Problem", "Resolution"};
    table.numeric = {true, false, false, false, false, false, false, false, true, false, false};
    for (const MaintenanceRequest& t : maintenance_.findAll()) {
        if (!window.contains(t.reportedAt())) continue;
        const auto item = names.find(t.equipmentId());
        const bool closed = isClosed(t.status()) && t.resolvedAt();
        table.rows.push_back({std::to_string(t.id()), item == names.end() ? "" : item->second.name(),
                              models::toString(t.priority()), models::toString(t.status()), t.reportedAt().toString(),
                              nameOf(t.reportedBy()), nameOf(t.technicianId()),
                              closed ? t.resolvedAt()->toString() : "",
                              closed ? formatNumber(static_cast<double>(*t.resolvedAt() - t.reportedAt()) / 60.0) : "",
                              t.description(), t.resolutionNote()});
    }
    return table;
}

ReportTable ReportService::inventoryTable(const models::User& actor, const DateTime& now) const {
    const InventoryReport report = inventory(actor, now);
    ReportTable table;
    table.title = "Inventory report";
    table.headers = {"Asset tag", "Name", "Category", "Lab", "Units", "In use now", "Free now", "Status",
                     "Open tickets", "Condition"};
    table.numeric = {false, false, false, false, true, true, true, false, true, false};
    for (const InventoryRow& row : report.rows) {
        table.rows.push_back({row.item.assetTag(), row.item.name(), row.item.category(),
                              row.labCode.empty() ? "Store room" : row.labCode,
                              std::to_string(row.item.quantityTotal()), std::to_string(row.unitsInUse),
                              std::to_string(row.item.availableUnits(row.unitsInUse)),
                              models::toString(row.effectiveStatus), std::to_string(row.openTickets),
                              row.item.conditionNote()});
    }
    return table;
}

ReportTable ReportService::auditTable(const models::User& actor, const DateTime& from, const DateTime& to) const {
    actor.require(Permission::ViewAuditLog);
    const models::TimeSlot window = wholeDays(from, to);
    const auto people = users_.findAllById();
    ReportTable table;
    table.title = "Audit log " + dayOf(from) + " to " + dayOf(to);
    table.headers = {"Time", "User", "Action", "Record", "Details"};
    table.numeric = {false, false, false, false, false};
    for (const models::AuditLog& entry : audit_.findRecent(100000)) {  // newest first
        if (!window.contains(entry.createdAt())) continue;
        std::string user = "System";
        if (entry.userId()) {
            const auto found = people.find(*entry.userId());
            user = found == people.end() ? "#" + std::to_string(*entry.userId()) : found->second->fullName();
        }
        std::string record = entry.entityType();
        if (entry.entityId()) record += " #" + std::to_string(*entry.entityId());
        table.rows.push_back({entry.createdAt().toString(), user, entry.action(), record, entry.details()});
    }
    return table;
}

ExportedReport ReportService::exportReport(const models::User& actor, ReportKind kind, const std::string& format,
                                           const DateTime& from, const DateTime& to, const DateTime& now) const {
    actor.require(Permission::ExportReports);
    const std::unique_ptr<ReportWriter> writer = ReportWriter::forFormat(format);  // csv -> Csv..., txt -> Text...

    ReportTable table;
    std::string name;
    switch (kind) {
        case ReportKind::Usage: table = usageTable(actor, from, to); name = "usage"; break;
        case ReportKind::Maintenance: table = maintenanceTable(actor, from, to); name = "maintenance"; break;
        case ReportKind::Inventory: table = inventoryTable(actor, now); name = "inventory"; break;
        case ReportKind::Audit: table = auditTable(actor, from, to); name = "audit-log"; break;
    }
    table.subtitle = "Generated " + now.toString() + " by " + actor.fullName() + " - LabOps";

    std::ostringstream content;
    writer->write(table, content);  // VIRTUAL call: CSV or text, decided at runtime

    // "2026-12-10 18:05" -> "20261210-1805"
    std::string stamp = now.toString();
    stamp.erase(std::remove_if(stamp.begin(), stamp.end(), [](char c) { return c == '-' || c == ':'; }), stamp.end());
    std::replace(stamp.begin(), stamp.end(), ' ', '-');
    return ExportedReport{name + "-" + stamp + "." + writer->extension(), writer->contentType(), content.str()};
}

}  // namespace crm::services
