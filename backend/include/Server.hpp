#pragma once
// The web server: connects URLs like POST /api/bookings to our services.
#include <string>

#include "LabOps.hpp"

namespace labops {

// Starts the server and keeps running until the program is stopped (Ctrl+C).
void runServer(LabOps& app, const std::string& frontendFolder, int port);

}  // namespace labops
