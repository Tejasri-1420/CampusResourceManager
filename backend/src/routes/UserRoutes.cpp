// backend/src/routes/UserRoutes.cpp
//
// Account management (administrators). The permission check is NOT here: it
// is in AuthenticationService (User::require(Permission::ManageUsers)), so it
// cannot be skipped by calling the API directly.
//
//   GET /api/users?role=FACULTY      list accounts (optional role filter)
//   POST /api/users                  create a student/faculty/technician/admin
//   PUT /api/users/{id}/status       {"active": false} deactivates an account
#include <optional>

#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"

namespace crm::routes {

void registerUserRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings&) {
    services::AuthenticationService& auth = context.auth;

    CROW_ROUTE(app, "/api/users").methods(crow::HTTPMethod::GET)
    ([&auth](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, auth);
            std::optional<models::Role> role;
            if (const char* roleText = request.url_params.get("role")) {
                role = models::parseRole(roleText);  // 400 for an unknown role
            }
            crow::json::wvalue body;
            body["users"] = usersJson(auth.listUsers(*actor, role));
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/api/users").methods(crow::HTTPMethod::POST)
    ([&auth](const crow::request& request) {
        return guarded([&] {
            const auto actor = currentUser(request, auth);
            const JsonBody body(request);
            models::UserData profile;
            profile.role = models::parseRole(body.requireString("role", 20));
            profile.fullName = body.requireString("fullName", 100);
            profile.email = body.requireString("email", 254);
            profile.department = body.optionalString("department", 100);
            profile.rollNumber = body.optionalString("rollNumber", 30);
            profile.yearOfStudy = static_cast<int>(body.optionalInt("yearOfStudy", 1, 5).value_or(0));
            profile.designation = body.optionalString("designation", 100);
            profile.specialization = body.optionalString("specialization", 100);

            const auto account =
                auth.createAccount(*actor, profile, body.requireString("password", 1024));
            crow::json::wvalue response;
            response["user"] = userJson(*account);
            return jsonResponse(201, response);
        });
    });

    CROW_ROUTE(app, "/api/users/<int>/status").methods(crow::HTTPMethod::PUT)
    ([&auth](const crow::request& request, long long userId) {
        return guarded([&] {
            const auto actor = currentUser(request, auth);
            const JsonBody body(request);
            const auto account = auth.setAccountActive(*actor, userId, body.requireBool("active"));
            crow::json::wvalue response;
            response["user"] = userJson(*account);
            return jsonResponse(200, response);
        });
    });
}

}  // namespace crm::routes
