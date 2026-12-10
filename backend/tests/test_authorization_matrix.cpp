// backend/tests/test_authorization_matrix.cpp
//
// The authorization matrix: EVERY endpoint is called by EVERY role and by a
// visitor who isn't logged in. For each combination the answer must be:
//   allowed role   -> anything except 401/403 (and never a 500 crash)
//   other role     -> exactly 403 Forbidden
//   not logged in  -> exactly 401 (except the few public endpoints)
//
// This is a GoogleTest PARAMETERIZED test (TEST_P): the test body is written
// once and GoogleTest runs it for every row generated below, each in a fresh
// database, so actions that change data can't affect other cases.
//
// The matrix uses these seed accounts:
//   STUDENT    asha.raman (id 6)      FACULTY  meena.iyer (id 2)
//   TECHNICIAN suresh.babu (id 4)     ADMIN    admin (id 1)
#include <gtest/gtest.h>

#include <cctype>
#include <set>
#include <string>
#include <vector>

#include "TestApi.hpp"

namespace {

enum class Caller { Anonymous, Student, Faculty, Technician, Admin };

const char* callerName(Caller caller) {
    switch (caller) {
        case Caller::Anonymous: return "Anonymous";
        case Caller::Student: return "Student";
        case Caller::Faculty: return "Faculty";
        case Caller::Technician: return "Technician";
        case Caller::Admin: return "Admin";
    }
    return "?";
}

const char* emailOf(Caller caller) {
    switch (caller) {
        case Caller::Student: return "asha.raman@campus.edu";
        case Caller::Faculty: return "meena.iyer@campus.edu";
        case Caller::Technician: return "suresh.babu@campus.edu";
        case Caller::Admin: return "admin@campus.edu";
        case Caller::Anonymous: break;
    }
    return "";
}

struct Endpoint {
    crow::HTTPMethod method;
    std::string path;
    std::string body;           // valid JSON, so a denied role is refused for the RIGHT reason
    std::set<Caller> allowed;   // logged-in roles that may use it
    bool isPublic = false;      // also allowed without logging in
};

const std::set<Caller> kEveryone{Caller::Student, Caller::Faculty, Caller::Technician, Caller::Admin};
const std::set<Caller> kAdmin{Caller::Admin};
const std::set<Caller> kStaff{Caller::Faculty, Caller::Admin};             // APPROVE_BOOKINGS
const std::set<Caller> kMaintainers{Caller::Technician, Caller::Admin};    // VIEW/MANAGE_MAINTENANCE

std::string futureDay(int days) {
    return (crm::models::DateTime::now().startOfDay() + days * 24LL * 60).toString().substr(0, 10);
}

std::vector<Endpoint> endpoints() {
    using M = crow::HTTPMethod;
    const std::string day = futureDay(5);
    const std::string equipmentBooking = R"({"resourceType":"EQUIPMENT","resourceId":3,"quantity":1,"start":")" + day +
                                         R"( 10:00","end":")" + day + R"( 11:00"})";
    const std::string labBooking = R"({"resourceType":"LAB","resourceId":1,"start":")" + day + R"( 10:00","end":")" +
                                   day + R"( 11:00"})";
    const std::string equipmentBody = R"({"assetTag":"MTX-1","name":"Matrix item","category":"Test","quantityTotal":1})";
    const std::string labBody = R"({"code":"MTX-LAB","name":"Matrix lab","capacity":10})";
    const std::string userBody = R"({"role":"TECHNICIAN","fullName":"Matrix Tech","email":"mtx@campus.edu","password":"Matrix2026"})";

    return {
        // system & auth
        {M::GET, "/api/health", "", kEveryone, true},
        {M::POST, "/api/auth/logout", "", kEveryone, true},
        {M::GET, "/api/auth/me", "", kEveryone},
        {M::PUT, "/api/auth/password", R"({"currentPassword":"wrong","newPassword":"Other2026"})", kEveryone},
        // users
        {M::GET, "/api/users", "", kAdmin},
        {M::POST, "/api/users", userBody, kAdmin},
        {M::PUT, "/api/users/9/status", R"({"active":true})", kAdmin},
        // equipment
        {M::GET, "/api/equipment", "", kEveryone},
        {M::GET, "/api/equipment/1", "", kEveryone},
        {M::POST, "/api/equipment", equipmentBody, kAdmin},
        {M::PUT, "/api/equipment/1", R"({"assetTag":"OSC-001","name":"Scope","category":"Electronics","quantityTotal":6})", kAdmin},
        {M::PUT, "/api/equipment/1/status", R"({"status":"DAMAGED"})", kAdmin},
        {M::Delete, "/api/equipment/14", "", kAdmin},
        // labs
        {M::GET, "/api/labs", "", kEveryone},
        {M::GET, "/api/labs/1", "", kEveryone},
        {M::GET, "/api/labs/1/schedule", "", kEveryone},
        {M::POST, "/api/labs", labBody, kAdmin},
        {M::PUT, "/api/labs/1", R"({"code":"CSL-101","name":"Programming Lab","capacity":60})", kAdmin},
        {M::Delete, "/api/labs/1", "", kAdmin},
        // bookings
        {M::GET, "/api/bookings?scope=mine", "", kEveryone},
        {M::GET, "/api/bookings?scope=pending", "", kStaff},
        {M::GET, "/api/bookings?scope=all", "", kAdmin},
        {M::GET, "/api/bookings/2", "", kStaff},  // #2 belongs to student 7, not to our student
        {M::POST, "/api/bookings", equipmentBooking, {Caller::Student, Caller::Faculty, Caller::Admin}},
        {M::POST, "/api/bookings", labBooking, kStaff},
        {M::PUT, "/api/bookings/8/approve", "{}", kStaff},
        {M::PUT, "/api/bookings/8/reject", R"({"reason":"Matrix test"})", kStaff},
        {M::PUT, "/api/bookings/8/cancel", "{}", kAdmin},  // someone else's booking
        // maintenance
        {M::GET, "/api/maintenance?scope=mine", "", kEveryone},
        {M::GET, "/api/maintenance?scope=queue", "", kMaintainers},
        {M::GET, "/api/maintenance?scope=worklist", "", kMaintainers},
        {M::GET, "/api/maintenance?scope=all", "", kMaintainers},
        {M::GET, "/api/maintenance/next", "", kMaintainers},
        {M::GET, "/api/maintenance/2", "", kMaintainers},  // reported by faculty 3, not our faculty
        {M::POST, "/api/maintenance", R"({"equipmentId":3,"priority":"LOW","description":"Matrix"})", kEveryone},
        {M::PUT, "/api/maintenance/2/accept", "{}", {Caller::Technician}},  // admins assign instead
        {M::PUT, "/api/maintenance/2/assign", R"({"technicianId":5})", kAdmin},
        {M::PUT, "/api/maintenance/4/start", "{}", kAdmin},  // #4 belongs to technician 5
        {M::PUT, "/api/maintenance/1/resolve", R"({"note":"Fixed","repaired":true})", kMaintainers},
        {M::PUT, "/api/maintenance/2/escalate", "{}", kMaintainers},
        // notifications (always your own)
        {M::GET, "/api/notifications", "", kEveryone},
        {M::PUT, "/api/notifications/read-all", "{}", kEveryone},
        {M::PUT, "/api/notifications/1/read", "{}", kEveryone},  // not yours -> 404, never someone else's data
        // analytics, reports, audit
        {M::GET, "/api/reports/summary", "", kAdmin},
        {M::GET, "/api/reports/lab-utilization", "", kAdmin},
        {M::GET, "/api/reports/usage", "", kAdmin},
        {M::GET, "/api/reports/maintenance", "", kAdmin},
        {M::GET, "/api/reports/inventory", "", kAdmin},
        {M::GET, "/api/reports/inventory/export?format=csv", "", kAdmin},
        {M::GET, "/api/reports/audit/export?format=txt", "", kAdmin},
        {M::GET, "/api/audit", "", kAdmin},
    };
}

struct MatrixCase {
    Endpoint endpoint;
    Caller caller;
};

std::vector<MatrixCase> allCases() {
    std::vector<MatrixCase> cases;
    for (const Endpoint& endpoint : endpoints()) {
        for (Caller caller : {Caller::Anonymous, Caller::Student, Caller::Faculty, Caller::Technician, Caller::Admin}) {
            cases.push_back({endpoint, caller});
        }
    }
    return cases;
}

// Readable test names, e.g. "PUT_api_bookings_8_approve__Student".
std::string caseName(const ::testing::TestParamInfo<MatrixCase>& info) {
    std::string name = std::string(crow::method_name(info.param.endpoint.method)) + info.param.endpoint.path;
    for (char& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    }
    return name + "__" + callerName(info.param.caller) + "_" + std::to_string(info.index);
}

}  // namespace

class AuthorizationMatrixTest : public crm::testing::ApiTest,
                                public ::testing::WithParamInterface<MatrixCase> {};

TEST_P(AuthorizationMatrixTest, RoleGetsTheRightAnswer) {
    const MatrixCase& c = GetParam();
    const std::string token = c.caller == Caller::Anonymous ? "" : loginAs(emailOf(c.caller));
    const crow::response response = call(c.endpoint.method, c.endpoint.path, c.endpoint.body, token);

    SCOPED_TRACE(std::string(crow::method_name(c.endpoint.method)) + " " + c.endpoint.path + " as " +
                 callerName(c.caller) + " -> " + std::to_string(response.code) + " " + response.body.substr(0, 200));

    EXPECT_LT(response.code, 500) << "the server must never crash";
    if (c.caller == Caller::Anonymous && !c.endpoint.isPublic) {
        EXPECT_EQ(response.code, 401);
    } else if (c.caller == Caller::Anonymous || c.endpoint.allowed.count(c.caller) != 0) {
        EXPECT_NE(response.code, 401);
        EXPECT_NE(response.code, 403);
    } else {
        EXPECT_EQ(response.code, 403);
    }
}

INSTANTIATE_TEST_SUITE_P(EveryEndpointEveryRole, AuthorizationMatrixTest, ::testing::ValuesIn(allCases()), caseName);
