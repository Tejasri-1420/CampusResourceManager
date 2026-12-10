// backend/src/routes/ReportRoutes.cpp
//
//   GET /api/reports/summary                  counts for the admin dashboard   (VIEW_ANALYTICS)
//   GET /api/reports/lab-utilization?days=30  booked % of opening hours        (VIEW_ANALYTICS)
//   GET /api/audit?limit=20                   recent audit entries, newest first (VIEW_AUDIT_LOG)
// Phase 6 adds the usage / maintenance / inventory reports and CSV export.
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"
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

}  // namespace

void registerReportRoutes(HttpApp& app, core::ApplicationContext& context) {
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
            body["labs"] = jsonList(rows, [](const services::LabUtilization& row) {
                crow::json::wvalue json;
                json["labId"] = static_cast<std::int64_t>(row.lab.id());
                json["code"] = row.lab.code();
                json["name"] = row.lab.name();
                json["bookedMinutes"] = static_cast<std::int64_t>(row.bookedMinutes);
                json["availableMinutes"] = static_cast<std::int64_t>(row.availableMinutes);
                json["percent"] = row.percent;
                return json;
            });
            return jsonResponse(200, body);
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
