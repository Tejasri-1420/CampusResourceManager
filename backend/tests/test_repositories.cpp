// backend/tests/test_repositories.cpp
// Every repository against a real (in-memory) SQLite database.
#include <gtest/gtest.h>

#include <sstream>
#include <type_traits>
#include <utility>

#include "TestDatabase.hpp"
#include "database/Transaction.hpp"
#include "exceptions/AppException.hpp"
#include "models/Faculty.hpp"
#include "models/Student.hpp"
#include "models/UserFactory.hpp"
#include "repositories/AuditLogRepository.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "repositories/NotificationRepository.hpp"
#include "repositories/UserRepository.hpp"
#include "services/ConflictDetection.hpp"
#include "services/MaintenanceQueue.hpp"

using namespace crm::models;
using namespace crm::repositories;
using crm::exceptions::BookingConflictException;
using crm::exceptions::ConstraintViolationException;
using crm::exceptions::NotFoundException;
using crm::exceptions::ValidationException;
using crm::testing::countRows;
using crm::testing::EmptyDatabaseTest;
using crm::testing::SeededDatabaseTest;

// ===================================================================== labs

TEST_F(EmptyDatabaseTest, LabCrudRoundTrip) {
    LabRepository labs(db);
    Lab lab(0, "csl-201", "AI Lab", "Block D", 30, "09:00", "17:00");
    const long long id = labs.insert(lab);
    EXPECT_GT(id, 0);
    EXPECT_EQ(lab.id(), id);  // insert() gave the object its new id

    Lab loaded = labs.getById(id);
    EXPECT_EQ(loaded.code(), "CSL-201");
    EXPECT_EQ(loaded.openTime(), "09:00");

    loaded.setCapacity(45).setActive(false);
    labs.update(loaded);
    EXPECT_EQ(labs.getById(id).capacity(), 45);
    EXPECT_FALSE(labs.getById(id).isActive());

    EXPECT_TRUE(labs.remove(id));
    EXPECT_FALSE(labs.remove(id));  // already gone
    EXPECT_FALSE(labs.findById(id).has_value());
    EXPECT_THROW(labs.getById(id), NotFoundException);
}

TEST_F(SeededDatabaseTest, LabLookupsAndConstraints) {
    LabRepository labs(db);
    EXPECT_EQ(labs.findByCode(" csl-102 ")->name(), "Networks Lab");
    EXPECT_FALSE(labs.findByCode("NOPE-1").has_value());
    EXPECT_EQ(labs.findActive().size(), 5u);

    Lab duplicate(0, "CSL-101", "Copy", "", 10);
    EXPECT_THROW(labs.insert(duplicate), ConstraintViolationException);
    EXPECT_THROW(labs.remove(3), ConstraintViolationException);  // still holds equipment

    Lab ghost(999, "GHOST-1", "Ghost", "", 10);
    EXPECT_THROW(labs.update(ghost), NotFoundException);
}

// ================================================================ equipment

TEST_F(SeededDatabaseTest, EquipmentSearchOverloads) {
    EquipmentRepository equipment(db);

    // search(long long) - by id
    ASSERT_TRUE(equipment.search(4LL).has_value());
    EXPECT_EQ(equipment.search(4LL)->assetTag(), "ARD-001");

    // search(string) - name or asset tag, case-insensitive, partial
    const auto scopes = equipment.search("OSCILLO");
    ASSERT_EQ(scopes.size(), 1u);
    EXPECT_EQ(scopes[0].name(), "Digital Oscilloscope");
    EXPECT_EQ(equipment.search("rpi-").size(), 1u);  // matches asset tag RPI-001

    // search(string, string) - within a category; "" = whole category
    EXPECT_EQ(equipment.search("", "networking").size(), 3u);
    EXPECT_EQ(equipment.search("kit", "Microcontrollers").size(), 2u);
    EXPECT_TRUE(equipment.search("kit", "AV").empty());
}

TEST_F(SeededDatabaseTest, LikeWildcardsInUserInputAreLiteral) {
    EquipmentRepository equipment(db);
    EXPECT_EQ(EquipmentRepository::likePattern("50%_off"), "%50\\%\\_off%");
    EXPECT_TRUE(equipment.search("%").empty());  // would match everything if not escaped
    EXPECT_TRUE(equipment.search("_").empty());
}

TEST_F(SeededDatabaseTest, EquipmentInsertUpdateAndLookups) {
    EquipmentRepository equipment(db);
    Equipment item(0, "drn-001", "Quadcopter Drone", "Robotics", 5, 2);
    equipment.insert(item);
    EXPECT_EQ(equipment.findByAssetTag("DRN-001")->name(), "Quadcopter Drone");

    item.changeStatus(EquipmentStatus::Damaged);
    item += 1;
    equipment.update(item);
    const Equipment reloaded = equipment.getById(item.id());
    EXPECT_EQ(reloaded.status(), EquipmentStatus::Damaged);
    EXPECT_EQ(reloaded.quantityTotal(), 3);

    EXPECT_EQ(equipment.findByLab(2).size(), 3u);
    EXPECT_FALSE(equipment.getById(14).labId().has_value());  // VR headsets in storage
    EXPECT_TRUE(equipment.remove(item.id()));                 // no bookings -> deletable
}

// ==================================================================== users

TEST_F(SeededDatabaseTest, UsersComeBackAsTheRightDerivedClass) {
    UserRepository users(db);
    const auto student = users.getById(6);
    EXPECT_EQ(student->role(), Role::Student);
    ASSERT_NE(dynamic_cast<Student*>(student.get()), nullptr);
    EXPECT_EQ(dynamic_cast<Student&>(*student).rollNumber(), "23IT001");

    const auto faculty = users.findByEmail("MEENA.IYER@campus.edu");  // case-insensitive
    ASSERT_TRUE(faculty.has_value());
    EXPECT_EQ(dynamic_cast<Faculty&>(**faculty).designation(), "Professor");

    EXPECT_EQ(users.findByRole(Role::Technician).size(), 2u);
    EXPECT_EQ(users.findAll().size(), 9u);
}

TEST_F(EmptyDatabaseTest, UserCreateWithPasswordHashAndCredentials) {
    UserRepository users(db);
    auto student = std::make_unique<Student>(0, "Nila Das", "nila@campus.edu", "IT", "23IT050", 2);
    users.create(*student, "$argon2id$v=19$fake-hash-for-test");
    EXPECT_TRUE(student->isPersisted());

    const auto credentials = users.findCredentialsByEmail("nila@campus.edu");
    ASSERT_TRUE(credentials.has_value());
    EXPECT_EQ(credentials->passwordHash, "$argon2id$v=19$fake-hash-for-test");
    EXPECT_EQ(credentials->user->fullName(), "Nila Das");
    EXPECT_FALSE(users.findCredentialsByEmail("nobody@campus.edu").has_value());

    users.updatePasswordHash(student->id(), "$argon2id$new");
    EXPECT_EQ(users.findCredentialsByEmail("nila@campus.edu")->passwordHash, "$argon2id$new");
    EXPECT_THROW(users.updatePasswordHash(999, "x"), NotFoundException);
    EXPECT_THROW(users.create(*student, ""), ValidationException);
}

TEST_F(EmptyDatabaseTest, UserInsertDisablesLoginAndUpdateSavesProfile) {
    UserRepository users(db);
    UserData data;
    data.role = Role::Technician;
    data.fullName = "Ganesh K";
    data.email = "ganesh@campus.edu";
    data.specialization = "Mechanical";
    std::unique_ptr<User> technician = createUser(data);
    users.insert(technician);
    EXPECT_EQ(users.findCredentialsByEmail("ganesh@campus.edu")->passwordHash,
              UserRepository::kLoginDisabledHash);

    technician->setFullName("Ganesh Kumar").setActive(false);
    users.update(technician);
    const auto reloaded = users.getById(technician->id());
    EXPECT_EQ(reloaded->fullName(), "Ganesh Kumar");
    EXPECT_FALSE(reloaded->isActive());

    auto duplicate = createUser(data);
    EXPECT_THROW(users.insert(duplicate), ConstraintViolationException);
}

// ================================================================= bookings

TEST_F(SeededDatabaseTest, BookingRoundTripKeepsResourceAndDecision) {
    BookingRepository bookings(db);
    const Booking lab = bookings.getById(3);
    EXPECT_EQ(lab.resourceType(), ResourceType::Lab);
    EXPECT_EQ(lab.resourceId(), 2);
    EXPECT_EQ(lab.decidedBy(), 1);

    const Booking rejected = bookings.getById(6);
    EXPECT_EQ(rejected.status(), BookingStatus::Rejected);
    EXPECT_EQ(rejected.decisionNote(), "Projector reserved for seminar");

    Booking pending = bookings.getById(2);
    pending.approve(2, "Approved for assignment");
    bookings.update(pending);
    EXPECT_EQ(bookings.getById(2).status(), BookingStatus::Approved);
    EXPECT_EQ(bookings.getById(2).decidedBy(), 2);
}

TEST_F(SeededDatabaseTest, FindActiveOverlappingUsesTheSameRulesAsTimeSlot) {
    BookingRepository bookings(db);
    // Lab 2 is booked 09:00-11:00 on 20 Nov (booking #3, approved).
    EXPECT_EQ(bookings.findActiveOverlapping(ResourceType::Lab, 2,
                  TimeSlot::parse("2026-11-20 10:00", "2026-11-20 12:00")).size(), 1u);
    EXPECT_TRUE(bookings.findActiveOverlapping(ResourceType::Lab, 2,  // back to back
                  TimeSlot::parse("2026-11-20 11:00", "2026-11-20 12:00")).empty());
    EXPECT_TRUE(bookings.findActiveOverlapping(ResourceType::Lab, 1,  // other lab
                  TimeSlot::parse("2026-11-20 10:00", "2026-11-20 12:00")).empty());
    // Equipment 3 booking #7 is CANCELLED -> ignored.
    EXPECT_TRUE(bookings.findActiveOverlapping(ResourceType::Equipment, 3,
                  TimeSlot::parse("2026-11-22 10:00", "2026-11-22 13:00")).empty());
    // Lab id 4 vs equipment id 4 are different resources.
    EXPECT_EQ(bookings.findActiveOverlapping(ResourceType::Equipment, 4,
                  TimeSlot::parse("2026-11-20 11:00", "2026-11-20 11:30")).size(), 1u);
    EXPECT_TRUE(bookings.findActiveOverlapping(ResourceType::Lab, 4,
                  TimeSlot::parse("2026-11-20 11:00", "2026-11-20 11:30")).empty());
}

TEST_F(SeededDatabaseTest, BookingQueriesByUserAndStatus) {
    BookingRepository bookings(db);
    EXPECT_EQ(bookings.findByUser(6).size(), 2u);
    EXPECT_EQ(bookings.countActiveForUser(6), 1);  // #1 approved, #7 cancelled
    EXPECT_EQ(bookings.findByStatus(BookingStatus::Pending).size(), 3u);
}

// The full Phase 4 booking flow in miniature: check + insert in ONE transaction.
TEST_F(SeededDatabaseTest, ConflictCheckAndInsertInsideATransaction) {
    BookingRepository bookings(db);
    EquipmentRepository equipment(db);
    auto book = [&](int units) {
        crm::database::Transaction tx(db);
        Booking candidate(0, 7, ResourceType::Equipment, 4, units,
                          TimeSlot::parse("2026-11-20 11:00", "2026-11-20 13:00"), "Robotics club");
        const auto overlapping = bookings.findActiveOverlapping(
            ResourceType::Equipment, 4, candidate.slot());
        crm::services::ensureNoConflict(overlapping, candidate,
                                        equipment.getById(4).quantityTotal());
        bookings.insert(candidate);
        tx.commit();
        return candidate.id();
    };
    // 25 Arduino kits; booking #1 holds 3 from 10:00-12:00.
    EXPECT_GT(book(22), 0);                          // 3 + 22 = 25: fits exactly
    EXPECT_THROW(book(1), BookingConflictException);  // now full
    EXPECT_EQ(countRows(db, "SELECT COUNT(*) FROM bookings"), 9);  // failed one rolled back
}

// ============================================================== maintenance

TEST_F(SeededDatabaseTest, MaintenanceRoundTripAndQueueFromDatabase) {
    MaintenanceRepository maintenance(db);
    const auto open = maintenance.findOpen();
    ASSERT_EQ(open.size(), 3u);

    crm::services::MaintenanceQueue queue;
    for (const auto& ticket : open) queue.push(ticket);
    EXPECT_EQ(queue.pop().id(), 2);  // the CRITICAL 3D printer ticket comes first
    EXPECT_EQ(queue.pop().id(), 1);  // then HIGH

    MaintenanceRequest ticket = maintenance.getById(4);  // ASSIGNED to technician 5
    EXPECT_EQ(ticket.technicianId(), 5);
    ticket.startWork();
    ticket.resolve("Replaced console cable", DateTime::parse("2026-11-19 10:00"));
    maintenance.update(ticket);

    const MaintenanceRequest reloaded = maintenance.getById(4);
    EXPECT_EQ(reloaded.status(), MaintenanceStatus::Resolved);
    EXPECT_EQ(reloaded.resolvedAt()->toString(), "2026-11-19 10:00");
    EXPECT_EQ(maintenance.findByTechnician(4).size(), 2u);
    EXPECT_EQ(maintenance.findByEquipment(1).size(), 1u);
}

TEST_F(SeededDatabaseTest, NewMaintenanceTicketGetsAnId) {
    MaintenanceRepository maintenance(db);
    MaintenanceRequest ticket(0, 13, 8, Priority::Medium, "PC 17 does not boot");
    maintenance.insert(ticket);
    EXPECT_TRUE(ticket.isPersisted());
    EXPECT_EQ(maintenance.findByReporter(8).size(), 1u);
}

// ============================================================ notifications

TEST_F(SeededDatabaseTest, NotificationsBelongToTheirOwner) {
    NotificationRepository notifications(db);
    EXPECT_EQ(notifications.countUnread(6), 1);
    const auto unread = notifications.findByUser(6, true);
    ASSERT_EQ(unread.size(), 1u);

    EXPECT_FALSE(notifications.markRead(unread[0].id(), 7));  // someone else's
    EXPECT_EQ(notifications.countUnread(6), 1);
    EXPECT_TRUE(notifications.markRead(unread[0].id(), 6));   // the owner
    EXPECT_EQ(notifications.countUnread(6), 0);

    Notification created(0, 6, NotificationType::System, "Welcome to the portal");
    notifications.insert(created);
    EXPECT_EQ(notifications.findByUser(6).front().message(), "Welcome to the portal");  // newest first
}

// =============================================================== audit logs

// Detection idiom: does `repo.update(entity)` compile from outside the class?
template <typename Repo, typename Entity, typename = void>
struct HasPublicUpdate : std::false_type {};
template <typename Repo, typename Entity>
struct HasPublicUpdate<Repo, Entity,
                       std::void_t<decltype(std::declval<Repo&>().update(std::declval<const Entity&>()))>>
    : std::true_type {};

template <typename Repo, typename = void>
struct HasPublicRemove : std::false_type {};
template <typename Repo>
struct HasPublicRemove<Repo, std::void_t<decltype(std::declval<Repo&>().remove(1LL))>>
    : std::true_type {};

TEST(AuditLogRepositoryTypeTest, ProtectedInheritanceHidesUpdateAndRemove) {
    static_assert(HasPublicUpdate<EquipmentRepository, Equipment>::value);
    static_assert(HasPublicRemove<EquipmentRepository>::value);
    static_assert(!HasPublicUpdate<AuditLogRepository, AuditLog>::value);
    static_assert(!HasPublicRemove<AuditLogRepository>::value);
    SUCCEED();
}

TEST_F(SeededDatabaseTest, AuditLogAppendAndRecent) {
    AuditLogRepository audit(db);
    AuditLog entry(0, 1, "EQUIPMENT_RETIRED", "equipment", 15, "End of life");
    audit.append(entry);
    EXPECT_TRUE(entry.isPersisted());

    const auto recent = audit.findRecent(3);
    ASSERT_EQ(recent.size(), 3u);
    EXPECT_EQ(recent.front().action(), "EQUIPMENT_RETIRED");
    EXPECT_EQ(audit.count(), 7u);
}

// =========================================================== generic parts

TEST_F(SeededDatabaseTest, FindAllByIdBuildsAMap) {
    LabRepository labs(db);
    const std::map<long long, Lab> byId = labs.findAllById();
    ASSERT_EQ(byId.size(), 5u);
    EXPECT_EQ(byId.at(3).code(), "ECL-201");

    UserRepository users(db);  // also works for unique_ptr<User> (move-only)
    const auto usersById = users.findAllById();
    EXPECT_EQ(usersById.at(1)->role(), Role::Admin);
}

TEST_F(SeededDatabaseTest, PagingWithNonTypeTemplateParameter) {
    EquipmentRepository equipment(db);
    const auto first = equipment.findPage<4>(1);  // Page<Equipment, 4>
    EXPECT_EQ(first.items.size(), 4u);
    EXPECT_EQ(first.totalItems, 15u);
    EXPECT_EQ(first.totalPages(), 4u);
    EXPECT_TRUE(first.hasNext());

    const auto last = equipment.findPage<4>(4);
    EXPECT_EQ(last.items.size(), 3u);
    EXPECT_FALSE(last.hasNext());

    const auto defaultSize = equipment.findPage(1);  // default PageSize = 20
    static_assert(std::decay_t<decltype(defaultSize)>::kPageSize == 20);
    EXPECT_EQ(defaultSize.items.size(), 15u);

    std::ostringstream out;
    out << first;  // friend operator<< defined inside the class template
    EXPECT_EQ(out.str(), "page 1/4 (4 of 15 items)");
    EXPECT_THROW(equipment.findPage(0), ValidationException);
}

TEST_F(SeededDatabaseTest, EachRepositoryTypeHasItsOwnStaticCounter) {
    LabRepository labs(db);
    BookingRepository bookings(db);
    const auto labQueries = Repository<Lab>::queriesExecuted();
    const auto bookingQueries = Repository<Booking>::queriesExecuted();
    labs.findAll();
    labs.count();
    EXPECT_EQ(Repository<Lab>::queriesExecuted(), labQueries + 2);
    EXPECT_EQ(Repository<Booking>::queriesExecuted(), bookingQueries);  // untouched
    bookings.findAll();
    EXPECT_EQ(Repository<Booking>::queriesExecuted(), bookingQueries + 1);
}
