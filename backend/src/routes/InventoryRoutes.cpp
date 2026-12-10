// backend/src/routes/InventoryRoutes.cpp
//
// Equipment                                   Labs
//   GET    /api/equipment?q=&category=&labId=   GET    /api/labs?includeInactive=1
//   GET    /api/equipment/{id}                  GET    /api/labs/{id}
//   POST   /api/equipment          (admin)      GET    /api/labs/{id}/schedule?from=YYYY-MM-DD&days=7
//   PUT    /api/equipment/{id}     (admin)      POST   /api/labs              (admin)
//   PUT    /api/equipment/{id}/status (admin)   PUT    /api/labs/{id}         (admin)
//   DELETE /api/equipment/{id}     (admin)      DELETE /api/labs/{id}         (admin)
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"
#include "util/StringUtils.hpp"

namespace crm::routes {

namespace {

services::EquipmentDraft readEquipmentDraft(const JsonBody& body) {
    services::EquipmentDraft draft;
    draft.assetTag = body.requireString("assetTag", 30);
    draft.name = body.requireString("name", 100);
    draft.category = body.requireString("category", 50);
    draft.labId = body.optionalInt("labId", 1, 1'000'000'000);
    draft.quantityTotal = static_cast<int>(body.requireInt("quantityTotal", 0, models::Equipment::kMaxQuantity));
    draft.conditionNote = body.optionalString("conditionNote", 500);
    return draft;
}

services::LabDraft readLabDraft(const JsonBody& body) {
    services::LabDraft draft;
    draft.code = body.requireString("code", 20);
    draft.name = body.requireString("name", 100);
    draft.building = body.optionalString("building", 100);
    draft.capacity = static_cast<int>(body.requireInt("capacity", 1, models::Lab::kMaxCapacity));
    if (body.has("openTime")) draft.openTime = body.requireString("openTime", 5);
    if (body.has("closeTime")) draft.closeTime = body.requireString("closeTime", 5);
    if (body.has("active")) draft.active = body.requireBool("active");
    return draft;
}

// One equipment item as JSON, including "units in use right now".
crow::json::wvalue itemJson(const models::Equipment& item, const std::map<long long, int>& inUse,
                            const NameLookup& names) {
    const auto found = inUse.find(item.id());
    return equipmentJson(item, found == inUse.end() ? 0 : found->second, names);
}

crow::response singleItem(int status, core::ApplicationContext& context, const models::Equipment& item) {
    crow::json::wvalue body;
    body["equipment"] = itemJson(item, context.inventoryService.unitsInUseAt(models::DateTime::now()),
                                 NameLookup::load(context));
    return jsonResponse(status, body);
}

crow::response singleLab(int status, const models::Lab& lab) {
    crow::json::wvalue body;
    body["lab"] = labJson(lab);
    return jsonResponse(status, body);
}

}  // namespace

void registerInventoryRoutes(HttpApp& app, core::ApplicationContext& context) {
    // =============================================================== equipment

    CROW_ROUTE(app, "/api/equipment").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            auto& inventory = context.inventoryService;
            const std::string text = queryParam(request, "q").value_or("");
            std::vector<models::Equipment> items;
            if (const auto labId = queryParam(request, "labId")) {
                items = inventory.listByLab(*actor, util::parseInteger(*labId, "labId"));
            } else if (const auto category = queryParam(request, "category")) {
                items = inventory.search(*actor, text, *category);  // overload 3
            } else {
                items = inventory.search(*actor, text);  // overload 2 ("" = everything)
            }
            const auto inUse = inventory.unitsInUseAt(models::DateTime::now());
            const auto names = NameLookup::load(context);
            crow::json::wvalue body;
            body["equipment"] = jsonList(items, [&](const models::Equipment& item) {
                return itemJson(item, inUse, names);
            });
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/equipment/<int>").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            return singleItem(200, context, context.inventoryService.get(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/equipment").methods(crow::HTTPMethod::POST)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleItem(201, context, context.inventoryService.add(*actor, readEquipmentDraft(body)));
        });
    });

    CROW_ROUTE(app, "/api/equipment/<int>").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleItem(200, context, context.inventoryService.update(*actor, id, readEquipmentDraft(body)));
        });
    });

    CROW_ROUTE(app, "/api/equipment/<int>/status").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            const auto status = models::parseEquipmentStatus(body.requireString("status", 30));
            return singleItem(200, context, context.inventoryService.changeStatus(*actor, id, status));
        });
    });

    CROW_ROUTE(app, "/api/equipment/<int>").methods(crow::HTTPMethod::Delete)  // not DELETE: <windows.h> defines a DELETE macro
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            context.inventoryService.remove(*actor, id);
            return messageResponse(200, "Equipment deleted");
        });
    });

    // ==================================================================== labs

    CROW_ROUTE(app, "/api/labs").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            crow::json::wvalue body;
            body["labs"] = jsonList(context.labService.list(*actor, queryFlag(request, "includeInactive")),
                                    [](const models::Lab& lab) { return labJson(lab); });
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/labs/<int>").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            return singleLab(200, context.labService.get(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/labs/<int>/schedule").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const models::DateTime from =
                queryParam(request, "from")
                    ? models::DateTime::parse(*queryParam(request, "from") + " 00:00")
                    : models::DateTime::now().startOfDay();
            const long long days = util::parseInteger(queryParam(request, "days").value_or("7"), "days");
            if (days < 1) throw exceptions::ValidationException("days must be at least 1");
            const auto bookings = context.labService.schedule(*actor, id, from, from + days * 24 * 60);
            const auto names = NameLookup::load(context);
            crow::json::wvalue body;
            body["from"] = from.toString();
            body["bookings"] = jsonList(bookings, [&](const models::Booking& booking) {
                return bookingJson(booking, names);
            });
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/labs").methods(crow::HTTPMethod::POST)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleLab(201, context.labService.add(*actor, readLabDraft(body)));
        });
    });

    CROW_ROUTE(app, "/api/labs/<int>").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleLab(200, context.labService.update(*actor, id, readLabDraft(body)));
        });
    });

    CROW_ROUTE(app, "/api/labs/<int>").methods(crow::HTTPMethod::Delete)  // not DELETE: <windows.h> defines a DELETE macro
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            context.labService.remove(*actor, id);
            return messageResponse(200, "Lab deleted");
        });
    });
}

}  // namespace crm::routes
