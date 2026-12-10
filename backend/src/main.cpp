// LabOps - Campus Resource & Lab Operations Manager
// Starts the web server. Open http://localhost:8080 in a browser.
//
// Optional environment variables:
//   LABOPS_PORT   port number (default 8080)
//   LABOPS_DATA   folder for the database file and reports (default <project>/data)
#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "Server.hpp"

int main() {
    using namespace labops;
    try {
        // LABOPS_SOURCE_DIR is set by CMake: the folder this project is in
        std::string project = LABOPS_SOURCE_DIR;
        std::string data = std::getenv("LABOPS_DATA") ? std::getenv("LABOPS_DATA") : project + "/data";
        int port = std::getenv("LABOPS_PORT") ? toInt(std::getenv("LABOPS_PORT")) : 8080;

        std::filesystem::create_directories(data);
        LabOps app(data + "/labops.db", project, data);
        if (app.addDemoDataIfEmpty("Campus2026")) {
            std::cout << "First run: created demo accounts (password Campus2026) and loaded the equipment list.\n";
        }

        std::cout << "LabOps is running. Open http://localhost:" << port << " (Ctrl+C to stop)\n";
        runServer(app, project + "/frontend", port);
    } catch (const std::exception& e) {
        std::cerr << "LabOps could not start: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
