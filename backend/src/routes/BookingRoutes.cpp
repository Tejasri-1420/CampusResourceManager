// backend/src/routes/BookingRoutes.cpp
//
//   GET /api/bookings?scope=mine|pending|all&status=PENDING
//   GET /api/bookings/{id}
//   POST /api/bookings              {resourceType, resourceId, quantity, start, end, purpose}
//   PUT /api/bookings/{id}/approve  {note}
//   PUT /api/bookings/{id}/reject   {reason}
//   PUT /api/bookings/{id}/cancel   {}
//
// "start"/"end" accept "YYYY-MM-DD HH:MM" or the "YYYY-MM-DDTHH:MM" that an
// HTML <input type="datetime-local"> produces.
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"

namespace crm::routes {

namespace {

crow::response singleBooking(int status, core::ApplicationContext& context, const models::Booking& booking) {
    crow::json::wvalue body;
    body["booking"] = bookingJson(booking, NameLookup::load(context));
    return jsonResponse(status, body);
}

}  // namespace

void registerBookingRoutes(HttpApp& app, core::ApplicationContext& context) {
    CROW_ROUTE(app, "/api/bookings").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            auto& service = context.bookingService;
            const std::string scope = queryParam(request, "scope").value_or("mine");
            std::vector<models::Booking> bookings;
            if (scope == "mine") {
                bookings = service.listMine(*actor);
            } else if (scope == "pending") {
                bookings = service.listPendingApprovals(*actor);
            } else if (scope == "all") {
                std::optional<models::BookingStatus> status;
                if (const auto text = queryParam(request, "status")) status = models::parseBookingStatus(*text);
                bookings = service.listAll(*actor, status);
            } else {
                throw exceptions::ValidationException("scope must be mine, pending or all");
            }
            const auto names = NameLookup::load(context);
            crow::json::wvalue body;
            body["bookings"] = jsonList(bookings, [&](const models::Booking& booking) {
                return bookingJson(booking, names);
            });
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/bookings/<int>").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            return singleBooking(200, context, context.bookingService.get(*actor, id));
        });
    });

    CROW_ROUTE(app, "/api/bookings").methods(crow::HTTPMethod::POST)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            services::BookingRequest booking{
                models::parseResourceType(body.requireString("resourceType", 20)),
                body.requireInt("resourceId", 1, 1'000'000'000),
                static_cast<int>(body.optionalInt("quantity", 1, models::Equipment::kMaxQuantity).value_or(1)),
                models::TimeSlot::parse(body.requireString("start", 19), body.requireString("end", 19)),
                body.optionalString("purpose", models::Booking::kMaxPurposeLength)};
            return singleBooking(201, context, context.bookingService.create(*actor, booking));
        });
    });

    CROW_ROUTE(app, "/api/bookings/<int>/approve").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleBooking(200, context,
                                 context.bookingService.approve(*actor, id, body.optionalString("note", 500)));
        });
    });

    CROW_ROUTE(app, "/api/bookings/<int>/reject").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            return singleBooking(200, context,
                                 context.bookingService.reject(*actor, id, body.requireString("reason", 500)));
        });
    });

    CROW_ROUTE(app, "/api/bookings/<int>/cancel").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);  // empty {} - required so only JSON requests can change data
            return singleBooking(200, context, context.bookingService.cancel(*actor, id));
        });
    });
}

}  // namespace crm::routes
