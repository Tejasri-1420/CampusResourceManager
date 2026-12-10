// backend/tests/test_robustness.cpp
//
// Hostile and unusual input. The rule: whatever is sent, the server answers
// with a clean 4xx JSON error (never a 500 crash, never raw SQL errors) and
// nothing the user types is ever executed as SQL or HTML.
// Plus: many simultaneous booking requests for the last units.
#include <gtest/gtest.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "TestApi.hpp"
#include "exceptions/AppException.hpp"
#include "models/Student.hpp"

using crm::testing::countRows;

// ===================================================== hostile JSON bodies

namespace {

struct WriteEndpoint {
    crow::HTTPMethod method;
    std::string path;
};

const std::vector<WriteEndpoint> kWriteEndpoints{
    {crow::HTTPMethod::POST, "/api/users"},
    {crow::HTTPMethod::PUT, "/api/users/9/status"},
    {crow::HTTPMethod::POST, "/api/equipment"},
    {crow::HTTPMethod::PUT, "/api/equipment/1"},
    {crow::HTTPMethod::PUT, "/api/equipment/1/status"},
    {crow::HTTPMethod::POST, "/api/labs"},
    {crow::HTTPMethod::PUT, "/api/labs/1"},
    {crow::HTTPMethod::POST, "/api/bookings"},
    {crow::HTTPMethod::PUT, "/api/bookings/8/reject"},
    {crow::HTTPMethod::POST, "/api/maintenance"},
    {crow::HTTPMethod::PUT, "/api/maintenance/2/assign"},
    {crow::HTTPMethod::PUT, "/api/maintenance/1/resolve"},
    {crow::HTTPMethod::PUT, "/api/auth/password"},
};

const std::vector<std::string> kBadBodies{
    "",                                       // empty
    "null", "[]", "42", "\"text\"",            // valid JSON, but not an object
    "{", "{\"a\":}", "{'single':'quotes'}",   // broken JSON
    "{}",                                     // required fields missing
    R"({"name":123,"quantityTotal":"many","active":"yes","priority":7,"resourceId":"x"})",  // wrong types
    R"({"quantityTotal":1.5,"capacity":-4,"yearOfStudy":99,"technicianId":0})",            // out of range
    std::string(70 * 1024, 'x'),              // larger than the 64 KB limit
};

}  // namespace

class RobustnessTest : public crm::testing::ApiTest {};

TEST_F(RobustnessTest, MalformedBodiesAlwaysGiveA4xxNeverACrash) {
    const std::string admin = loginAs("admin@campus.edu");
    int checked = 0;
    for (const WriteEndpoint& endpoint : kWriteEndpoints) {
        for (const std::string& body : kBadBodies) {
            const crow::response response = call(endpoint.method, endpoint.path, body, admin);
            EXPECT_GE(response.code, 400) << endpoint.path << " <- " << body.substr(0, 60);
            EXPECT_LT(response.code, 500) << endpoint.path << " <- " << body.substr(0, 60);
            EXPECT_TRUE(json(response).has("error")) << endpoint.path << " <- " << body.substr(0, 60);
            ++checked;
        }
    }
    EXPECT_EQ(checked, static_cast<int>(kWriteEndpoints.size() * kBadBodies.size()));
}

TEST_F(RobustnessTest, BadPathAndQueryValuesAreRejectedCleanly) {
    const std::string admin = loginAs("admin@campus.edu");
    const char* urls[] = {
        "/api/equipment/0", "/api/equipment/999999999", "/api/equipment?labId=abc", "/api/equipment?labId=-1",
        "/api/labs/1/schedule?from=yesterday", "/api/labs/1/schedule?days=0", "/api/labs/1/schedule?days=9999",
        "/api/bookings?scope=everything", "/api/bookings?scope=all&status=MAYBE", "/api/maintenance?scope=?",
        "/api/reports/usage?from=2026-02-30", "/api/reports/usage?from=2026-12-10&to=2026-01-01",
        "/api/reports/lab-utilization?days=x", "/api/audit?limit=many", "/api/users?role=../../etc",
    };
    for (const char* url : urls) {
        const crow::response response = call(crow::HTTPMethod::GET, url, "", admin);
        EXPECT_GE(response.code, 400) << url;
        EXPECT_LT(response.code, 500) << url << " " << response.body;
    }
}

TEST_F(RobustnessTest, SqlInjectionTextIsStoredAsPlainText) {
    const std::string admin = loginAs("admin@campus.edu");
    const std::string evil = "x'); DROP TABLE users; --";
    const auto created = call(crow::HTTPMethod::POST, "/api/equipment",
                              R"({"assetTag":"INJ-1","name":")" + evil + R"(","category":"Test","quantityTotal":1})", admin);
    ASSERT_EQ(created.code, 201) << created.body;
    EXPECT_EQ(std::string(json(created)["equipment"]["name"].s()), evil);  // stored exactly, harmlessly
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM users"), 9);               // the table is still there

    // Search text is bound with ? too, so it can't widen the query.
    const auto search = json(call(crow::HTTPMethod::GET, "/api/equipment?q=%27%20OR%20%271%27%3D%271", "", admin));
    EXPECT_EQ(search["equipment"].size(), 0u);
}

TEST_F(RobustnessTest, ScriptTextComesBackAsDataNotMarkup) {
    // The API returns JSON (Content-Type application/json, nosniff), and the
    // frontend inserts text with textContent, never innerHTML. Here we check
    // the server side: the text is returned unchanged inside a JSON string.
    const std::string admin = loginAs("admin@campus.edu");
    const std::string script = "<img src=x onerror=alert(1)>";
    const auto created = call(crow::HTTPMethod::POST, "/api/labs",
                              R"({"code":"XSS-1","name":")" + script + R"(","capacity":5})", admin);
    ASSERT_EQ(created.code, 201) << created.body;
    EXPECT_EQ(std::string(json(created)["lab"]["name"].s()), script);
    EXPECT_NE(crow::get_header_value(created.headers, "Content-Type").find("application/json"), std::string::npos);
}

TEST_F(RobustnessTest, UnicodeNamesWork) {
    const std::string admin = loginAs("admin@campus.edu");
    const std::string name = "Ölçüm Cihazı – தமிழ் 測定器";
    const auto created = call(crow::HTTPMethod::POST, "/api/equipment",
                              R"({"assetTag":"UNI-1","name":")" + name + R"(","category":"Test","quantityTotal":2})", admin);
    ASSERT_EQ(created.code, 201) << created.body;
    EXPECT_EQ(std::string(json(created)["equipment"]["name"].s()), name);
}

TEST_F(RobustnessTest, ForgedOrTamperedCookiesAreRejected) {
    for (const std::string& token : {std::string("x"), std::string(64, 'g'), std::string(64, '0'),
                                     std::string("'; DROP TABLE sessions; --"), std::string(5000, 'a')}) {
        EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/auth/me", "", token).code, 401) << token.substr(0, 20);
    }
    EXPECT_GT(countRows(db, "SELECT COUNT(*) FROM users"), 0);
}

// ================================================================ concurrency

TEST_F(RobustnessTest, SimultaneousRequestsNeverOverbookTheLastUnits) {
    // 10 students ask for 1 of the 3 projectors (equipment 10) for the same
    // hour, all at the same moment, each on its own thread. The conflict check
    // and the insert run in ONE transaction, so exactly 3 may succeed.
    std::vector<std::unique_ptr<crm::models::User>> students;
    for (int i = 0; i < 10; ++i) {
        auto student = std::make_unique<crm::models::Student>(0, "Racer " + std::to_string(i),
            "racer" + std::to_string(i) + "@campus.edu", "IT", "RACE" + std::to_string(i), 1);
        context->users.create(*student, "!");
        students.push_back(std::move(student));
    }
    const crm::models::DateTime now = crm::models::DateTime::parse("2026-11-19 08:00");
    const crm::services::BookingRequest request{crm::models::ResourceType::Equipment, 10, 1,
        crm::models::TimeSlot::parse("2026-11-26 10:00", "2026-11-26 11:00"), "Seminar"};

    std::atomic<int> succeeded{0};
    std::atomic<int> conflicts{0};
    std::atomic<int> otherErrors{0};
    std::vector<std::thread> threads;
    for (const auto& student : students) {
        threads.emplace_back([&, user = student.get()] {
            try {
                context->bookingService.create(*user, request, now);
                ++succeeded;
            } catch (const crm::exceptions::BookingConflictException&) {
                ++conflicts;
            } catch (...) {
                ++otherErrors;
            }
        });
    }
    for (auto& thread : threads) thread.join();

    EXPECT_EQ(succeeded.load(), 3);
    EXPECT_EQ(conflicts.load(), 7);
    EXPECT_EQ(otherErrors.load(), 0);
    EXPECT_EQ(countRows(db, "SELECT COALESCE(SUM(quantity), 0) FROM bookings WHERE equipment_id = 10 "
                            "AND start_time = '2026-11-26 10:00' AND status IN ('PENDING','APPROVED')"), 3);
}
