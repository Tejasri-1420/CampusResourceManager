// backend/src/services/MaintenanceQueue.cpp
#include "services/MaintenanceQueue.hpp"

#include <algorithm>

#include "exceptions/AppException.hpp"

namespace crm::services {

using models::MaintenanceRequest;

void MaintenanceQueue::push(const MaintenanceRequest& request) {
    if (!request.isOpen()) {
        throw exceptions::ValidationException("Closed maintenance requests cannot be queued");
    }
    Base::push(request);
}

MaintenanceRequest MaintenanceQueue::pop() {
    if (Base::empty()) throw exceptions::NotFoundException("No open maintenance requests");
    MaintenanceRequest mostUrgent = Base::top();  // copy before removing
    Base::pop();
    return mostUrgent;
}

std::vector<MaintenanceRequest> MaintenanceQueue::inPriorityOrder() const {
    std::vector<MaintenanceRequest> items(c);  // `c`: protected member of priority_queue
    std::sort(items.begin(), items.end(),
              [](const MaintenanceRequest& a, const MaintenanceRequest& b) {
                  return a.isMoreUrgentThan(b);
              });
    return items;
}

}  // namespace crm::services
