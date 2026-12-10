#pragma once
// LabOps holds every part of the application (composition, Unit I).
//
// Members are created in the order they are declared: the database first,
// then the repositories that use it, then the services that use those.
#include <string>

#include "AuthService.hpp"
#include "BookingService.hpp"
#include "InventoryService.hpp"
#include "MaintenanceService.hpp"
#include "ReportService.hpp"

namespace labops {

struct LabOps {
    // projectFolder contains database/schema.sql and database/resources.csv.
    // dataFolder is where exported reports are saved.
    LabOps(const std::string& databasePath, const std::string& projectFolder, const std::string& dataFolder);

    // On the first run: creates demo accounts and loads database/resources.csv.
    // Returns false if there were already users.
    bool addDemoDataIfEmpty(const std::string& password);

    std::string projectFolder;
    Database db;
    UserRepository users;
    ResourceRepository resources;
    BookingRepository bookings;
    TicketRepository tickets;
    AuthService auth;
    BookingService booking;
    MaintenanceService maintenance;
    InventoryService inventory;
    ReportService reports;
};

}  // namespace labops
