#include "LabOps.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace labops {

static std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    std::stringstream text;
    text << file.rdbuf();  // read the whole file at once
    return text.str();
}

LabOps::LabOps(const std::string& databasePath, const std::string& folder, const std::string& dataFolder)
    : projectFolder(folder),
      db(databasePath),
      users(db),
      resources(db),
      bookings(db),
      tickets(db),
      auth(users),
      booking(resources, bookings),
      maintenance(resources, tickets),
      inventory(resources),
      reports(resources, bookings, tickets, dataFolder + "/reports") {
    db.runScript(readFile(projectFolder + "/database/schema.sql"));
}

bool LabOps::addDemoDataIfEmpty(const std::string& password) {
    if (users.countWhere("1 = 1") > 0) return false;

    std::string hash = AuthService::hashPassword(password);  // same demo password for everyone
    users.add("Lakshmi Narayanan", "admin@campus.edu", Role::Admin, hash);
    users.add("Dr. Meena Iyer", "meena@campus.edu", Role::Faculty, hash);
    users.add("Suresh Babu", "suresh@campus.edu", Role::Technician, hash);
    users.add("Asha Raman", "asha@campus.edu", Role::Student, hash);
    users.add("Karthik S", "karthik@campus.edu", Role::Student, hash);

    inventory.importCsv(projectFolder + "/database/resources.csv");
    return true;
}

}  // namespace labops
