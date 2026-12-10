// Tests for the services, using a fresh in-memory database for every test.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "LabOps.hpp"

using namespace labops;

// Demo data ids (see LabOps::addDemoDataIfEmpty and database/resources.csv)
// Users:     1 admin, 2 Meena (faculty), 3 Suresh (technician), 4 Asha, 5 Karthik (students)
// Resources: 1 CSL-101 lab, 5 oscilloscope (6), 6 multimeter (20), 10 projector (3), 12 3D printer (1)
class ServiceTest : public ::testing::Test {
protected:
    ServiceTest()
        : dataFolder((std::filesystem::temp_directory_path() / "labops-tests").string()),
          app(":memory:", LABOPS_SOURCE_DIR, dataFolder) {
        app.addDemoDataIfEmpty("Campus2026");
        admin = app.users.findById(1);
        faculty = app.users.findById(2);
        tech = app.users.findById(3);
        asha = app.users.findById(4);
        karthik = app.users.findById(5);
    }

    static DateTime at(int day, int hour) { return DateTime(2030, 6, day, hour, 0); }  // always in the future

    std::string dataFolder;
    LabOps app;
    std::shared_ptr<User> admin, faculty, tech, asha, karthik;
};

// ------------------------------------------------------------------ Bookings
TEST_F(ServiceTest, StudentBookingWaitsForApproval) {
    Booking b = app.booking.create(*asha, 6, 2, at(3, 10), at(3, 12), "Lab work");
    EXPECT_EQ(b.status, BookingStatus::Pending);
    EXPECT_EQ(b.userName, "Asha Raman");
    EXPECT_EQ(b.resourceName, "Digital Multimeter");
}

TEST_F(ServiceTest, FacultyBookingIsApprovedAtOnce) {
    EXPECT_EQ(app.booking.create(*faculty, 1, 1, at(3, 10), at(3, 12), "Lab test").status, BookingStatus::Approved);
}

TEST_F(ServiceTest, RefusesWhenNotEnoughUnitsAreFree) {
    app.booking.create(*faculty, 10, 2, at(3, 10), at(3, 12), "Seminar");  // 2 of 3 projectors
    EXPECT_THROW(app.booking.create(*asha, 10, 2, at(3, 11), at(3, 13), ""), ConflictError);
    EXPECT_NO_THROW(app.booking.create(*asha, 10, 1, at(3, 11), at(3, 13), ""));     // the last one
    EXPECT_NO_THROW(app.booking.create(*karthik, 10, 3, at(3, 13), at(3, 15), ""));  // later is free
}

TEST_F(ServiceTest, BackToBackBookingsDontClash) {
    app.booking.create(*faculty, 12, 1, at(3, 10), at(3, 12), "");
    EXPECT_NO_THROW(app.booking.create(*faculty, 12, 1, at(3, 12), at(3, 14), ""));
    EXPECT_THROW(app.booking.create(*faculty, 12, 1, at(3, 11), at(3, 13), ""), ConflictError);
}

TEST_F(ServiceTest, PeakUsageCountsOnlyTrueOverlaps) {
    // A 10-12 and C 12-14 never meet, so at most 2 are in use at once (A+B or B+C)
    Booking a, b, c;
    a.start = at(1, 10), a.end = at(1, 12);
    b.start = at(1, 11), b.end = at(1, 13);
    c.start = at(1, 12), c.end = at(1, 14);
    EXPECT_EQ(BookingService::peakUsage({a, b, c}), 2);
    EXPECT_EQ(BookingService::peakUsage({}), 0);
}

TEST_F(ServiceTest, ChecksTimesAndQuantity) {
    EXPECT_THROW(app.booking.create(*asha, 6, 1, at(3, 12), at(3, 10), ""), ValidationError);  // ends first
    EXPECT_THROW(app.booking.create(*asha, 6, 1, DateTime(2020, 1, 1, 10), DateTime(2020, 1, 1, 11), ""),
                 ValidationError);  // in the past
    EXPECT_THROW(app.booking.create(*asha, 6, 0, at(3, 10), at(3, 12), ""), ValidationError);
    EXPECT_THROW(app.booking.create(*asha, 6, 21, at(3, 10), at(3, 12), ""), ValidationError);  // only 20
    EXPECT_THROW(app.booking.create(*asha, 999, 1, at(3, 10), at(3, 12), ""), NotFoundError);
}

TEST_F(ServiceTest, StudentsCannotBookWholeLabs) {
    EXPECT_THROW(app.booking.create(*asha, 1, 1, at(3, 10), at(3, 12), ""), PermissionError);
}

TEST_F(ServiceTest, StudentLimitIsThreeActiveBookings) {
    for (int day = 3; day <= 5; ++day) app.booking.create(*asha, 6, 1, at(day, 10), at(day, 11), "");
    EXPECT_THROW(app.booking.create(*asha, 6, 1, at(6, 10), at(6, 11), ""), ValidationError);

    // Cancelling one makes room again
    app.booking.cancel(*asha, app.booking.myBookings(*asha).front().id);
    EXPECT_NO_THROW(app.booking.create(*asha, 6, 1, at(6, 10), at(6, 11), ""));
}

TEST_F(ServiceTest, FinishedBookingsDontCountTowardsTheLimit) {
    // Bookings that ended in the past (added directly; create() refuses past times)
    for (int i = 0; i < 3; ++i) {
        app.db.execute("INSERT INTO bookings (user_id, resource_id, quantity, start_time, end_time, status) "
                       "VALUES (4, 6, 1, '2020-01-01 10:00', '2020-01-01 11:00', 'APPROVED')");
    }
    EXPECT_NO_THROW(app.booking.create(*asha, 6, 1, at(3, 10), at(3, 11), ""));
}

TEST_F(ServiceTest, ApprovingAndRejecting) {
    Booking b1 = app.booking.create(*asha, 6, 1, at(3, 10), at(3, 11), "");
    Booking b2 = app.booking.create(*karthik, 6, 1, at(3, 10), at(3, 11), "");
    EXPECT_EQ(app.booking.waitingForApproval(*faculty).size(), 2u);

    EXPECT_THROW(app.booking.approve(*karthik, b1.id), PermissionError);  // students can't approve
    EXPECT_EQ(app.booking.approve(*faculty, b1.id).status, BookingStatus::Approved);
    EXPECT_THROW(app.booking.approve(*faculty, b1.id), ConflictError);    // not waiting any more

    EXPECT_THROW(app.booking.reject(*faculty, b2.id, ""), ValidationError);  // reason needed
    Booking rejected = app.booking.reject(*faculty, b2.id, "Lab closed");
    EXPECT_EQ(rejected.status, BookingStatus::Rejected);
    EXPECT_EQ(rejected.note, "Lab closed");
}

TEST_F(ServiceTest, OnlyTheOwnerCanCancel) {
    Booking b = app.booking.create(*asha, 6, 1, at(3, 10), at(3, 11), "");
    EXPECT_THROW(app.booking.cancel(*karthik, b.id), PermissionError);
    EXPECT_EQ(app.booking.cancel(*asha, b.id).status, BookingStatus::Cancelled);
    EXPECT_THROW(app.booking.cancel(*asha, b.id), ConflictError);
}

TEST_F(ServiceTest, DamagedEquipmentCannotBeBookedOrApproved) {
    Booking b = app.booking.create(*asha, 5, 1, at(3, 10), at(3, 11), "");
    app.maintenance.report(*karthik, 5, Priority::Critical, "Screen is blank");
    EXPECT_THROW(app.booking.create(*karthik, 5, 1, at(4, 10), at(4, 11), ""), ConflictError);
    EXPECT_THROW(app.booking.approve(*faculty, b.id), ConflictError);
}

// --------------------------------------------------------------- Maintenance
TEST_F(ServiceTest, SeriousReportsTakeEquipmentOutOfService) {
    app.maintenance.report(*asha, 6, Priority::Low, "Scratched case");
    EXPECT_EQ(app.resources.findById(6)->status(), Status::Available);
    app.maintenance.report(*asha, 5, Priority::High, "No signal");
    EXPECT_EQ(app.resources.findById(5)->status(), Status::Damaged);
    EXPECT_THROW(app.maintenance.report(*asha, 5, Priority::High, ""), ValidationError);
}

TEST_F(ServiceTest, QueueIsMostUrgentFirstAndStaffOnly) {
    app.maintenance.report(*asha, 6, Priority::Low, "a");
    app.maintenance.report(*asha, 7, Priority::Critical, "b");
    app.maintenance.report(*asha, 8, Priority::Medium, "c");

    std::vector<Ticket> queue = app.maintenance.queue(*tech);
    ASSERT_EQ(queue.size(), 3u);
    EXPECT_EQ(queue[0].problem, "b");
    EXPECT_EQ(queue[1].problem, "c");
    EXPECT_EQ(queue[2].problem, "a");
    EXPECT_THROW(app.maintenance.queue(*asha), PermissionError);
    EXPECT_THROW(app.maintenance.queue(*faculty), PermissionError);
}

TEST_F(ServiceTest, TakeNextAcceptsTheMostUrgentTicket) {
    app.maintenance.report(*asha, 6, Priority::Medium, "medium one");
    app.maintenance.report(*asha, 7, Priority::High, "high one");
    Ticket t = app.maintenance.takeNext(*tech);
    EXPECT_EQ(t.problem, "high one");
    EXPECT_EQ(t.status, TicketStatus::InProgress);
    EXPECT_EQ(t.technicianName, "Suresh Babu");
    EXPECT_THROW(app.maintenance.accept(*admin, t.id), ConflictError);  // already taken
}

TEST_F(ServiceTest, ResolvingPutsEquipmentBackOrRetiresIt) {
    Ticket a = app.maintenance.report(*asha, 5, Priority::Critical, "Blank screen");
    Ticket b = app.maintenance.report(*asha, 11, Priority::High, "Lens cracked");
    app.maintenance.accept(*tech, a.id);
    app.maintenance.accept(*tech, b.id);

    EXPECT_THROW(app.maintenance.resolve(*tech, a.id, true, ""), ValidationError);
    app.maintenance.resolve(*tech, a.id, true, "Replaced cable");
    app.maintenance.resolve(*tech, b.id, false, "Lens can't be replaced");
    EXPECT_EQ(app.resources.findById(5)->status(), Status::Available);
    EXPECT_EQ(app.resources.findById(11)->status(), Status::Retired);
    EXPECT_EQ(app.maintenance.myReports(*asha).front().status, TicketStatus::Resolved);
}

TEST_F(ServiceTest, OnlyTheAssignedTechnicianResolves) {
    auto other = app.auth.createUser(*admin, "Priya", "priya@campus.edu", "Campus2026", Role::Technician);
    Ticket t = app.maintenance.report(*asha, 6, Priority::Low, "Loose knob");
    EXPECT_THROW(app.maintenance.resolve(*tech, t.id, true, "x"), ConflictError);  // not accepted yet
    app.maintenance.accept(*tech, t.id);
    EXPECT_THROW(app.maintenance.resolve(*other, t.id, true, "x"), PermissionError);
    EXPECT_NO_THROW(app.maintenance.resolve(*admin, t.id, true, "Tightened"));  // admins may
}

TEST_F(ServiceTest, EscalatingRaisesPriority) {
    Ticket t = app.maintenance.report(*asha, 6, Priority::Medium, "Flickering");
    t = app.maintenance.escalate(*tech, t.id);
    EXPECT_EQ(t.priority, Priority::High);
    EXPECT_EQ(app.resources.findById(6)->status(), Status::Damaged);
    app.maintenance.escalate(*tech, t.id);
    EXPECT_THROW(app.maintenance.escalate(*tech, t.id), ConflictError);  // already critical
}

// ------------------------------------------------------------------ Accounts
TEST_F(ServiceTest, LoginAndLogout) {
    std::string token = app.auth.login("asha@campus.edu", "Campus2026");
    EXPECT_EQ(token.size(), 64u);
    EXPECT_EQ(app.auth.userForToken(token)->name(), "Asha Raman");
    EXPECT_THROW(app.auth.login("asha@campus.edu", "wrong123"), LoginError);
    EXPECT_THROW(app.auth.login("nobody@campus.edu", "Campus2026"), LoginError);
    app.auth.logout(token);
    EXPECT_THROW(app.auth.userForToken(token), LoginError);
}

TEST_F(ServiceTest, PasswordsAreHashed) {
    std::string hash = AuthService::hashPassword("Secret123");
    EXPECT_EQ(hash.find("Secret123"), std::string::npos);
    EXPECT_TRUE(AuthService::checkPassword("Secret123", hash));
    EXPECT_FALSE(AuthService::checkPassword("secret123", hash));
}

TEST_F(ServiceTest, RegistrationRules) {
    EXPECT_THROW(app.auth.registerStudent("New", "new@campus.edu", "short1"), ValidationError);
    EXPECT_THROW(app.auth.registerStudent("New", "new@campus.edu", "onlyletters"), ValidationError);
    EXPECT_THROW(app.auth.registerStudent("New", "not-an-email", "Campus2026"), ValidationError);
    EXPECT_THROW(app.auth.registerStudent("New", "asha@campus.edu", "Campus2026"), ConflictError);
    EXPECT_EQ(app.auth.registerStudent("New", "new@campus.edu", "Campus2026")->role(), Role::Student);
}

TEST_F(ServiceTest, OnlyAdminsManageUsersAndInventory) {
    EXPECT_THROW(app.auth.createUser(*faculty, "X", "x@campus.edu", "Campus2026", Role::Admin), PermissionError);
    EXPECT_THROW(app.auth.listUsers(*tech), PermissionError);
    EXPECT_EQ(app.auth.listUsers(*admin).size(), 5u);

    Equipment scope(0, "OSC-002", "Scope", "ECL-201", 2, Status::Available, "Electronics");
    EXPECT_THROW(app.inventory.add(*faculty, scope), PermissionError);
    EXPECT_EQ(app.inventory.add(*admin, scope)->units(), 2);
    EXPECT_THROW(app.inventory.add(*admin, scope), ConflictError);  // the code must be unique
    EXPECT_EQ(app.inventory.add(*admin, Lab(0, "PRJ-401", "Project Lab", "Block C", 24, Status::Available))->kind(),
              "LAB");
}

// ---------------------------------------------------------- Files and reports
TEST_F(ServiceTest, ImportsTheEquipmentFile) {
    EXPECT_EQ(app.inventory.list().size(), 12u);
    EXPECT_THROW(app.inventory.importCsv("no-such-file.csv"), std::runtime_error);
}

TEST_F(ServiceTest, SummaryCounts) {
    app.booking.create(*asha, 6, 1, at(3, 10), at(3, 11), "");
    app.maintenance.report(*asha, 5, Priority::High, "Broken");
    auto counts = app.reports.summary();
    EXPECT_EQ(counts["resources"], 12);
    EXPECT_EQ(counts["damaged"], 1);
    EXPECT_EQ(counts["available"], 11);
    EXPECT_EQ(counts["pendingBookings"], 1);
    EXPECT_EQ(counts["openTickets"], 1);
}

TEST_F(ServiceTest, ExportsReportsToFiles) {
    app.booking.create(*asha, 6, 2, at(3, 10), at(3, 11), "Testing, part 1");
    ReportFile csv = app.reports.exportReport(*admin, "bookings.csv");
    EXPECT_EQ(csv.content.substr(0, 3), "id,");
    EXPECT_NE(csv.content.find("\"Testing, part 1\""), std::string::npos);  // comma -> quoted

    std::ifstream saved(dataFolder + "/reports/bookings.csv");
    std::string firstLine;
    std::getline(saved, firstLine);
    EXPECT_EQ(firstLine, "id,user,resource,quantity,start,end,status,purpose");

    EXPECT_NE(app.reports.exportReport(*admin, "summary.txt").content.find("Digital Multimeter"), std::string::npos);
    EXPECT_THROW(app.reports.exportReport(*asha, "bookings.csv"), PermissionError);
    EXPECT_THROW(app.reports.exportReport(*admin, "passwords.txt"), NotFoundError);
}
