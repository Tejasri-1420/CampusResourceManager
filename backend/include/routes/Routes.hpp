// backend/include/routes/Routes.hpp
//
// The API layer's public face: the Crow application type and the functions
// that register every URL. main() and the API tests are the only callers.
#pragma once

#include <crow.h>

#include <chrono>
#include <string>

#include "core/ApplicationContext.hpp"

namespace crm::routes {

// Crow MIDDLEWARE: code that runs around EVERY request. This one adds
// browser security headers to every response.
struct SecurityHeaders {
    struct context {};  // per-request data (none needed)

    void before_handle(crow::request& request, crow::response& response, context& ctx);
    void after_handle(crow::request& request, crow::response& response, context& ctx);
};

// Our Crow application: crow::App with the SecurityHeaders middleware.
using HttpApp = crow::App<SecurityHeaders>;

struct RouteSettings {
    std::string frontendDir;
    bool secureCookies = false;               // add the `Secure` flag (HTTPS only)
    std::chrono::hours sessionLifetime{8};
    std::string reportsDir = "data/reports";  // where exported reports are archived
};

void registerSystemRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings);
void registerAuthRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings);
void registerUserRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings);
void registerInventoryRoutes(HttpApp& app, core::ApplicationContext& context);     // equipment + labs
void registerBookingRoutes(HttpApp& app, core::ApplicationContext& context);
void registerMaintenanceRoutes(HttpApp& app, core::ApplicationContext& context);
void registerNotificationRoutes(HttpApp& app, core::ApplicationContext& context);
void registerReportRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings);  // reports + audit
void registerStaticRoutes(HttpApp& app, const RouteSettings& settings);  // "/" and the "/<path>" catch-all

// Registers all of the above, with the catch-all LAST.
void registerAllRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings);

}  // namespace crm::routes
