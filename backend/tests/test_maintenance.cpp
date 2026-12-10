// backend/tests/test_maintenance.cpp
#include <gtest/gtest.h>

#include <sstream>

#include "exceptions/AppException.hpp"
#include "models/MaintenanceRequest.hpp"
#include "services/MaintenanceQueue.hpp"

using namespace crm::models;
using crm::exceptions::InvalidStateTransitionException;
using crm::exceptions::NotFoundException;
using crm::exceptions::ValidationException;
using crm::services::MaintenanceQueue;

namespace {
MaintenanceRequest ticket(long long id, Priority priority, const char* reportedAt = "2026-11-18 09:00",
                          MaintenanceStatus status = MaintenanceStatus::Open) {
    return MaintenanceRequest(id, 7, 3, priority, "Screen flickers", status,
                              DateTime::parse(reportedAt));
}
const DateTime kLater = DateTime::parse("2026-11-18 15:00");
}  // namespace

TEST(MaintenanceRequestTest, ValidatesFields) {
    EXPECT_THROW(MaintenanceRequest(0, 0, 3, Priority::Low, "x"), ValidationException);
    EXPECT_THROW(MaintenanceRequest(0, 7, 0, Priority::Low, "x"), ValidationException);
    EXPECT_THROW(MaintenanceRequest(0, 7, 3, Priority::Low, "   "), ValidationException);
}

TEST(MaintenanceRequestTest, FullRepairLifecycle) {
    MaintenanceRequest request = ticket(1, Priority::High);
    EXPECT_THROW(request.startWork(), InvalidStateTransitionException);  // not assigned yet
    EXPECT_THROW(request.resolve("fixed", kLater), InvalidStateTransitionException);

    request.assignTo(42);
    EXPECT_EQ(request.status(), MaintenanceStatus::Assigned);
    EXPECT_EQ(request.technicianId(), 42);

    request.startWork();
    EXPECT_THROW(request.resolve("  ", kLater), ValidationException);
    EXPECT_THROW(request.resolve("fixed", DateTime::parse("2026-11-17 09:00")), ValidationException);
    request.resolve("Replaced the display cable", kLater);

    EXPECT_EQ(request.status(), MaintenanceStatus::Resolved);
    EXPECT_FALSE(request.isOpen());
    EXPECT_EQ(request.resolvedAt(), kLater);
    EXPECT_THROW(request.assignTo(43), InvalidStateTransitionException);
}

TEST(MaintenanceRequestTest, CanBeMarkedUnrepairable) {
    MaintenanceRequest request = ticket(1, Priority::Medium);
    request.assignTo(42);
    request.markUnrepairable("Board burnt, no spare parts", kLater);
    EXPECT_EQ(request.status(), MaintenanceStatus::Unrepairable);
}

TEST(MaintenanceRequestTest, PrefixIncrementEscalatesAndStopsAtCritical) {
    MaintenanceRequest request = ticket(1, Priority::Medium);
    ++request;
    EXPECT_EQ(request.priority(), Priority::High);
    ++(++request);  // prefix returns a reference, so it can be applied twice
    EXPECT_EQ(request.priority(), Priority::Critical);
}

TEST(MaintenanceRequestTest, PostfixIncrementReturnsTheOldValue) {
    MaintenanceRequest request = ticket(1, Priority::Low);
    const MaintenanceRequest before = request++;
    EXPECT_EQ(before.priority(), Priority::Low);
    EXPECT_EQ(request.priority(), Priority::Medium);
}

TEST(MaintenanceRequestTest, ClosedTicketsCannotBeEscalated) {
    MaintenanceRequest request = ticket(1, Priority::Low);
    request.assignTo(42);
    request.resolve("done", kLater);
    EXPECT_THROW(++request, InvalidStateTransitionException);
}

TEST(MaintenanceRequestTest, StreamInsertion) {
    std::ostringstream out;
    out << ticket(4, Priority::High);
    EXPECT_EQ(out.str(), "Ticket#4 [HIGH] equipment#7 OPEN: Screen flickers");
}

TEST(MaintenanceQueueTest, MostUrgentComesOutFirst) {
    MaintenanceQueue queue;
    queue.push(ticket(1, Priority::Low, "2026-11-18 08:00"));
    queue.push(ticket(2, Priority::Critical, "2026-11-18 12:00"));
    queue.push(ticket(3, Priority::High, "2026-11-18 10:00"));
    queue.push(ticket(4, Priority::High, "2026-11-18 09:00"));  // older HIGH beats newer HIGH
    queue.push(ticket(5, Priority::Medium, "2026-11-18 07:00"));
    ASSERT_EQ(queue.size(), 5u);
    EXPECT_EQ(queue.top().id(), 2);

    std::vector<long long> order;
    while (!queue.empty()) order.push_back(queue.pop().id());
    EXPECT_EQ(order, (std::vector<long long>{2, 4, 3, 5, 1}));
}

TEST(MaintenanceQueueTest, InPriorityOrderDoesNotChangeTheQueue) {
    MaintenanceQueue queue;
    queue.push(ticket(1, Priority::Low));
    queue.push(ticket(2, Priority::Critical));
    const auto snapshot = queue.inPriorityOrder();
    ASSERT_EQ(snapshot.size(), 2u);
    EXPECT_EQ(snapshot.front().id(), 2);
    EXPECT_EQ(queue.size(), 2u);
}

TEST(MaintenanceQueueTest, RejectsClosedTicketsAndEmptyPop) {
    MaintenanceQueue queue;
    EXPECT_THROW(queue.pop(), NotFoundException);
    EXPECT_THROW(queue.push(ticket(1, Priority::High, "2026-11-18 09:00",
                                   MaintenanceStatus::Resolved)),
                 ValidationException);
    EXPECT_TRUE(queue.empty());
}

TEST(MaintenanceQueueTest, HandlesManyTickets) {
    MaintenanceQueue queue;
    const Priority priorities[] = {Priority::Low, Priority::Medium, Priority::High, Priority::Critical};
    for (int i = 1; i <= 400; ++i) {
        queue.push(MaintenanceRequest(i, 7, 3, priorities[i % 4], "issue", MaintenanceStatus::Open,
                                      DateTime::parse("2026-11-18 00:00") + i));
    }
    Priority previous = Priority::Critical;
    while (!queue.empty()) {
        const Priority current = queue.pop().priority();
        ASSERT_LE(current, previous);  // never goes back UP in priority
        previous = current;
    }
}
