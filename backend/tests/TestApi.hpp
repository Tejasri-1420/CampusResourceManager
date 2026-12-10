// backend/tests/TestApi.hpp
//
// Fixture for API tests: a seeded database, the full ApplicationContext and
// a Crow app with every route registered. Requests go through Crow's
// handle_full() - the real routing and handlers, but no network.
#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "TestContext.hpp"
#include "models/DateTime.hpp"
#include "routes/Http.hpp"
#include "routes/Routes.hpp"

namespace crm::testing {

class ApiTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        app.loglevel(crow::LogLevel::Warning);
        routes::RouteSettings settings;
        settings.frontendDir = (std::filesystem::path(CRM_SOURCE_DIR) / "frontend").u8string();
        settings.reportsDir = reportsDir().u8string();  // exports go to a temp folder, not the project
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

    // "YYYY-MM-DDTHH:MM" (HTML datetime-local style) `days` days from today.
    static std::string futureTime(int days, int hour) {
        const models::DateTime moment = models::DateTime::now().startOfDay() + days * 24LL * 60 + hour * 60LL;
        return moment.toString('T');
    }

    // One folder per test, so tests running in parallel never share files.
    static std::filesystem::path reportsDir() {
        return std::filesystem::temp_directory_path() /
               (std::string("crm_reports_") + ::testing::UnitTest::GetInstance()->current_test_info()->name());
    }

    routes::HttpApp app;
};

}  // namespace crm::testing
