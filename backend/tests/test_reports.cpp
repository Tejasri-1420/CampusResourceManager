// backend/tests/test_reports.cpp
// ReportService (dashboard numbers), util::countBy, the audit feed and their API.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "TestApi.hpp"
#include "exceptions/AppException.hpp"
#include "util/Algorithms.hpp"

using namespace crm::models;
using crm::exceptions::UnauthorizedAccessException;
using crm::testing::ContextTest;

TEST(CountByTest, CountsAnyContainerByAnyKey) {
    const std::vector<std::string> words{"lab", "kit", "lab", "pc", "lab"};
    const auto byWord = crm::util::countBy(words, [](const std::string& w) { return w; });
    EXPECT_EQ(byWord.at("lab"), 3);
    const auto byLength = crm::util::countBy(words, [](const std::string& w) { return w.size(); });
    EXPECT_EQ(byLength.at(3u), 4);                     // key type deduced as std::size_t
    EXPECT_EQ(crm::util::countOf(byLength, std::size_t{7}), 0);  // missing key -> 0
}

class ReportServiceTest : public ContextTest {};

TEST_F(ReportServiceTest, SummaryCountsTheSeedData) {
    const auto admin = loginUser("admin@campus.edu");
    const auto summary = context->reportService.summary(*admin, DateTime::parse("2026-11-19 08:00"));
    EXPECT_EQ(summary.labsTotal, 5);
    EXPECT_EQ(summary.equipmentItems, 15);
    EXPECT_EQ(summary.equipmentUnits, 185);
    EXPECT_EQ(summary.equipmentByStatus.at(EquipmentStatus::Available), 12);
    EXPECT_EQ(summary.equipmentByStatus.at(EquipmentStatus::Retired), 1);
    EXPECT_EQ(summary.bookingsByStatus.at(BookingStatus::Pending), 3);
    EXPECT_EQ(summary.maintenanceByStatus.at(MaintenanceStatus::Resolved), 1);
    EXPECT_EQ(summary.openTicketsByPriority.at(Priority::Critical), 1);
    EXPECT_EQ(summary.openTicketsByPriority.count(Priority::Low), 0u);  // the LOW ticket is resolved
    EXPECT_EQ(summary.usersByRole.at(Role::Student), 4);
}

TEST_F(ReportServiceTest, FullyReservedEquipmentCountsAsBooked) {
    const auto admin = loginUser("admin@campus.edu");
    Booking allProjectors(0, 1, ResourceType::Equipment, 10, 3,
                          TimeSlot::parse("2026-11-25 10:00", "2026-11-25 12:00"), "Seminar",
                          BookingStatus::Approved);
    context->bookings.insert(allProjectors);
    const auto during = context->reportService.summary(*admin, DateTime::parse("2026-11-25 11:00"));
    EXPECT_EQ(during.equipmentByStatus.at(EquipmentStatus::Booked), 1);
    EXPECT_EQ(during.equipmentByStatus.at(EquipmentStatus::Available), 11);
}

TEST_F(ReportServiceTest, LabUtilizationUsesOpeningHours) {
    const auto admin = loginUser("admin@campus.edu");
    const DateTime day = DateTime::parse("2026-11-20 00:00");
    const auto rows = context->reportService.labUtilization(*admin, day, day);
    ASSERT_EQ(rows.size(), 5u);
    // Networks Lab: open 10 h (600 min); booking #3 used 09:00-11:00 (120 min).
    EXPECT_EQ(rows.front().lab.code(), "CSL-102");
    EXPECT_EQ(rows.front().availableMinutes, 600);
    EXPECT_EQ(rows.front().bookedMinutes, 120);
    EXPECT_DOUBLE_EQ(rows.front().percent, 20.0);
    EXPECT_DOUBLE_EQ(rows.back().percent, 0.0);
}

TEST_F(ReportServiceTest, AnalyticsAndAuditAreAdminOnly) {
    const auto faculty = loginUser("meena.iyer@campus.edu");
    EXPECT_THROW(context->reportService.summary(*faculty), UnauthorizedAccessException);
    EXPECT_THROW(context->auditTrail.recent(*faculty, 10), UnauthorizedAccessException);
    const auto admin = loginUser("admin@campus.edu");
    const auto entries = context->auditTrail.recent(*admin, 3);
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_GT(entries[0].id(), entries[1].id());  // newest first
}

class ReportApiTest : public crm::testing::ApiTest {};

TEST_F(ReportApiTest, SummaryUtilizationAndAuditEndpoints) {
    const std::string admin = loginAs("admin@campus.edu");
    const auto summary = call(crow::HTTPMethod::GET, "/api/reports/summary", "", admin);
    ASSERT_EQ(summary.code, 200) << summary.body;
    EXPECT_EQ(json(summary)["users"]["byRole"]["TECHNICIAN"].i(), 2);
    EXPECT_EQ(json(summary)["labs"]["total"].i(), 5);

    const auto utilization = json(call(crow::HTTPMethod::GET, "/api/reports/lab-utilization?days=7", "", admin));
    EXPECT_EQ(utilization["labs"].size(), 5u);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/lab-utilization?days=0", "", admin).code, 400);

    const auto audit = json(call(crow::HTTPMethod::GET, "/api/audit?limit=2", "", admin));
    ASSERT_EQ(audit["entries"].size(), 2u);
    EXPECT_EQ(std::string(audit["entries"][0]["action"].s()), "LOGIN_SUCCEEDED");  // our own login
    EXPECT_EQ(std::string(audit["entries"][0]["userName"].s()), "Lakshmi Narayanan");

    const std::string student = loginAs("asha.raman@campus.edu");
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/summary", "", student).code, 403);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/audit", "", student).code, 403);
}
