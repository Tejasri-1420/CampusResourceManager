// backend/tests/test_api_auth.cpp
//
// The HTTP API, tested WITHOUT a network: Crow's handle_full() pushes a
// request through the real routing and route handlers and fills a response,
// exactly as the server would. The SecurityHeaders middleware isn't run by
// handle_full(), so it gets its own test.
#include <gtest/gtest.h>

#include <filesystem>

#include "TestContext.hpp"
#include "routes/Http.hpp"
#include "routes/Routes.hpp"

using crm::testing::ContextTest;
using crm::testing::kDemoPassword;
namespace routes = crm::routes;

class ApiTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        app.loglevel(crow::LogLevel::Warning);
        routes::RouteSettings settings;
        settings.frontendDir = (std::filesystem::path(CRM_SOURCE_DIR) / "frontend").u8string();
        routes::registerAllRoutes(app, *context, settings);
        app.validate();  // builds Crow's routing table
    }

    crow::response call(crow::HTTPMethod method, const std::string& url, const std::string& body = "",
                        const std::string& sessionToken = "",
                        const std::string& contentType = "application/json") {
        crow::request request;
        request.method = method;
        request.raw_url = url;
        request.url = url.substr(0, url.find('?'));
        request.url_params = crow::query_string(url);
        request.body = body;
        if (!contentType.empty()) request.add_header("Content-Type", contentType);
        if (!sessionToken.empty()) {
            request.add_header("Cookie", std::string("theme=dark; ") + routes::kSessionCookie + "=" + sessionToken);
        }
        crow::response response;
        app.handle_full(request, response);
        return response;
    }

    // Logs in through the API and returns the token from the Set-Cookie header.
    std::string loginAs(const std::string& email, const std::string& password = kDemoPassword) {
        const crow::response response = call(crow::HTTPMethod::POST, "/api/auth/login",
                                             R"({"email":")" + email + R"(","password":")" + password + R"("})");
        EXPECT_EQ(response.code, 200) << response.body;
        return tokenFrom(response);
    }

    static std::string tokenFrom(const crow::response& response) {
        const std::string& cookie = crow::get_header_value(response.headers, "Set-Cookie");
        const std::string prefix = std::string(routes::kSessionCookie) + "=";
        const std::size_t start = cookie.find(prefix) + prefix.size();
        return cookie.substr(start, cookie.find(';', start) - start);
    }

    static crow::json::rvalue json(const crow::response& response) { return crow::json::load(response.body); }

    routes::HttpApp app;
};

TEST_F(ApiTest, HealthReportsDatabaseCounts) {
    const auto response = call(crow::HTTPMethod::GET, "/api/health");
    ASSERT_EQ(response.code, 200);
    EXPECT_EQ(json(response)["database"]["users"].i(), 9);
}

TEST_F(ApiTest, LoginSetsASecureSessionCookieAndNeverReturnsTheHash) {
    const auto response = call(crow::HTTPMethod::POST, "/api/auth/login",
                               R"({"email":"admin@campus.edu","password":"Campus2026"})");
    ASSERT_EQ(response.code, 200) << response.body;
    const std::string& cookie = crow::get_header_value(response.headers, "Set-Cookie");
    EXPECT_NE(cookie.find("HttpOnly"), std::string::npos);
    EXPECT_NE(cookie.find("SameSite=Strict"), std::string::npos);
    EXPECT_NE(cookie.find("Max-Age=28800"), std::string::npos);  // 8 hours
    EXPECT_EQ(tokenFrom(response).size(), 64u);

    const auto body = json(response);
    EXPECT_EQ(std::string(body["user"]["role"].s()), "ADMIN");
    EXPECT_EQ(response.body.find("argon2"), std::string::npos);
    EXPECT_EQ(response.body.find("password"), std::string::npos);
}

TEST_F(ApiTest, WrongPasswordIs401WithAJsonError) {
    const auto response = call(crow::HTTPMethod::POST, "/api/auth/login",
                               R"({"email":"admin@campus.edu","password":"Wrong12345"})");
    EXPECT_EQ(response.code, 401);
    EXPECT_EQ(std::string(json(response)["error"]["code"].s()), "INVALID_USER");
    EXPECT_TRUE(crow::get_header_value(response.headers, "Set-Cookie").empty());
}

TEST_F(ApiTest, BadRequestsAreRejectedWith400) {
    // not sent as JSON (a cross-site HTML form would look like this)
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/auth/login", "email=a&password=b", "",
                   "application/x-www-form-urlencoded").code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/auth/login", "{not json").code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/auth/login", "[1,2]").code, 400);

    const auto missing = call(crow::HTTPMethod::POST, "/api/auth/login", R"({"email":"admin@campus.edu"})");
    EXPECT_EQ(missing.code, 400);
    EXPECT_EQ(std::string(json(missing)["error"]["message"].s()), "password is required");

    const auto wrongType = call(crow::HTTPMethod::POST, "/api/auth/login", R"({"email":5,"password":"x"})");
    EXPECT_EQ(std::string(json(wrongType)["error"]["message"].s()), "email must be text");
}

TEST_F(ApiTest, MeNeedsALoginAndReturnsRoleSpecificData) {
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me").code, 401);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me", "", std::string(64, 'a')).code, 401);

    const auto admin = json(call(crow::HTTPMethod::GET, "/api/auth/me", "", loginAs("admin@campus.edu")));
    EXPECT_EQ(std::string(admin["dashboardWidgets"][0].s()), "system-summary");
    EXPECT_EQ(admin["permissions"].size(), 16u);

    // Same URL, a Student object behind it: different (virtual) answers.
    const auto student = json(call(crow::HTTPMethod::GET, "/api/auth/me", "", loginAs("asha.raman@campus.edu")));
    EXPECT_EQ(std::string(student["dashboardWidgets"][0].s()), "available-equipment");
    EXPECT_EQ(std::string(student["user"]["rollNumber"].s()), "23IT001");
    EXPECT_EQ(student["maxActiveBookings"].i(), 3);
}

TEST_F(ApiTest, UserManagementIsAdminOnlyOnTheServer) {
    const std::string student = loginAs("asha.raman@campus.edu");
    const auto forbidden = call(crow::HTTPMethod::GET, "/api/users", "", student);
    EXPECT_EQ(forbidden.code, 403);
    EXPECT_EQ(std::string(json(forbidden)["error"]["code"].s()), "FORBIDDEN");

    const std::string admin = loginAs("admin@campus.edu");
    const auto all = call(crow::HTTPMethod::GET, "/api/users", "", admin);
    ASSERT_EQ(all.code, 200);
    EXPECT_EQ(json(all)["users"].size(), 9u);
    EXPECT_EQ(all.body.find("password"), std::string::npos);
    EXPECT_EQ(json(call(crow::HTTPMethod::GET, "/api/users?role=TECHNICIAN", "", admin))["users"].size(), 2u);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/users?role=WIZARD", "", admin).code, 400);
}

TEST_F(ApiTest, AdminCreatesAndDeactivatesAccounts) {
    const std::string admin = loginAs("admin@campus.edu");
    const auto created = call(crow::HTTPMethod::POST, "/api/users",
                              R"({"role":"TECHNICIAN","fullName":"Ganesh K","email":"ganesh@campus.edu",)"
                              R"("password":"Repair2026","specialization":"Mechanical"})",
                              admin);
    ASSERT_EQ(created.code, 201) << created.body;
    EXPECT_EQ(std::string(json(created)["user"]["specialization"].s()), "Mechanical");
    loginAs("ganesh@campus.edu", "Repair2026");

    const auto off = call(crow::HTTPMethod::PUT, "/api/users/7/status", R"({"active":false})", admin);
    ASSERT_EQ(off.code, 200) << off.body;
    EXPECT_FALSE(json(off)["user"]["active"].b());
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/auth/login",
                   R"({"email":"karthik.s@campus.edu","password":"Campus2026"})").code, 403);
    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/users/999/status", R"({"active":false})", admin).code, 404);
    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/users/7/status", R"({"active":"no"})", admin).code, 400);
}

TEST_F(ApiTest, RegisterLogsInAndDuplicatesGiveSafeMessages) {
    const auto registered = call(crow::HTTPMethod::POST, "/api/auth/register",
                                 R"({"fullName":"Nila Das","email":"nila@campus.edu","password":"Robotics2026",)"
                                 R"("department":"IT","rollNumber":"23IT050","yearOfStudy":2})");
    ASSERT_EQ(registered.code, 201) << registered.body;
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me", "", tokenFrom(registered)).code, 200);

    const auto sameEmail = call(crow::HTTPMethod::POST, "/api/auth/register",
                                R"({"fullName":"X","email":"nila@campus.edu","password":"Robotics2026",)"
                                R"("rollNumber":"23IT051","yearOfStudy":2})");
    EXPECT_EQ(sameEmail.code, 409);
    EXPECT_EQ(std::string(json(sameEmail)["error"]["message"].s()), "An account with this email already exists");

    // Duplicate roll number: caught by the database's UNIQUE rule. The raw
    // SQLite message (table/column names) must NOT reach the browser.
    const auto sameRoll = call(crow::HTTPMethod::POST, "/api/auth/register",
                               R"({"fullName":"Y","email":"y@campus.edu","password":"Robotics2026",)"
                               R"("rollNumber":"23IT001","yearOfStudy":2})");
    EXPECT_EQ(sameRoll.code, 409);
    EXPECT_EQ(sameRoll.body.find("UNIQUE"), std::string::npos);
    EXPECT_EQ(sameRoll.body.find("users."), std::string::npos);
}

TEST_F(ApiTest, LogoutEndsTheSessionAndClearsTheCookie) {
    const std::string token = loginAs("meena.iyer@campus.edu");
    const auto response = call(crow::HTTPMethod::POST, "/api/auth/logout", "", token, "");
    EXPECT_EQ(response.code, 200);
    EXPECT_NE(crow::get_header_value(response.headers, "Set-Cookie").find("Max-Age=0"), std::string::npos);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me", "", token).code, 401);
}

TEST_F(ApiTest, PasswordChangeThroughTheApi) {
    const std::string token = loginAs("divya.menon@campus.edu");
    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/auth/password",
                   R"({"currentPassword":"nope","newPassword":"Divya2027x"})", token).code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/auth/password",
                   R"({"currentPassword":"Campus2026","newPassword":"Divya2027x"})", token).code, 200);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me", "", token).code, 401);  // logged out
    loginAs("divya.menon@campus.edu", "Divya2027x");
}

TEST_F(ApiTest, UnknownEndpointsAndPathTraversalAre404) {
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/does-not-exist").code, 404);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/../CMakeLists.txt").code, 404);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/css/app.css").code, 200);
}

TEST(SecurityHeadersTest, MiddlewareAddsBrowserProtections) {
    routes::SecurityHeaders middleware;
    routes::SecurityHeaders::context ctx;
    crow::request request;
    request.url = "/api/auth/me";
    crow::response response(200);
    middleware.after_handle(request, response, ctx);
    EXPECT_EQ(response.get_header_value("X-Content-Type-Options"), "nosniff");
    EXPECT_EQ(response.get_header_value("X-Frame-Options"), "DENY");
    EXPECT_EQ(response.get_header_value("Cache-Control"), "no-store");
    EXPECT_NE(response.get_header_value("Content-Security-Policy").find("default-src 'self'"),
              std::string::npos);
}
