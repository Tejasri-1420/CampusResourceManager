// backend/src/routes/ReportRoutes.cpp
//
//   GET /api/reports/summary                  counts for the admin dashboard   (VIEW_ANALYTICS)
//   GET /api/reports/lab-utilization?days=30  booked % of opening hours        (VIEW_ANALYTICS)
//   GET /api/audit?limit=20                   recent audit entries, newest first (VIEW_AUDIT_LOG)
//   GET /api/reports/usage?from=&to=          labs, equipment, bookings per day (VIEW_ANALYTICS)
//   GET /api/reports/maintenance?from=&to=    tickets, resolution times, technicians (VIEW_ANALYTICS)
//   GET /api/reports/inventory                every item with live status     (VIEW_ANALYTICS)
//   GET /api/reports/{usage|maintenance|inventory|audit}/export?format=csv|txt&from=&to=
//                                             file download + archived copy   (EXPORT_REPORTS)
// Dates are YYYY-MM-DD; the default period is the last 30 days including today.
#include <filesystem>

#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"
#include "services/ReportArchive.hpp"
#include "util/StringUtils.hpp"

namespace crm::routes {

namespace {

// std::map<Enum, int> -> {"PENDING": 3, ...}. A FUNCTION TEMPLATE: works for
// every enum that has a toString() overload (resolved at compile time).
template <typename Enum>
crow::json::wvalue countsJson(const std::map<Enum, int>& counts) {
    crow::json::wvalue json = crow::json::wvalue::object();
    for (const auto& [key, count] : counts) json[models::toString(key)] = count;
    return json;
}

template <typename Enum>
crow::json::wvalue numbersJson(const std::map<Enum, double>& values) {
    crow::json::wvalue json = crow::json::wvalue::object();
    for (const auto& [key, value] : values) json[models::toString(key)] = value;
    return json;
}

struct Period {
    models::DateTime from;
    models::DateTime to;
};

// ?from=YYYY-MM-DD&to=YYYY-MM-DD (both optional). Defaults: to = today,
// from = 29 days before `to` (30 days in all).
Period readPeriod(const crow::request& request) {
    const auto day = [](const std::string& text) { return models::DateTime::parse(text + " 00:00"); };
    Period period;
    period.to = queryParam(request, "to") ? day(*queryParam(request, "to")) : models::DateTime::now().startOfDay();
    period.from = queryParam(request, "from") ? day(*queryParam(request, "from")) : period.to + (-29LL * 24 * 60);
    return period;
}

crow::json::wvalue labUtilizationJson(const services::LabUtilization& row) {
    crow::json::wvalue json;
    json["labId"] = static_cast<std::int64_t>(row.lab.id());
    json["code"] = row.lab.code();
    json["name"] = row.lab.name();
    json["bookedMinutes"] = static_cast<std::int64_t>(row.bookedMinutes);
    json["availableMinutes"] = static_cast<std::int64_t>(row.availableMinutes);
    json["percent"] = row.percent;
    return json;
}

}  // namespace

void registerReportRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings) {
    CROW_ROUTE(app, "/api/reports/summary").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const services::SystemSummary summary = context.reportService.summary(*actor);
            crow::json::wvalue body;
            body["labs"]["total"] = summary.labsTotal;
            body["labs"]["active"] = summary.labsActive;
            body["equipment"]["items"] = summary.equipmentItems;
            body["equipment"]["units"] = summary.equipmentUnits;
            body["equipment"]["byStatus"] = countsJson(summary.equipmentByStatus);
            body["bookings"]["byStatus"] = countsJson(summary.bookingsByStatus);
            body["maintenance"]["byStatus"] = countsJson(summary.maintenanceByStatus);
            body["maintenance"]["openByPriority"] = countsJson(summary.openTicketsByPriority);
            body["users"]["byRole"] = countsJson(summary.usersByRole);
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/reports/lab-utilization").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const long long days = util::parseInteger(queryParam(request, "days").value_or("30"), "days");
            if (days < 1 || days > 366) throw exceptions::ValidationException("days must be between 1 and 366");
            const models::DateTime today = models::DateTime::now().startOfDay();
            const models::DateTime from = today + (-(days - 1) * 24 * 60);
            const auto rows = context.reportService.labUtilization(*actor, from, today);

            crow::json::wvalue body;
            body["from"] = from.toString();
            body["days"] = static_cast<std::int64_t>(days);
            body["labs"] = jsonList(rows, labUtilizationJson);
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/reports/usage").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const Period period = readPeriod(request);
            const services::UsageReport report = context.reportService.usage(*actor, period.from, period.to);
            const auto names = NameLookup::load(context);

            crow::json::wvalue body;
            body["from"] = period.from.toString().substr(0, 10);
            body["to"] = period.to.toString().substr(0, 10);
            body["labs"] = jsonList(report.labs, labUtilizationJson);
            body["equipment"] = jsonList(report.equipment, [&names](const services::EquipmentUsage& row) {
                crow::json::wvalue json;
                json["id"] = static_cast<std::int64_t>(row.item.id());
                json["assetTag"] = row.item.assetTag();
                json["name"] = row.item.name();
                json["category"] = row.item.category();
                json["labName"] = NameLookup::find(names.labs, row.item.labId());
                json["bookings"] = row.bookings;
                json["unitHours"] = row.unitHours;
                return json;
            });
            body["bookingsByStatus"] = countsJson(report.bookingsByStatus);
            std::vector<crow::json::wvalue> days;
            for (const auto& [day, count] : report.bookingsPerDay) {
                crow::json::wvalue json;
                json["date"] = day;
                json["count"] = count;
                days.push_back(std::move(json));
            }
            body["bookingsPerDay"] = std::move(days);
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/reports/maintenance").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const Period period = readPeriod(request);
            const services::MaintenanceReport report = context.reportService.maintenance(*actor, period.from, period.to);

            crow::json::wvalue body;
            body["from"] = period.from.toString().substr(0, 10);
            body["to"] = period.to.toString().substr(0, 10);
            body["reported"] = report.reported;
            body["closed"] = report.closed;
            body["averageResolutionHours"] = report.averageResolutionHours;
            body["byPriority"] = countsJson(report.byPriority);
            body["byStatus"] = countsJson(report.byStatus);
            body["averageHoursByPriority"] = numbersJson(report.averageHoursByPriority);
            body["technicians"] = jsonList(report.technicians, [](const services::TechnicianStats& tech) {
                crow::json::wvalue json;
                json["id"] = static_cast<std::int64_t>(tech.id);
                json["name"] = tech.name;
                json["closedInPeriod"] = tech.closedInPeriod;
                json["openNow"] = tech.openNow;
                return json;
            });
            body["mostReportedEquipment"] = jsonList(report.mostReportedEquipment, [](const auto& entry) {
                crow::json::wvalue json;
                json["name"] = entry.first;
                json["tickets"] = entry.second;
                return json;
            });
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/reports/inventory").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const services::InventoryReport report = context.reportService.inventory(*actor);
            crow::json::wvalue body;
            body["items"] = jsonList(report.rows, [](const services::InventoryRow& row) {
                crow::json::wvalue json;
                json["id"] = static_cast<std::int64_t>(row.item.id());
                json["assetTag"] = row.item.assetTag();
                json["name"] = row.item.name();
                json["category"] = row.item.category();
                json["labCode"] = row.labCode;
                json["quantityTotal"] = row.item.quantityTotal();
                json["unitsInUse"] = row.unitsInUse;
                json["availableNow"] = row.item.availableUnits(row.unitsInUse);
                json["effectiveStatus"] = models::toString(row.effectiveStatus);
                json["openTickets"] = row.openTickets;
                return json;
            });
            body["categories"] = jsonList(report.categories, [](const services::CategoryTotals& totals) {
                crow::json::wvalue json;
                json["category"] = totals.category;
                json["items"] = totals.items;
                json["units"] = totals.units;
                json["availableNow"] = totals.availableNow;
                json["outOfService"] = totals.outOfService;
                return json;
            });
            return jsonResponse(200, body);
        });
    });

    // File download. The response is the file itself (not JSON); a copy is
    // also saved on the server with std::ofstream (ReportArchive) and the
    // export is written to the audit log.
    const std::string reportsDir = settings.reportsDir;
    CROW_ROUTE(app, "/api/reports/<string>/export").methods(crow::HTTPMethod::GET)
    ([&context, reportsDir](const crow::request& request, const std::string& kindText) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const Period period = readPeriod(request);
            const services::ExportedReport report = context.reportService.exportReport(
                *actor, services::parseReportKind(kindText), queryParam(request, "format").value_or("csv"),
                period.from, period.to);
            services::ReportArchive(reportsDir).save(report);
            context.auditTrail.record(*actor, "REPORT_EXPORTED", report.fileName);

            crow::response response(200);
            response.set_header("Content-Type", report.contentType);
            response.set_header("Content-Disposition", "attachment; filename=\"" + report.fileName + "\"");
            response.body = report.content;
            return response;
        });
    });

    CROW_ROUTE(app, "/api/audit").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const long long limit = util::parseInteger(queryParam(request, "limit").value_or("20"), "limit");
            const auto entries = context.auditTrail.recent(*actor, static_cast<int>(std::min(limit, 1000LL)));
            const auto names = NameLookup::load(context);
            crow::json::wvalue body;
            body["entries"] = jsonList(entries, [&names](const models::AuditLog& entry) {
                crow::json::wvalue json;
                json["id"] = static_cast<std::int64_t>(entry.id());
                json["userName"] = entry.userId() ? NameLookup::find(names.users, entry.userId()) : "System";
                json["action"] = entry.action();
                json["entityType"] = entry.entityType();
                if (entry.entityId()) {
                    json["entityId"] = static_cast<std::int64_t>(*entry.entityId());
                } else {
                    json["entityId"] = nullptr;
                }
                json["details"] = entry.details();
                json["createdAt"] = entry.createdAt().toString();
                return json;
            });
            return jsonResponse(200, body);
        });
    });
}

}  // namespace crm::routes
