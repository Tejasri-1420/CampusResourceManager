// backend/include/services/MaintenanceQueue.hpp
//
// Open maintenance tickets, always handed out most-urgent-first:
// CRITICAL > HIGH > MEDIUM > LOW, and within one priority the oldest first.
//
// DATA STRUCTURE: std::priority_queue is a BINARY HEAP stored in a vector.
// The most urgent item is always at the top.
//   push()  O(log n)   - the new item "bubbles up" to its place
//   top()   O(1)       - just reads the first element
//   pop()   O(log n)   - the last item moves to the top and "sinks down"
//   inPriorityOrder()  O(n log n) - copies and sorts, for display only
// A sorted vector would make push O(n); an unsorted one would make finding
// the most urgent item O(n). The heap is fast for both.
//
// PRIVATE INHERITANCE ("implemented in terms of", not "is a"):
// MaintenanceQueue is built ON a priority_queue, but outside code cannot
// treat it as one. Only the functions we choose are made public with
// `using`, and our own push() validates before adding. Private inheritance
// (unlike holding a priority_queue member) also lets us read the heap's
// protected member `c` (its underlying vector) in inPriorityOrder().
#pragma once

#include <queue>
#include <vector>

#include "models/MaintenanceRequest.hpp"

namespace crm::services {

// Comparison object for the heap: "a has LOWER priority than b".
// priority_queue keeps the element that is "largest" by this rule on top.
struct LessUrgent {
    bool operator()(const models::MaintenanceRequest& a,
                    const models::MaintenanceRequest& b) const noexcept {
        return b.isMoreUrgentThan(a);
    }
};

class MaintenanceQueue
    : private std::priority_queue<models::MaintenanceRequest,
                                  std::vector<models::MaintenanceRequest>, LessUrgent> {
    using Base = std::priority_queue<models::MaintenanceRequest,
                                     std::vector<models::MaintenanceRequest>, LessUrgent>;

public:
    // Re-publish selected base-class functions unchanged.
    using Base::empty;
    using Base::size;
    using Base::top;

    // Only OPEN / ASSIGNED / IN_PROGRESS tickets may enter the queue.
    void push(const models::MaintenanceRequest& request);

    // Removes AND returns the most urgent ticket (std::priority_queue::pop
    // returns nothing). Throws NotFoundException if the queue is empty.
    models::MaintenanceRequest pop();

    // All tickets, most urgent first, without changing the queue.
    std::vector<models::MaintenanceRequest> inPriorityOrder() const;
};

}  // namespace crm::services
