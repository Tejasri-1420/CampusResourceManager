// backend/src/routes/AuthRoutes.cpp
//
//   POST /api/auth/register   student self-registration (also logs in)
//   POST /api/auth/login      email + password -> session cookie
//   POST /api/auth/logout     ends the session, clears the cookie
//   GET  /api/auth/me         the logged-in user's profile, permissions, widgets
//   PUT  /api/auth/password   change password (logs out everywhere)
//
// Route handlers stay THIN: read the request, call ONE service method, turn
// the result into JSON. All rules live in AuthenticationService.
#include "routes/Http.hpp"
#include "routes/JsonMappers.hpp"
#include "routes/Routes.hpp"

namespace crm::routes {

namespace {

// A 200/201 response carrying the profile and the new session cookie.
crow::response sessionResponse(int status, const services::LoginResult& result,
                               const RouteSettings& settings) {
    crow::json::wvalue body = profileJson(*result.user);
    body["expiresAt"] = result.expiresAt.toString();
    crow::response response = jsonResponse(status, body);
    const long long maxAge = static_cast<long long>(settings.sessionLifetime.count()) * 3600;
    response.add_header("Set-Cookie", sessionCookie(result.sessionToken, maxAge, settings.secureCookies));
    return response;
}

}  // namespace

void registerAuthRoutes(HttpApp& app, core::ApplicationContext& context, const RouteSettings& settings) {
    services::AuthenticationService& auth = context.auth;

    CROW_ROUTE(app, "/api/auth/register").methods(crow::HTTPMethod::POST)
    ([&auth, settings](const crow::request& request) {
        return guarded([&] {
            const JsonBody body(request);
            services::RegistrationRequest registration;
            registration.fullName = body.requireString("fullName", 100);
            registration.email = body.requireString("email", 254);
            registration.password = body.requireString("password", 1024);
            registration.department = body.optionalString("department", 100);
            registration.rollNumber = body.requireString("rollNumber", 30);
            registration.yearOfStudy = static_cast<int>(body.requireInt("yearOfStudy", 1, 5));
            return sessionResponse(201, auth.registerStudent(registration), settings);
        });
    });

    CROW_ROUTE(app, "/api/auth/login").methods(crow::HTTPMethod::POST)
    ([&auth, settings](const crow::request& request) {
        return guarded([&] {
            const JsonBody body(request);
            return sessionResponse(200,
                                   auth.login(body.requireString("email", 254),
                                              body.requireString("password", 1024)),
                                   settings);
        });
    });

    CROW_ROUTE(app, "/api/auth/logout").methods(crow::HTTPMethod::POST)
    ([&auth, settings](const crow::request& request) {
        return guarded([&] {
            auth.logout(readCookie(request, kSessionCookie));
            crow::response response = messageResponse(200, "Logged out");
            response.add_header("Set-Cookie", expiredSessionCookie(settings.secureCookies));
            return response;
        });
    });

    CROW_ROUTE(app, "/api/auth/me").methods(crow::HTTPMethod::GET)
    ([&auth](const crow::request& request) {
        return guarded([&] { return jsonResponse(200, profileJson(*currentUser(request, auth))); });
    });

    CROW_ROUTE(app, "/api/auth/password").methods(crow::HTTPMethod::PUT)
    ([&auth, settings](const crow::request& request) {
        return guarded([&] {
            const auto user = currentUser(request, auth);
            const JsonBody body(request);
            auth.changePassword(*user, body.requireString("currentPassword", 1024),
                                body.requireString("newPassword", 1024));
            crow::response response =
                messageResponse(200, "Password changed. Please log in again.");
            response.add_header("Set-Cookie", expiredSessionCookie(settings.secureCookies));
            return response;
        });
    });
}

}  // namespace crm::routes
