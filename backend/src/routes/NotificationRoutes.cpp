// backend/src/routes/NotificationRoutes.cpp
//
//   GET /api/notifications?unread=1     -> {notifications: [...], unreadCount}
//   PUT /api/notifications/{id}/read    {}
//   PUT /api/notifications/read-all     {}
// Users only ever see and change their OWN notifications.
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"

namespace crm::routes {

void registerNotificationRoutes(HttpApp& app, core::ApplicationContext& context) {
    CROW_ROUTE(app, "/api/notifications").methods(crow::HTTPMethod::GET)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            auto& service = context.notificationService;
            crow::json::wvalue body;
            body["notifications"] = jsonList(service.listFor(*actor, queryFlag(request, "unread")),
                                             [](const models::Notification& n) { return notificationJson(n); });
            body["unreadCount"] = service.unreadCount(*actor);
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/notifications/<int>/read").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request, long long id) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            context.notificationService.markRead(*actor, id);
            return messageResponse(200, "Marked as read");
        });
    });

    CROW_ROUTE(app, "/api/notifications/read-all").methods(crow::HTTPMethod::PUT)
    ([&context](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, context.auth);
            const JsonBody body(request);
            const int updated = context.notificationService.markAllRead(*actor);
            return messageResponse(200, std::to_string(updated) + " notification(s) marked as read");
        });
    });
}

}  // namespace crm::routes
