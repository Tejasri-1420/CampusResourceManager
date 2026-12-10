// Tests for the model classes: no database needed.
#include <gtest/gtest.h>

#include <queue>
#include <sstream>

#include "Csv.hpp"
#include "DateTime.hpp"
#include "Errors.hpp"
#include "Resource.hpp"
#include "Ticket.hpp"
#include "User.hpp"

using namespace labops;

// ---------------------------------------------------------------- DateTime
TEST(DateTime, ParsesAndPrints) {
    EXPECT_EQ(DateTime::parse("2026-02-05 09:05").toString(), "2026-02-05 09:05");
    EXPECT_EQ(DateTime::parse("2026-02-05T09:05").toString(), "2026-02-05 09:05");  // browser format
}

TEST(DateTime, RejectsBadDates) {
    EXPECT_THROW(DateTime::parse("2026-02-30 10:00"), ValidationError);  // no 30 February
    EXPECT_THROW(DateTime::parse("2027-02-29 10:00"), ValidationError);  // 2027 is not a leap year
    EXPECT_NO_THROW(DateTime::parse("2028-02-29 10:00"));                // 2028 is
    EXPECT_THROW(DateTime::parse("2026-12-11 24:00"), ValidationError);
    EXPECT_THROW(DateTime::parse("11/12/2026 10:00"), ValidationError);
    EXPECT_THROW(DateTime::parse("hello"), ValidationError);
}

TEST(DateTime, ComparisonOperators) {
    DateTime a(2026, 12, 11, 9, 0), b(2026, 12, 11, 10, 30);
    EXPECT_TRUE(a < b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(a <= a);
    EXPECT_TRUE(a == DateTime(2026, 12, 11, 9, 0));
    EXPECT_TRUE(a != b);
    EXPECT_TRUE(DateTime(2026, 1, 31, 23, 59) < DateTime(2026, 2, 1));  // default arguments: 00:00
}

// ------------------------------------------------------------------- Users
TEST(Users, EachRoleBehavesDifferently) {
    auto student = makeUser(1, "Asha", "asha@x.edu", Role::Student);
    auto faculty = makeUser(2, "Meena", "meena@x.edu", Role::Faculty);
    auto tech = makeUser(3, "Suresh", "suresh@x.edu", Role::Technician);
    auto admin = makeUser(4, "Lakshmi", "admin@x.edu", Role::Admin);

    // Called through a User pointer, but each object answers for its own class
    EXPECT_EQ(student->title(), "Student");
    EXPECT_TRUE(student->needsApproval());
    EXPECT_EQ(student->maxActiveBookings(), 3);
    EXPECT_TRUE(faculty->canApprove());
    EXPECT_FALSE(faculty->canRepair());
    EXPECT_TRUE(tech->canRepair());
    EXPECT_FALSE(tech->canApprove());
    EXPECT_TRUE(admin->canManage() && admin->canApprove() && admin->canRepair());
    EXPECT_TRUE(dynamic_cast<Student*>(student.get()) != nullptr);
}

TEST(Users, StaticCounterFollowsObjects) {
    int before = User::liveObjects();
    {
        Student a(1, "A", "a@x.edu");
        Student copy = a;  // copy constructor
        EXPECT_EQ(User::liveObjects(), before + 2);
    }  // both destroyed here
    EXPECT_EQ(User::liveObjects(), before);
}

TEST(Users, RoleText) {
    EXPECT_EQ(roleToString(Role::Technician), "TECHNICIAN");
    EXPECT_EQ(roleFromString("ADMIN"), Role::Admin);
    EXPECT_THROW(roleFromString("KING"), ValidationError);
}

// --------------------------------------------------------------- Resources
TEST(Resources, EquipmentAndLabDescribeThemselves) {
    Equipment mm(1, "MM-001", "Digital Multimeter", "ECL-201", 20, Status::Available, "Electronics");
    Lab lab(2, "CSL-101", "Programming Lab", "Block A", 60, Status::Available);
    EXPECT_EQ(mm.describe(), "MM-001 Digital Multimeter (20 units, Electronics)");
    EXPECT_EQ(lab.describe(), "CSL-101 Programming Lab (lab, 60 seats)");
    EXPECT_EQ(lab.units(), 1);  // a lab is booked as one whole room

    std::ostringstream out;
    const Resource& base = lab;  // virtual describe() still picks the Lab version
    out << base;
    EXPECT_EQ(out.str(), "CSL-101 Programming Lab (lab, 60 seats) [AVAILABLE]");
}

TEST(Resources, NotOperatorMeansCannotBeBooked) {
    Equipment ok(1, "A", "A", "", 1, Status::Available, "");
    Equipment broken(2, "B", "B", "", 1, Status::Damaged, "");
    EXPECT_FALSE(!ok);
    EXPECT_TRUE(!broken);
}

TEST(Resources, OnlyStaffCanBookLabs) {
    Lab lab(1, "CSL-101", "Programming Lab", "Block A", 60, Status::Available);
    Equipment mm(2, "MM-001", "Multimeter", "", 20, Status::Available, "");
    Student student(1, "Asha", "a@x.edu");
    Faculty faculty(2, "Meena", "m@x.edu");
    EXPECT_FALSE(lab.canBeBookedBy(student));
    EXPECT_TRUE(lab.canBeBookedBy(faculty));
    EXPECT_TRUE(mm.canBeBookedBy(student));
}

TEST(Resources, RejectsBadValues) {
    EXPECT_THROW(Equipment(1, "", "Name", "", 1, Status::Available, ""), ValidationError);
    EXPECT_THROW(Equipment(1, "X", "Name", "", 0, Status::Available, ""), ValidationError);
}

// ----------------------------------------------------------------- Tickets
TEST(Tickets, IncrementEscalatesAndStopsAtCritical) {
    Ticket t;
    t.priority = Priority::Medium;
    ++t;
    EXPECT_EQ(t.priority, Priority::High);
    Ticket old = t++;
    EXPECT_EQ(old.priority, Priority::High);
    EXPECT_EQ(t.priority, Priority::Critical);
    ++t;
    EXPECT_EQ(t.priority, Priority::Critical);
}

TEST(Tickets, PriorityQueueGivesMostUrgentThenOldest) {
    Ticket low, critical, oldHigh, newHigh;
    low.id = 1, low.priority = Priority::Low;
    critical.id = 2, critical.priority = Priority::Critical;
    oldHigh.id = 3, oldHigh.priority = Priority::High, oldHigh.reportedAt = DateTime(2026, 1, 1, 9, 0);
    newHigh.id = 4, newHigh.priority = Priority::High, newHigh.reportedAt = DateTime(2026, 1, 2, 9, 0);

    std::priority_queue<Ticket> pq;
    for (const Ticket& t : {low, newHigh, critical, oldHigh}) pq.push(t);

    std::vector<int> order;
    while (!pq.empty()) {
        order.push_back(pq.top().id);
        pq.pop();
    }
    EXPECT_EQ(order, (std::vector<int>{2, 3, 4, 1}));
}

// --------------------------------------------------------------------- CSV
TEST(Csv, SplitsLines) {
    EXPECT_EQ(splitCsvLine("a,b,c"), (std::vector<std::string>{"a", "b", "c"}));
    EXPECT_EQ(splitCsvLine("LAB,X,,1,"), (std::vector<std::string>{"LAB", "X", "", "1", ""}));
}

TEST(Csv, QuotesOnlyWhenNeeded) {
    EXPECT_EQ(csvField("plain"), "plain");
    EXPECT_EQ(csvField("a,b"), "\"a,b\"");
    EXPECT_EQ(csvField("say \"hi\""), "\"say \"\"hi\"\"\"");
}

TEST(Csv, TemplateWorksForAnyPrintableType) {
    EXPECT_EQ(csvLine(std::vector<int>{1, 2, 3}), "1,2,3");
    EXPECT_EQ(csvLine(std::vector<std::string>{"x", "y,z"}), "x,\"y,z\"");
    EXPECT_EQ(csvLine(std::vector<DateTime>{DateTime(2026, 5, 1, 8, 0)}), "2026-05-01 08:00");
}

// ------------------------------------------------------------------ Errors
TEST(Errors, CarryHttpStatusCodes) {
    EXPECT_EQ(ValidationError("x").httpStatus(), 400);
    EXPECT_EQ(LoginError("x").httpStatus(), 401);
    EXPECT_EQ(PermissionError("x").httpStatus(), 403);
    EXPECT_EQ(NotFoundError("x").httpStatus(), 404);
    EXPECT_EQ(ConflictError("x").httpStatus(), 409);
    try {
        throw ConflictError("busy");
    } catch (const AppError& e) {  // caught through the base class
        EXPECT_STREQ(e.what(), "busy");
    }
}
