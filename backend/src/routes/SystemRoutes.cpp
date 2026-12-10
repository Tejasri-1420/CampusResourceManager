// backend/src/routes/SystemRoutes.cpp
//
//   GET /api/health   server + database status (no login needed)
//   GET /             frontend start page
//   GET /<path>       frontend files (css/, js/, pages/ ...)
// Also: the SecurityHeaders middleware and registerAllRoutes().
#include <sqlite3.h>

#include <cstdint>
#include <filesystem>

#include "routes/Http.hpp"
#include "routes/Routes.hpp"

namespace crm::routes {

namespace fs = std::filesystem;

// ------------------------------------------------------------ middleware

void SecurityHeaders::before_handle(crow::request&, crow::response&, context&) {}

void SecurityHeaders::after_handle(crow::request& request, crow::response& response, context&) {
    // Tell the browser not to guess file types (stops some script tricks).
    response.set_header("X-Content-Type-Options", "nosniff");
    // Our pages may not be shown inside another site's frame (clickjacking).
    response.set_header("X-Frame-Options", "DENY");
    response.set_header("Referrer-Policy", "same-origin");
    // Content Security Policy: scripts, styles and data may only come from
    // this server (plus Chart.js from jsDelivr and Google Fonts). An injected
    // <script> pointing anywhere else is blocked by the browser.
    response.set_header("Content-Security-Policy",
                        "default-src 'self'; script-src 'self' https://cdn.jsdelivr.net; "
                        "style-src 'self' https://fonts.googleapis.com; "
                        "font-src 'self' https://fonts.gstatic.com; img-src 'self' data:; "
                        "connect-src 'self'; frame-ancestors 'none'; base-uri 'self'; form-action 'self'");
    if (request.url.rfind("/api/", 0) == 0) {
        response.set_header("Cache-Control", "no-store");  // never cache personal API data
    }
}

// ----------------------------------------------------------- static files

namespace {

// Serves one file from the frontend folder. The path is resolved and checked
// so "/../../secret.txt" cannot escape the folder (path traversal).
void serveFrontendFile(crow::response& response, const fs::path& frontendRoot,
                       const std::string& relativePath) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(frontendRoot, ec);
    const fs::path target = fs::weakly_canonical(root / fs::u8path(relativePath), ec);
    const auto rootText = root.generic_u8string();
    const auto targetText = target.generic_u8string();
    const bool insideRoot = !ec && targetText.compare(0, rootText.size(), rootText) == 0;

    if (!insideRoot || !fs::is_regular_file(target, ec)) {
        response = errorResponse(404, "NOT_FOUND", "Not found");
        response.end();
        return;
    }
    response.set_static_file_info_unsafe(target.u8string());  // body + Content-Type
    response.end();
}

}  // namespace

void registerSystemRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings&) {
    CROW_ROUTE(app, "/api/health").methods(crow::HTTPMethod::GET)([&context] {
        return guarded([&] {
            crow::json::wvalue body;
            body["status"] = "ok";
            body["service"] = "Campus Resource & Lab Operations Manager";
            body["version"] = CRM_VERSION;
            body["sqliteVersion"] = sqlite3_libversion();
            body["cppStandard"] = static_cast<std::int64_t>(__cplusplus);
            body["database"]["schemaVersion"] = context.db.schemaVersion();
            body["database"]["users"] = static_cast<std::int64_t>(context.users.count());
            body["database"]["labs"] = static_cast<std::int64_t>(context.labs.count());
            body["database"]["equipment"] = static_cast<std::int64_t>(context.equipment.count());
            return jsonResponse(200, body);
        });
    });
}

void registerStaticRoutes(HttpApp& app, const RouteSettings& settings) {
    const std::string frontendDir = settings.frontendDir;

    CROW_ROUTE(app, "/")([frontendDir](const crow::request&, crow::response& response) {
        serveFrontendFile(response, frontendDir, "pages/index.html");
    });

    // Anything else: unknown /api/... gets a JSON 404, other paths are files.
    CROW_ROUTE(app, "/<path>")
    ([frontendDir](const crow::request&, crow::response& response, const std::string& path) {
        if (path.rfind("api/", 0) == 0) {
            response = errorResponse(404, "NOT_FOUND", "Unknown API endpoint: /" + path);
            response.end();
            return;
        }
        serveFrontendFile(response, frontendDir, path);
    });
}

void registerAllRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings) {
    registerSystemRoutes(app, context, settings);
    registerAuthRoutes(app, context, settings);
    registerUserRoutes(app, context, settings);
    registerInventoryRoutes(app, context);
    registerBookingRoutes(app, context);
    registerMaintenanceRoutes(app, context);
    registerNotificationRoutes(app, context);
    registerReportRoutes(app, context, settings);
    // MUST be last: when two routes match a URL, Crow uses the one that was
    // registered FIRST, so the "/<path>" catch-all would otherwise hide
    // every GET route registered after it.
    registerStaticRoutes(app, settings);
}

}  // namespace crm::routes
