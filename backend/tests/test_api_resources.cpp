// backend/tests/test_api_resources.cpp
//
// End-to-end flows through the REST API (equipment, labs, bookings,
// maintenance, notifications). Bookings use dates a few days after TODAY,
// because the real server always uses the real clock.
#include <gtest/gtest.h>

#include "TestApi.hpp"

class ResourceApiTest : public crm::testing::ApiTest {
protected:
    std::string bookingBody(const char* type, long long id, int quantity, int day, int fromHour, int toHour) {
        return std::string(R"({"resourceType":")") + type + R"(","resourceId":)" + std::to_string(id) +
               R"(,"quantity":)" + std::to_string(quantity) + R"(,"start":")" + futureTime(day, fromHour) +
               R"(","end":")" + futureTime(day, toHour) + R"(","purpose":"API test"})";
    }
};

TEST_F(ResourceApiTest, EquipmentListShowsLiveStatusAndFilters) {
    const std::string token = loginAs("asha.raman@campus.edu");
    const auto all = json(call(crow::HTTPMethod::GET, "/api/equipment", "", token));
    ASSERT_EQ(all["equipment"].size(), 15u);
    const auto& first = all["equipment"][0];
    EXPECT_TRUE(first.has("effectiveStatus"));
    EXPECT_TRUE(first.has("availableNow"));
    EXPECT_TRUE(first.has("labName"));

    EXPECT_EQ(json(call(crow::HTTPMethod::GET, "/api/equipment?q=kit&category=Microcontrollers", "", token))
                  ["equipment"].size(), 2u);
    EXPECT_EQ(json(call(crow::HTTPMethod::GET, "/api/equipment?labId=2", "", token))["equipment"].size(), 3u);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/equipment/999", "", token).code, 404);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/equipment").code, 401);  // not logged in
}

TEST_F(ResourceApiTest, OnlyAdminsManageEquipment) {
    const std::string body =
        R"({"assetTag":"DRN-001","name":"Quadcopter Drone","category":"Robotics","labId":5,"quantityTotal":2})";
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/equipment", body, loginAs("asha.raman@campus.edu")).code, 403);

    const std::string admin = loginAs("admin@campus.edu");
    const auto created = call(crow::HTTPMethod::POST, "/api/equipment", body, admin);
    ASSERT_EQ(created.code, 201) << created.body;
    EXPECT_EQ(std::string(json(created)["equipment"]["labName"].s()), "PRJ-401 Project Lab");

    const auto refused = call(crow::HTTPMethod::Delete, "/api/equipment/4", "", admin);
    EXPECT_EQ(refused.code, 409);
    EXPECT_NE(refused.body.find("Retire it instead"), std::string::npos);

    const auto retired = call(crow::HTTPMethod::PUT, "/api/equipment/4/status", R"({"status":"RETIRED"})", admin);
    ASSERT_EQ(retired.code, 200) << retired.body;
    EXPECT_FALSE(json(retired)["equipment"]["bookable"].b());
}

TEST_F(ResourceApiTest, BookingRequestApprovalAndNotificationFlow) {
    const std::string student = loginAs("karthik.s@campus.edu");
    const auto created = call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("EQUIPMENT", 4, 2, 3, 10, 12), student);
    ASSERT_EQ(created.code, 201) << created.body;
    const auto booking = json(created)["booking"];
    EXPECT_EQ(std::string(booking["status"].s()), "PENDING");
    EXPECT_EQ(std::string(booking["resourceName"].s()), "Arduino Uno Kit");
    const long long bookingId = booking["id"].i();

    const std::string faculty = loginAs("meena.iyer@campus.edu");
    const auto pending = json(call(crow::HTTPMethod::GET, "/api/bookings?scope=pending", "", faculty));
    bool found = false;
    for (const auto& item : pending["bookings"]) found = found || item["id"].i() == bookingId;
    EXPECT_TRUE(found);

    const auto approved = call(crow::HTTPMethod::PUT, "/api/bookings/" + std::to_string(bookingId) + "/approve",
                               R"({"note":"Enjoy the build"})", faculty);
    ASSERT_EQ(approved.code, 200) << approved.body;
    EXPECT_EQ(std::string(json(approved)["booking"]["decidedByName"].s()), "Dr. Meena Iyer");

    const auto notifications = json(call(crow::HTTPMethod::GET, "/api/notifications?unread=1", "", student));
    EXPECT_GE(notifications["unreadCount"].i(), 2);
    EXPECT_NE(std::string(notifications["notifications"][0]["message"].s()).find("approved"), std::string::npos);

    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/notifications/read-all", "{}", student).code, 200);
    EXPECT_EQ(json(call(crow::HTTPMethod::GET, "/api/notifications", "", student))["unreadCount"].i(), 0);
}

TEST_F(ResourceApiTest, ConflictsAndRuleViolationsGiveClearErrors) {
    const std::string admin = loginAs("admin@campus.edu");
    ASSERT_EQ(call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("EQUIPMENT", 5, 10, 4, 9, 11), admin).code, 201);
    const auto conflict =
        call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("EQUIPMENT", 5, 5, 4, 10, 12), loginAs("meena.iyer@campus.edu"));
    EXPECT_EQ(conflict.code, 409);  // 12 Raspberry Pis, 10 already taken
    EXPECT_EQ(std::string(json(conflict)["error"]["code"].s()), "BOOKING_CONFLICT");

    const std::string student = loginAs("asha.raman@campus.edu");
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("LAB", 1, 1, 4, 10, 12), student).code, 403);
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("LAB", 3, 1, 4, 7, 9), admin).code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/bookings", bookingBody("EQUIPMENT", 12, 1, 4, 10, 12), student).code,
              409);  // damaged 3D printer
    EXPECT_EQ(call(crow::HTTPMethod::PUT, "/api/bookings/2/cancel", "", student, "").code, 400);  // not JSON
}

TEST_F(ResourceApiTest, MaintenanceFlowThroughTheApi) {
    const std::string student = loginAs("asha.raman@campus.edu");
    const auto reported = call(crow::HTTPMethod::POST, "/api/maintenance",
                               R"({"equipmentId":2,"priority":"CRITICAL","description":"Output stuck at 0 V"})", student);
    ASSERT_EQ(reported.code, 201) << reported.body;
    const long long ticketId = json(reported)["ticket"]["id"].i();

    const std::string technician = loginAs("suresh.babu@campus.edu");
    const auto queue = json(call(crow::HTTPMethod::GET, "/api/maintenance?scope=queue", "", technician));
    EXPECT_EQ(std::string(queue["tickets"][0]["priority"].s()), "CRITICAL");
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/maintenance?scope=queue", "", student).code, 403);

    const auto accepted = call(crow::HTTPMethod::PUT, "/api/maintenance/" + std::to_string(ticketId) + "/accept",
                               "{}", technician);
    ASSERT_EQ(accepted.code, 200) << accepted.body;
    EXPECT_EQ(std::string(json(accepted)["ticket"]["technicianName"].s()), "Suresh Babu");

    const auto item = json(call(crow::HTTPMethod::GET, "/api/equipment/2", "", student));
    EXPECT_EQ(std::string(item["equipment"]["effectiveStatus"].s()), "UNDER_MAINTENANCE");

    const auto resolved = call(crow::HTTPMethod::PUT, "/api/maintenance/" + std::to_string(ticketId) + "/resolve",
                               R"({"note":"Replaced output stage","repaired":true})", technician);
    ASSERT_EQ(resolved.code, 200) << resolved.body;
    EXPECT_EQ(std::string(json(call(crow::HTTPMethod::GET, "/api/equipment/2", "", student))["equipment"]["status"].s()),
              "AVAILABLE");
}

TEST_F(ResourceApiTest, NextTicketAndWorklist) {
    const std::string technician = loginAs("priya.sharma@campus.edu");
    const auto next = json(call(crow::HTTPMethod::GET, "/api/maintenance/next", "", technician));
    EXPECT_EQ(next["ticket"]["id"].i(), 2);
    const auto worklist = json(call(crow::HTTPMethod::GET, "/api/maintenance?scope=worklist", "", technician));
    ASSERT_EQ(worklist["tickets"].size(), 1u);
    EXPECT_EQ(worklist["tickets"][0]["id"].i(), 4);
}

TEST_F(ResourceApiTest, LabsAndSchedule) {
    const std::string student = loginAs("asha.raman@campus.edu");
    EXPECT_EQ(json(call(crow::HTTPMethod::GET, "/api/labs", "", student))["labs"].size(), 5u);
    const auto schedule =
        json(call(crow::HTTPMethod::GET, "/api/labs/2/schedule?from=2026-11-20&days=1", "", student));
    ASSERT_EQ(schedule["bookings"].size(), 1u);
    EXPECT_EQ(std::string(schedule["bookings"][0]["userName"].s()), "Dr. Meena Iyer");
    EXPECT_EQ(call(crow::HTTPMethod::POST, "/api/labs", R"({"code":"X-1","name":"X","capacity":5})", student).code, 403);
    EXPECT_EQ(call(crow::HTTPMethod::Delete, "/api/labs/3", "", loginAs("admin@campus.edu")).code, 409);
}
