// backend/src/routes/Http.cpp
#include "routes/Http.hpp"

#include "util/StringUtils.hpp"

namespace crm::routes {

using exceptions::ValidationException;

crow::response jsonResponse(int status, crow::json::wvalue body) {
    // crow::response needs a modifiable value, hence the by-value parameter.
    return crow::response(status, body);  // also sets Content-Type: application/json
}

crow::response errorResponse(int status, const std::string& code, const std::string& message) {
    crow::json::wvalue body;
    body["error"]["code"] = code;
    body["error"]["message"] = message;
    return jsonResponse(status, body);
}

crow::response messageResponse(int status, const std::string& message) {
    crow::json::wvalue body;
    body["message"] = message;
    return jsonResponse(status, body);
}

// ----------------------------------------------------------------- JsonBody

JsonBody::JsonBody(const crow::request& request) {
    if (request.body.size() > kMaxBodyBytes) throw ValidationException("Request body is too large");
    const std::string contentType = util::toLower(request.get_header_value("Content-Type"));
    if (contentType.rfind("application/json", 0) != 0) {
        throw ValidationException("Requests must be sent as JSON (Content-Type: application/json)");
    }
    json_ = crow::json::load(request.body);
    if (!json_ || json_.t() != crow::json::type::Object) {
        throw ValidationException("Request body must be a JSON object");
    }
}

bool JsonBody::has(const char* field) const {
    return json_.has(field) && json_[field].t() != crow::json::type::Null;
}

std::string JsonBody::requireString(const char* field, std::size_t maxLength) const {
    if (!has(field)) throw ValidationException(std::string(field) + " is required");
    if (json_[field].t() != crow::json::type::String) {
        throw ValidationException(std::string(field) + " must be text");
    }
    std::string value = json_[field].s();
    if (value.size() > maxLength) {
        throw ValidationException(std::string(field) + " must be at most " +
                                  std::to_string(maxLength) + " characters");
    }
    return value;
}

std::string JsonBody::optionalString(const char* field, std::size_t maxLength) const {
    return has(field) ? requireString(field, maxLength) : std::string();
}

long long JsonBody::requireInt(const char* field, long long min, long long max) const {
    if (!has(field)) throw ValidationException(std::string(field) + " is required");
    const crow::json::rvalue& value = json_[field];
    if (value.t() != crow::json::type::Number || value.nt() == crow::json::num_type::Floating_point) {
        throw ValidationException(std::string(field) + " must be a whole number");
    }
    const long long number = value.i();
    if (number < min || number > max) {
        throw ValidationException(std::string(field) + " must be between " + std::to_string(min) +
                                  " and " + std::to_string(max));
    }
    return number;
}

std::optional<long long> JsonBody::optionalInt(const char* field, long long min, long long max) const {
    if (!has(field)) return std::nullopt;
    return requireInt(field, min, max);
}

bool JsonBody::requireBool(const char* field) const {
    if (!has(field)) throw ValidationException(std::string(field) + " is required");
    const auto type = json_[field].t();
    if (type != crow::json::type::True && type != crow::json::type::False) {
        throw ValidationException(std::string(field) + " must be true or false");
    }
    return type == crow::json::type::True;
}

// ------------------------------------------------------------ query string

std::optional<std::string> queryParam(const crow::request& request, const char* name) {
    const char* value = request.url_params.get(name);
    if (value == nullptr || *value == '\0') return std::nullopt;
    return std::string(value);
}

bool queryFlag(const crow::request& request, const char* name) {
    const auto value = queryParam(request, name);
    return value && (*value == "1" || util::toLower(*value) == "true");
}

// ------------------------------------------------------------------ cookies

std::string readCookie(const crow::request& request, const std::string& name) {
    // Header looks like:  Cookie: theme=dark; crm_session=4f2a...; other=1
    const std::string& header = request.get_header_value("Cookie");
    std::size_t start = 0;
    while (start < header.size()) {
        std::size_t end = header.find(';', start);
        if (end == std::string::npos) end = header.size();
        const std::string pair = util::trim(std::string_view(header).substr(start, end - start));
        const std::size_t equals = pair.find('=');
        if (equals != std::string::npos && pair.compare(0, equals, name) == 0 && equals == name.size()) {
            return pair.substr(equals + 1);
        }
        start = end + 1;
    }
    return {};
}

std::unique_ptr<models::User> currentUser(const crow::request& request,
                                          services::AuthenticationService& auth) {
    return auth.authenticate(readCookie(request, kSessionCookie));
}

std::string sessionCookie(const std::string& token, long long maxAgeSeconds, bool secure) {
    // HttpOnly : JavaScript cannot read it (protects against XSS stealing it)
    // SameSite : the browser won't send it with requests from other sites (CSRF)
    // Secure   : only sent over HTTPS (enable in production)
    return std::string(kSessionCookie) + "=" + token + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" +
           std::to_string(maxAgeSeconds) + (secure ? "; Secure" : "");
}

std::string expiredSessionCookie(bool secure) { return sessionCookie("", 0, secure); }

}  // namespace crm::routes
