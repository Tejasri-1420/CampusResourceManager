// backend/tests/test_inventory_lab_services.cpp
// InventoryService, LabService and NotificationService.
#include <gtest/gtest.h>

#include "TestContext.hpp"
#include "exceptions/AppException.hpp"

using namespace crm::exceptions;
using namespace crm::models;
using crm::services::EquipmentDraft;
using crm::services::LabDraft;
using crm::testing::ContextTest;
using crm::testing::countRows;

class ResourceServiceTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        student = loginUser("asha.raman@campus.edu");
        faculty = loginUser("meena.iyer@campus.edu");
        admin = loginUser("admin@campus.edu");
    }
    std::unique_ptr<User> student, faculty, admin;
};

// ---------------------------------------------------------------- inventory

TEST_F(ResourceServiceTest, EveryoneCanSearchWithTheOverloads) {
    auto& inventory = context->inventoryService;
    EXPECT_EQ(inventory.search(*student, 4LL)->assetTag(), "ARD-001");                // by id
    EXPECT_EQ(inventory.search(*student, std::string("oscillo")).size(), 1u);        // by text
    EXPECT_EQ(inventory.search(*student, "", "Networking").size(), 3u);               // by category
    EXPECT_EQ(inventory.listByLab(*student, 4).size(), 3u);
    EXPECT_THROW(inventory.listByLab(*student, 99), NotFoundException);
    EXPECT_THROW(inventory.get(*student, 999), NotFoundException);
}

TEST_F(ResourceServiceTest, OnlyAdminsChangeTheInventory) {
    const EquipmentDraft draft{"drn-001", "Quadcopter Drone", "Robotics", 5, 2, ""};
    EXPECT_THROW(context->inventoryService.add(*faculty, draft), UnauthorizedAccessException);

    const Equipment added = context->inventoryService.add(*admin, draft);
    EXPECT_EQ(added.assetTag(), "DRN-001");
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM audit_logs WHERE action = 'EQUIPMENT_ADDED'"), 1);

    EXPECT_THROW(context->inventoryService.add(*admin, draft), ConstraintViolationException);  // same tag
    EquipmentDraft badLab = draft;
    badLab.assetTag = "DRN-002";
    badLab.labId = 99;
    EXPECT_THROW(context->inventoryService.add(*admin, badLab), NotFoundException);
}

TEST_F(ResourceServiceTest, EditsKeepTheStatusAndStatusChangesFollowTheRules) {
    const EquipmentDraft edit{"OSC-001", "Digital Oscilloscope 100 MHz", "Electronics", 3, 8, "Two new units"};
    const Equipment updated = context->inventoryService.update(*admin, 1, edit);
    EXPECT_EQ(updated.quantityTotal(), 8);
    EXPECT_EQ(updated.status(), EquipmentStatus::Available);  // an edit never changes the status
    EXPECT_EQ(context->equipment.getById(1).conditionNote(), "Two new units");
}

TEST_F(ResourceServiceTest, RetiredIsFinal) {
    EXPECT_THROW(context->inventoryService.changeStatus(*admin, 15, EquipmentStatus::Available),
                 InvalidStateTransitionException);
    EXPECT_EQ(context->inventoryService.changeStatus(*admin, 1, EquipmentStatus::Retired).status(),
              EquipmentStatus::Retired);
}

TEST_F(ResourceServiceTest, DeletingEquipmentWithHistoryGivesAdvice) {
    try {
        context->inventoryService.remove(*admin, 4);  // has bookings
        FAIL();
    } catch (const ConstraintViolationException& error) {
        EXPECT_EQ(error.sqliteCode(), 0);  // our own friendly message, not SQLite's
        EXPECT_NE(std::string(error.what()).find("Retire it instead"), std::string::npos);
    }
    EXPECT_NO_THROW(context->inventoryService.remove(*admin, 14));  // VR headsets: no history
}

TEST_F(ResourceServiceTest, UnitsInUseAreCalculatedFromApprovedBookings) {
    const auto during = context->inventoryService.unitsInUseAt(DateTime::parse("2026-11-20 11:00"));
    EXPECT_EQ(during.at(4), 3);  // booking #1: 3 Arduino kits
    const auto after = context->inventoryService.unitsInUseAt(DateTime::parse("2026-11-20 13:00"));
    EXPECT_EQ(after.count(4), 0u);
}

// --------------------------------------------------------------------- labs

TEST_F(ResourceServiceTest, InactiveLabsAreHiddenFromNonManagers) {
    auto& labs = context->labService;
    EXPECT_EQ(labs.list(*student).size(), 5u);

    LabDraft draft{"PRJ-401", "Project Lab", "Block C", 24, "08:00", "20:00", false};
    labs.update(*admin, 5, draft);  // deactivate
    EXPECT_EQ(labs.list(*student).size(), 4u);
    EXPECT_THROW(labs.get(*student, 5), NotFoundException);
    EXPECT_EQ(labs.list(*admin, true).size(), 5u);
    EXPECT_THROW(labs.list(*student, true), UnauthorizedAccessException);
}

TEST_F(ResourceServiceTest, LabManagement) {
    auto& labs = context->labService;
    const LabDraft draft{"ai-501", "AI Lab", "Block D", 30, "09:00", "17:00", true};
    EXPECT_THROW(labs.add(*faculty, draft), UnauthorizedAccessException);
    const Lab added = labs.add(*admin, draft);
    EXPECT_EQ(added.code(), "AI-501");
    EXPECT_THROW(labs.add(*admin, draft), ConstraintViolationException);

    EXPECT_THROW(labs.remove(*admin, 3), ConstraintViolationException);  // still holds equipment
    EXPECT_NO_THROW(labs.remove(*admin, added.id()));
}

TEST_F(ResourceServiceTest, LabScheduleStillShowsCompletedBookings) {
    context->bookingService.completeFinished(DateTime::parse("2026-12-10 09:00"));  // #3 -> COMPLETED
    const auto schedule = context->labService.schedule(*student, 2, DateTime::parse("2026-11-20 00:00"),
                                                       DateTime::parse("2026-11-21 00:00"));
    ASSERT_EQ(schedule.size(), 1u);
    EXPECT_EQ(schedule[0].status(), BookingStatus::Completed);
    // ...but a completed booking never blocks new requests:
    EXPECT_TRUE(context->bookings.findActiveOverlapping(ResourceType::Lab, 2, schedule[0].slot()).empty());
}

TEST_F(ResourceServiceTest, LabScheduleShowsActiveBookings) {
    const auto schedule = context->labService.schedule(*student, 2, DateTime::parse("2026-11-20 00:00"),
                                                       DateTime::parse("2026-11-21 00:00"));
    ASSERT_EQ(schedule.size(), 1u);
    EXPECT_EQ(schedule[0].id(), 3);
    EXPECT_THROW(context->labService.schedule(*student, 2, DateTime::parse("2026-11-01 00:00"),
                                              DateTime::parse("2026-12-15 00:00")),
                 ValidationException);  // more than 31 days
}

// ------------------------------------------------------------ notifications

TEST_F(ResourceServiceTest, NotificationsArePrivate) {
    auto& notifications = context->notificationService;
    auto karthik = loginUser("karthik.s@campus.edu");
    const auto mine = notifications.listFor(*karthik, true);
    ASSERT_EQ(mine.size(), 1u);

    EXPECT_THROW(notifications.markRead(*student, mine[0].id()), NotFoundException);  // not hers
    notifications.markRead(*karthik, mine[0].id());
    EXPECT_EQ(notifications.unreadCount(*karthik), 0);

    notifications.notify(karthik->id(), NotificationType::System, "One");
    notifications.notify(karthik->id(), NotificationType::System, std::string(600, 'x'));  // shortened
    EXPECT_EQ(notifications.listFor(*karthik).front().message().size(), Notification::kMaxMessageLength);
    EXPECT_EQ(notifications.markAllRead(*karthik), 2);
}
