// backend/src/core/ApplicationContext.cpp
#include "core/ApplicationContext.hpp"

namespace crm::core {

ApplicationContext::ApplicationContext(database::Database& database, const SecuritySettings& settings)
    : db(database),
      users(database),
      sessions(database),
      labs(database),
      equipment(database),
      bookings(database),
      maintenance(database),
      notifications(database),
      audit(database),
      hasher(settings.hashStrength),
      loginThrottle(settings.maxFailedLogins, settings.lockout, settings.lockout),
      auditTrail(audit),
      notificationService(notifications),
      auth(users, sessions, audit, hasher, loginThrottle, settings.sessionLifetime),
      inventoryService(equipment, labs, bookings, auditTrail),
      labService(labs, bookings, auditTrail),
      bookingService(database, bookings, equipment, labs, notificationService, auditTrail),
      maintenanceService(database, maintenance, equipment, users, notificationService, auditTrail),
      reportService(labs, equipment, bookings, maintenance, users, audit) {}

}  // namespace crm::core
