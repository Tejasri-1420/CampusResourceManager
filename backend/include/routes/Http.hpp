// backend/include/routes/Http.hpp
//
// Helpers shared by every route handler:
//   guarded()      - runs a handler and turns ANY exception into a JSON error
//   JsonBody       - reads and validates the JSON sent by the browser
//   currentUser()  - finds the logged-in user from the session cookie
//
// Every API response has one of two shapes:
//   success: { ...data... }
//   error:   { "error": { "code": "BOOKING_CONFLICT", "message": "..." } }
#pragma once

#include <crow.h>

#include <memory>
#include <optional>
#include <string>

#include "exceptions/AppException.hpp"
#include "models/User.hpp"
#include "services/AuthenticationService.hpp"

namespace crm::routes {

inline constexpr const char* kSessionCookie = "crm_session";

crow::response jsonResponse(int status, crow::json::wvalue body);
crow::response errorResponse(int status, const std::string& code, const std::string& message);
crow::response messageResponse(int status, const std::string& message);

// FUNCTION TEMPLATE: accepts any callable (usually a lambda) that returns a
// crow::response. The catch blocks go from MOST to LEAST specific, because
// the first matching catch wins.
template <typename Handler>
crow::response guarded(Handler&& handler) {
    try {
        return handler();
    } catch (const exceptions::ConstraintViolationException& error) {
        // sqliteCode != 0 means SQLite raised it: its text names tables and
        // columns, which the browser must never see.
        if (error.sqliteCode() != 0) {
            return errorResponse(409, error.code(), "This change conflicts with existing data.");
        }
        return errorResponse(409, error.code(), error.what());
    } catch (const exceptions::DatabaseException& error) {
        CROW_LOG_ERROR << "Database error: " << error.what();
        return errorResponse(500, "INTERNAL_ERROR", "Something went wrong on the server.");
    } catch (const exceptions::AppException& error) {
        return errorResponse(error.httpStatus(), error.code(), error.what());
    } catch (const std::exception& error) {
        CROW_LOG_ERROR << "Unexpected error: " << error.what();
        return errorResponse(500, "INTERNAL_ERROR", "Something went wrong on the server.");
    }
}

// Reads the request body as a JSON object. Throws ValidationException (400)
// if the body is too large, is not sent as JSON, or is not valid JSON.
//
// Requiring "Content-Type: application/json" also blocks cross-site form
// posts (CSRF): a plain HTML form on another website cannot send that type.
class JsonBody {
public:
    static constexpr std::size_t kMaxBodyBytes = 64 * 1024;

    explicit JsonBody(const crow::request& request);

    bool has(const char* field) const;
    std::string requireString(const char* field, std::size_t maxLength = 200) const;
    std::string optionalString(const char* field, std::size_t maxLength = 200) const;  // "" if absent
    long long requireInt(const char* field, long long min, long long max) const;
    std::optional<long long> optionalInt(const char* field, long long min, long long max) const;
    bool requireBool(const char* field) const;

private:
    crow::json::rvalue json_;
};

// ?name=value from the URL (empty values count as missing).
std::optional<std::string> queryParam(const crow::request& request, const char* name);
// ?name=1 / ?name=true
bool queryFlag(const crow::request& request, const char* name);

// The value of one cookie from the Cookie header ("" if missing).
std::string readCookie(const crow::request& request, const std::string& name);

// The logged-in user, or InvalidUserException (401).
std::unique_ptr<models::User> currentUser(const crow::request& request,
                                          services::AuthenticationService& auth);

// Set-Cookie header values for the session cookie.
std::string sessionCookie(const std::string& token, long long maxAgeSeconds, bool secure);
std::string expiredSessionCookie(bool secure);

}  // namespace crm::routes
