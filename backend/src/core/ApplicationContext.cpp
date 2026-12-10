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
      auth(users, sessions, audit, hasher, loginThrottle, settings.sessionLifetime) {}

}  // namespace crm::core
