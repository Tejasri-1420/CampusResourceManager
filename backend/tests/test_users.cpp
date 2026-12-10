// backend/tests/test_users.cpp
#include <gtest/gtest.h>

#include <memory>
#include <sstream>
#include <vector>

#include "exceptions/AppException.hpp"
#include "models/Admin.hpp"
#include "models/Faculty.hpp"
#include "models/Student.hpp"
#include "models/Technician.hpp"
#include "models/UserFactory.hpp"

using namespace crm::models;
using crm::exceptions::UnauthorizedAccessException;
using crm::exceptions::ValidationException;

namespace {

UserData studentData() {
    UserData data;
    data.id = 1;
    data.role = Role::Student;
    data.fullName = "Asha Raman";
    data.email = "asha@college.edu";
    data.department = "IT";
    data.rollNumber = "23it001";
    data.yearOfStudy = 2;
    return data;
}

UserData dataFor(Role role, long long id) {
    UserData data = studentData();
    data.role = role;
    data.id = id;
    data.email = "user" + std::to_string(id) + "@college.edu";
    data.designation = "Assistant Professor";
    data.specialization = "Electronics";
    return data;
}

}  // namespace

TEST(UserFactoryTest, CreatesTheCorrectDerivedClassForEachRole) {
    EXPECT_EQ(createUser(dataFor(Role::Student, 1))->role(), Role::Student);
    EXPECT_EQ(createUser(dataFor(Role::Faculty, 2))->role(), Role::Faculty);
    EXPECT_EQ(createUser(dataFor(Role::Technician, 3))->role(), Role::Technician);
    EXPECT_EQ(createUser(dataFor(Role::Admin, 4))->role(), Role::Admin);

    // dynamic_cast proves the real object type behind the User pointer.
    const std::unique_ptr<User> user = createUser(dataFor(Role::Faculty, 2));
    EXPECT_NE(dynamic_cast<Faculty*>(user.get()), nullptr);
    EXPECT_EQ(dynamic_cast<Student*>(user.get()), nullptr);
}

TEST(UserPolymorphismTest, VirtualFunctionsDispatchToTheRealRole) {
    std::vector<std::unique_ptr<User>> users;
    users.push_back(createUser(dataFor(Role::Student, 1)));
    users.push_back(createUser(dataFor(Role::Faculty, 2)));
    users.push_back(createUser(dataFor(Role::Technician, 3)));
    users.push_back(createUser(dataFor(Role::Admin, 4)));

    // Same call on User&, four different results - runtime polymorphism.
    EXPECT_EQ(users[0]->dashboardWidgets().front(), "available-equipment");
    EXPECT_EQ(users[1]->dashboardWidgets().front(), "pending-approvals");
    EXPECT_EQ(users[2]->dashboardWidgets().front(), "maintenance-queue");
    EXPECT_EQ(users[3]->dashboardWidgets().front(), "system-summary");

    EXPECT_EQ(users[0]->maxActiveBookings(), Student::kMaxActiveBookings);
    EXPECT_EQ(users[1]->maxActiveBookings(), Faculty::kMaxActiveBookings);
    EXPECT_EQ(users[2]->maxActiveBookings(), 0);  // Technician uses the base default
    EXPECT_EQ(users[3]->maxActiveBookings(), Admin::kMaxActiveBookings);
}

TEST(UserPermissionsTest, EachRoleHasExactlyTheExpectedRights) {
    const auto student = createUser(dataFor(Role::Student, 1));
    const auto faculty = createUser(dataFor(Role::Faculty, 2));
    const auto technician = createUser(dataFor(Role::Technician, 3));
    const auto admin = createUser(dataFor(Role::Admin, 4));

    EXPECT_TRUE(student->can(Permission::CreateEquipmentBooking));
    EXPECT_FALSE(student->can(Permission::ApproveBookings));
    EXPECT_FALSE(student->can(Permission::ReserveLab));
    EXPECT_FALSE(student->can(Permission::ManageEquipment));

    EXPECT_TRUE(faculty->can(Permission::ApproveBookings));
    EXPECT_TRUE(faculty->can(Permission::ReserveLab));
    EXPECT_FALSE(faculty->can(Permission::ManageUsers));

    EXPECT_TRUE(technician->can(Permission::ManageMaintenance));
    EXPECT_FALSE(technician->can(Permission::CreateEquipmentBooking));
    EXPECT_FALSE(technician->can(Permission::ApproveBookings));

    for (Permission permission : allPermissions()) {
        EXPECT_TRUE(admin->can(permission)) << toString(permission);
    }
}

TEST(UserPermissionsTest, RequireThrowsForbiddenWithStatus403) {
    const auto student = createUser(dataFor(Role::Student, 1));
    EXPECT_NO_THROW(student->require(Permission::ViewEquipment));
    try {
        student->require(Permission::ApproveBookings);
        FAIL() << "expected UnauthorizedAccessException";
    } catch (const UnauthorizedAccessException& error) {
        EXPECT_EQ(error.httpStatus(), 403);
        EXPECT_NE(std::string(error.what()).find("APPROVE_BOOKINGS"), std::string::npos);
    }
}

TEST(UserPermissionsTest, DeactivatedAccountsLoseEveryPermission) {
    auto admin = createUser(dataFor(Role::Admin, 4));
    admin->setActive(false);
    EXPECT_FALSE(admin->can(Permission::ViewLabs));
    EXPECT_THROW(admin->require(Permission::ViewLabs), UnauthorizedAccessException);
}

TEST(UserValidationTest, RejectsInvalidCommonFields) {
    UserData data = studentData();
    data.fullName = "   ";
    EXPECT_THROW(createUser(data), ValidationException);

    for (const char* email : {"", "no-at-sign", "@college.edu", "a@b", "a@@b.com", "a b@c.com", "a@b."}) {
        data = studentData();
        data.email = email;
        EXPECT_THROW(createUser(data), ValidationException) << "email: '" << email << "'";
    }
}

TEST(UserValidationTest, RejectsInvalidStudentFields) {
    UserData data = studentData();
    data.rollNumber = "";
    EXPECT_THROW(createUser(data), ValidationException);

    data = studentData();
    data.yearOfStudy = 0;
    EXPECT_THROW(createUser(data), ValidationException);
    data.yearOfStudy = Student::kMaxYearOfStudy + 1;
    EXPECT_THROW(createUser(data), ValidationException);
}

TEST(UserValidationTest, NormalisesEmailNameAndRollNumber) {
    UserData data = studentData();
    data.email = "  Asha@College.EDU ";
    data.fullName = "  Asha Raman  ";
    const auto user = createUser(data);
    EXPECT_EQ(user->email(), "asha@college.edu");
    EXPECT_EQ(user->fullName(), "Asha Raman");
    EXPECT_EQ(dynamic_cast<Student&>(*user).rollNumber(), "23IT001");
}

TEST(UserLifetimeTest, StaticCounterTracksConstructorsAndDestructors) {
    const int before = User::liveObjects();
    {
        auto first = createUser(dataFor(Role::Student, 1));
        auto second = createUser(dataFor(Role::Admin, 2));
        EXPECT_EQ(User::liveObjects(), before + 2);
    }  // unique_ptrs go out of scope -> virtual destructors run -> count drops
    EXPECT_EQ(User::liveObjects(), before);
}

TEST(UserLifetimeTest, FailedConstructionDoesNotChangeTheCounter) {
    const int before = User::liveObjects();
    UserData badEmail = studentData();
    badEmail.email = "broken";
    EXPECT_THROW(createUser(badEmail), ValidationException);  // base ctor throws

    UserData badYear = studentData();
    badYear.yearOfStudy = 9;
    EXPECT_THROW(createUser(badYear), ValidationException);  // derived ctor throws
    EXPECT_EQ(User::liveObjects(), before);
}

TEST(UserStreamTest, InsertionOperatorIncludesRoleSpecificFields) {
    const auto student = createUser(studentData());
    std::ostringstream out;
    out << *student;  // operator<<(ostream&, const User&) -> virtual printDetails
    EXPECT_EQ(out.str(), "STUDENT#1 Asha Raman <asha@college.edu>, dept=IT, roll=23IT001, year=2");

    const auto technician = createUser(dataFor(Role::Technician, 3));
    std::ostringstream techOut;
    techOut << *technician;
    EXPECT_NE(techOut.str().find("specialization=Electronics"), std::string::npos);
}

TEST(UserSettersTest, SettersChainThroughThisPointer) {
    auto user = createUser(dataFor(Role::Faculty, 2));
    user->setFullName("Dr. Meena Iyer").setDepartment(" CSE ").setActive(true);
    EXPECT_EQ(user->fullName(), "Dr. Meena Iyer");
    EXPECT_EQ(user->department(), "CSE");
    EXPECT_THROW(user->setFullName(""), ValidationException);
}

TEST(UserSettersTest, IsSameUserComparesAddressOrId) {
    const auto a = createUser(dataFor(Role::Student, 7));
    const auto b = createUser(dataFor(Role::Student, 7));
    const auto c = createUser(dataFor(Role::Student, 8));
    EXPECT_TRUE(a->isSameUser(*a));
    EXPECT_TRUE(a->isSameUser(*b));
    EXPECT_FALSE(a->isSameUser(*c));
}

TEST(UserFactoryTest, ToUserDataRoundTripsRoleSpecificFields) {
    for (Role role : {Role::Student, Role::Faculty, Role::Technician, Role::Admin}) {
        const auto original = createUser(dataFor(role, 5));
        const UserData data = toUserData(*original);
        const auto copy = createUser(data);
        std::ostringstream a, b;
        a << *original;
        b << *copy;
        EXPECT_EQ(a.str(), b.str()) << toString(role);
    }
    const UserData facultyData = toUserData(*createUser(dataFor(Role::Faculty, 2)));
    EXPECT_EQ(facultyData.designation, "Assistant Professor");
    EXPECT_TRUE(facultyData.rollNumber.empty());
}
