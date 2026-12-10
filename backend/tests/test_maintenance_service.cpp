// backend/tests/test_maintenance_service.cpp
//
// Seed tickets: #1 HIGH IN_PROGRESS (DSLR camera, equipment 11, tech 4)
//               #2 CRITICAL OPEN (3D printer, equipment 12, reported by faculty 3)
//               #3 LOW RESOLVED (oscilloscope)
//               #4 MEDIUM ASSIGNED (router, equipment 7, tech 5)
#include <gtest/gtest.h>

#include <list>
#include <type_traits>

#include "TestContext.hpp"
#include "exceptions/AppException.hpp"

using namespace crm::exceptions;
using namespace crm::models;
using crm::services::BookingRequest;
using crm::services::DamageReport;
using crm::testing::ContextTest;

class MaintenanceServiceTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        student = loginUser("asha.raman@campus.edu");        // 6
        otherStudent = loginUser("karthik.s@campus.edu");    // 7
        tech4 = loginUser("suresh.babu@campus.edu");         // 4
        tech5 = loginUser("priya.sharma@campus.edu");        // 5
        admin = loginUser("admin@campus.edu");               // 1
    }
    crm::services::MaintenanceService& service() { return context->maintenanceService; }
    EquipmentStatus statusOf(long long equipmentId) { return context->equipment.getById(equipmentId).status(); }

    std::unique_ptr<User> student, otherStudent, tech4, tech5, admin;
};

// ------------------------------------------------------------------ report

TEST_F(MaintenanceServiceTest, SeriousReportTakesEquipmentOutOfServiceAndAlertsTechnicians) {
    const int tech4Before = context->notificationService.unreadCount(*tech4);
    const int tech5Before = context->notificationService.unreadCount(*tech5);
    const MaintenanceRequest ticket =
        service().report(*student, DamageReport{1, Priority::High, "Channel 2 shows no signal"});
    EXPECT_EQ(ticket.status(), MaintenanceStatus::Open);
    EXPECT_EQ(statusOf(1), EquipmentStatus::Damaged);
    EXPECT_EQ(context->notificationService.unreadCount(*tech4), tech4Before + 1);
    EXPECT_EQ(context->notificationService.unreadCount(*tech5), tech5Before + 1);
}

TEST_F(MaintenanceServiceTest, MinorReportKeepsEquipmentBookable) {
    service().report(*student, DamageReport{3, Priority::Low, "One probe tip is bent"});
    EXPECT_EQ(statusOf(3), EquipmentStatus::Available);
}

TEST_F(MaintenanceServiceTest, ReportedDamageBlocksNewBookings) {
    service().report(*student, DamageReport{4, Priority::Critical, "Kits short-circuit"});
    BookingRequest request{ResourceType::Equipment, 4, 1,
                           TimeSlot::parse("2026-12-20 10:00", "2026-12-20 11:00"), ""};
    EXPECT_THROW(context->bookingService.create(*otherStudent, request, DateTime::parse("2026-12-10 08:00")),
                 EquipmentUnavailableException);
}

TEST_F(MaintenanceServiceTest, RetiredEquipmentCannotBeReported) {
    EXPECT_THROW(service().report(*student, DamageReport{15, Priority::Low, "Old laptop is slow"}),
                 ValidationException);
}

// ---------------------------------------------------- queue / priorities

TEST_F(MaintenanceServiceTest, QueueIsMostUrgentFirst) {
    service().report(*student, DamageReport{3, Priority::Low, "Display flickers"});
    const auto queue = service().queue(*tech4);
    ASSERT_EQ(queue.size(), 4u);  // 3 open seed tickets + the new one
    EXPECT_EQ(queue.front().priority(), Priority::Critical);
    EXPECT_EQ(queue.back().priority(), Priority::Low);
    EXPECT_THROW(service().queue(*student), UnauthorizedAccessException);
}

TEST_F(MaintenanceServiceTest, NextOpenTicketIsTheMostUrgentUnassignedOne) {
    const auto next = service().nextOpen(*tech5);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(next->id(), 2);
}

TEST_F(MaintenanceServiceTest, WorklistIsAStdListWithWorkInProgressFirst) {
    service().accept(*tech4, 2);  // CRITICAL, now ASSIGNED to tech 4
    const auto worklist = service().worklist(*tech4);
    static_assert(std::is_same_v<std::decay_t<decltype(worklist)>, std::list<MaintenanceRequest>>);
    ASSERT_EQ(worklist.size(), 2u);
    EXPECT_EQ(worklist.front().id(), 1);  // IN_PROGRESS (HIGH) comes before ...
    EXPECT_EQ(worklist.back().id(), 2);   // ... ASSIGNED, even though that one is CRITICAL
}

TEST_F(MaintenanceServiceTest, EscalationUsesTheIncrementOperator) {
    const auto ticket = service().report(*student, DamageReport{3, Priority::Low, "Loose knob"});
    service().escalate(*tech4, ticket.id());
    EXPECT_EQ(service().escalate(*tech4, ticket.id()).priority(), Priority::High);
    EXPECT_THROW(service().escalate(*student, ticket.id()), UnauthorizedAccessException);
    EXPECT_THROW(service().escalate(*tech4, 3), InvalidStateTransitionException);  // #3 is resolved
}

// ---------------------------------------------------------------- workflow

TEST_F(MaintenanceServiceTest, AcceptingPutsEquipmentUnderMaintenanceAndTellsTheReporter) {
    auto faculty3 = loginUser("arjun.rao@campus.edu");  // reported #2
    const int before = context->notificationService.unreadCount(*faculty3);
    const auto ticket = service().accept(*tech4, 2);
    EXPECT_EQ(ticket.status(), MaintenanceStatus::Assigned);
    EXPECT_EQ(ticket.technicianId(), tech4->id());
    EXPECT_EQ(statusOf(12), EquipmentStatus::UnderMaintenance);  // was DAMAGED
    EXPECT_EQ(context->notificationService.unreadCount(*faculty3), before + 1);
}

TEST_F(MaintenanceServiceTest, AssignmentRules) {
    EXPECT_THROW(service().accept(*tech4, 4), UnauthorizedAccessException);   // #4 belongs to tech 5
    EXPECT_THROW(service().assign(*tech4, 2, 5), UnauthorizedAccessException);  // techs can't assign others
    EXPECT_THROW(service().accept(*admin, 2), UnauthorizedAccessException);   // admins assign, not accept
    EXPECT_THROW(service().assign(*admin, 2, 6), ValidationException);        // user 6 is a student
    EXPECT_EQ(service().assign(*admin, 4, 4).technicianId(), 4);              // admin reassigns
}

TEST_F(MaintenanceServiceTest, OnlyTheAssigneeOrAdminCanWorkOnATicket) {
    EXPECT_THROW(service().start(*tech4, 4), UnauthorizedAccessException);  // tech 5's ticket
    EXPECT_EQ(service().start(*tech5, 4).status(), MaintenanceStatus::InProgress);
}

TEST_F(MaintenanceServiceTest, RepairPutsEquipmentBackInService) {
    const auto ticket = service().resolve(*tech4, 1, "Replaced autofocus motor", true);
    EXPECT_EQ(ticket.status(), MaintenanceStatus::Resolved);
    EXPECT_EQ(statusOf(11), EquipmentStatus::Available);
}

TEST_F(MaintenanceServiceTest, EquipmentStaysOutWhileAnotherTicketIsOpen) {
    service().report(*student, DamageReport{11, Priority::Low, "Strap is torn"});
    service().resolve(*tech4, 1, "Replaced autofocus motor", true);
    EXPECT_EQ(statusOf(11), EquipmentStatus::UnderMaintenance);
}

TEST_F(MaintenanceServiceTest, UnrepairableEquipmentIsRetired) {
    service().accept(*tech4, 2);
    const auto ticket = service().resolve(*tech4, 2, "Heater board burnt, no spares", false);
    EXPECT_EQ(ticket.status(), MaintenanceStatus::Unrepairable);
    EXPECT_EQ(statusOf(12), EquipmentStatus::Retired);
}

TEST_F(MaintenanceServiceTest, StudentsSeeOnlyTheirOwnTickets) {
    const auto mine = service().report(*student, DamageReport{3, Priority::Low, "Battery cover missing"});
    EXPECT_NO_THROW(service().get(*student, mine.id()));
    EXPECT_THROW(service().get(*otherStudent, mine.id()), UnauthorizedAccessException);
    EXPECT_NO_THROW(service().get(*tech4, mine.id()));
    EXPECT_EQ(service().listMine(*student).size(), 2u);  // seed #3 + this one
    EXPECT_THROW(service().history(*student), UnauthorizedAccessException);
    EXPECT_EQ(service().history(*admin, 1).size(), 1u);
}
