// backend/src/routes/MaintenanceRoutes.cpp
//
//   GET /api/maintenance?scope=queue|worklist|mine|all&equipmentId=
//   GET /api/maintenance/next            most urgent unassigned ticket (or null)
//   GET /api/maintenance/{id}
//   POST /api/maintenance                {equipmentId, priority, description}
//   PUT /api/maintenance/{id}/accept     {}                (technician takes it)
//   PUT /api/maintenance/{id}/assign     {technicianId}    (admin)
//   PUT /api/maintenance/{id}/start      {}
//   PUT /api/maintenance/{id}/resolve    {note, repaired}
//   PUT /api/maintenance/{id}/escalate   {}
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"
#include "util/StringUtils.hpp"

namespace crm::routes {

namespace {

crow::response singleTicket(int status, core::ApplicationContext& context,
                            const models::MaintenanceRequest& ticket) {
    crow::json::wvalue body;
    body["ticket"] = maintenanceJson(ticket, NameLookup::load(context));
    return jsonResponse(status, body);
}

}  // namespace

void registerMaintenanceRoutes(HttpApp& app, core::ApplicationContext& context) {
    CROW_ROUTE(app, "/api/maintenance").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            auto& service = context.maintenanceService;
            const auto names = NameLookup::load(context);
            const auto toJson = [&](const models::MaintenanceRequest& ticket) { return maintenanceJson(ticket, names); };
            const std::string scope = queryParam(request, "scope").value_or("mine");

            crow::json::wvalue body;
            if (scope == "queue") {
                body["tickets"] = jsonList(service.queue(*actor), toJson);
            } else if (scope == "worklist") {
                body["tickets"] = jsonList(service.worklist(*actor), toJson);  // a std::list
            } else if (scope == "mine") {
                body["tickets"] = jsonList(service.listMine(*actor), toJson);
            } else if (scope == "all") {
                std::optional<long long> equipmentId;
                if (const auto text = queryParam(request, "equipmentId")) {
                    equipmentId = util::parseInteger(*text, "equipmentId");
                }
                body["tickets"] = jsonList(service.history(*actor, equipmentId), toJson);
            } else {
                throw exceptions::ValidationException("scope must be queue, worklist, mine or all");
            }
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/maintenance/next").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const auto ticket = context.maintenanceService.nextOpen(*actor);
            crow::json::wvalue body;
            if (ticket) {
                body["ticket"] = maintenanceJson(*ticket, NameLookup::load(context));
            } else {
                body["ticket"] = nullptr;
            }
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            return singleTicket(200, context, context.maintenanceService.get(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/maintenance").methods(crow::HTTPMethod::POST)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            services::DamageReport report;
            report.equipmentId = body.requireInt("equipmentId", 1, 1'000'000'000);
            report.priority = models::parsePriority(body.requireString("priority", 10));
            report.description = body.requireString("description", models::MaintenanceRequest::kMaxDescriptionLength);
            return singleTicket(201, context, context.maintenanceService.report(*actor, report));
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>/accept").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleTicket(200, context, context.maintenanceService.accept(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>/assign").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            const long long technicianId = body.requireInt("technicianId", 1, 1'000'000'000);
            return singleTicket(200, context, context.maintenanceService.assign(*actor, id, technicianId));
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>/start").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleTicket(200, context, context.maintenanceService.start(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>/resolve").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleTicket(200, context,
                                context.maintenanceService.resolve(*actor, id, body.requireString("note", 1000),
                                                                   body.requireBool("repaired")));
        });
    });

    CROW_ROUTE(app, "/api/maintenance/<int>/escalate").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleTicket(200, context, context.maintenanceService.escalate(*actor, id));
        });
    });
}

}  // namespace crm::routes
