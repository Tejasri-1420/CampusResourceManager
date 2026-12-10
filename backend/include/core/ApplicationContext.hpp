// backend/include/core/ApplicationContext.hpp
//
// The "composition root": the ONE place where all long-lived objects are
// created and wired together. It OWNS every repository and service (they
// are members, so they live exactly as long as the context). Routes and
// tests receive a reference to it.
//
// This is COMPOSITION ("has-a"), not inheritance ("is-a"):
// ApplicationContext HAS a UserRepository; it is not one.
//
// Member order matters: C++ constructs members in the order they are
// DECLARED, so the repositories, hasher and throttle are declared before
// the services that receive references to them.
#pragma once

#include <chrono>

#include "database/Database.hpp"
#include "repositories/AuditLogRepository.hpp"
#include "repositories/BookingRepository.hpp"
#include "repositories/EquipmentRepository.hpp"
#include "repositories/LabRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "repositories/NotificationRepository.hpp"
#include "repositories/SessionRepository.hpp"
#include "repositories/UserRepository.hpp"
#include "security/LoginThrottle.hpp"
#include "security/PasswordHasher.hpp"
#include "services/AuditTrail.hpp"
#include "services/AuthenticationService.hpp"
#include "services/BookingService.hpp"
#include "services/InventoryService.hpp"
#include "services/LabService.hpp"
#include "services/MaintenanceService.hpp"
#include "services/NotificationService.hpp"
#include "services/ReportService.hpp"

namespace crm::core {

struct SecuritySettings {
    security::PasswordHasher::Strength hashStrength = security::PasswordHasher::Strength::Interactive;
    std::chrono::hours sessionLifetime{8};
    int maxFailedLogins = 5;
    std::chrono::minutes lockout{15};
};

class ApplicationContext {
public:
    ApplicationContext(database::Database& database, const SecuritySettings& settings);

    ApplicationContext(const ApplicationContext&) = delete;
    ApplicationContext& operator=(const ApplicationContext&) = delete;

    database::Database& db;

    // ---- data access
    repositories::UserRepository users;
    repositories::SessionRepository sessions;
    repositories::LabRepository labs;
    repositories::EquipmentRepository equipment;
    repositories::BookingRepository bookings;
    repositories::MaintenanceRepository maintenance;
    repositories::NotificationRepository notifications;
    repositories::AuditLogRepository audit;

    // ---- security
    security::PasswordHasher hasher;
    security::LoginThrottle loginThrottle;

    // ---- business logic (shared helpers first: the services below use them)
    services::AuditTrail auditTrail;
    services::NotificationService notificationService;
    services::AuthenticationService auth;
    services::InventoryService inventoryService;
    services::LabService labService;
    services::BookingService bookingService;
    services::MaintenanceService maintenanceService;
    services::ReportService reportService;
};

}  // namespace crm::core
