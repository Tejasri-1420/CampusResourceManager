#include "InventoryService.hpp"

#include <fstream>
#include <iostream>

#include "Csv.hpp"

namespace labops {

std::vector<std::shared_ptr<Resource>> InventoryService::list() const { return resources_.findAll("kind DESC, name"); }

std::shared_ptr<Resource> InventoryService::save(const User& admin, const Resource& resource) {
    if (!admin.canManage()) throw PermissionError("Only an administrator can add equipment or labs");
    return resources_.findById(resources_.add(resource));
}

std::shared_ptr<Resource> InventoryService::add(const User& admin, const Equipment& equipment) {
    return save(admin, equipment);
}

std::shared_ptr<Resource> InventoryService::add(const User& admin, const Lab& lab) {
    if (lab.seats() < 1) throw ValidationError("A lab needs at least 1 seat");
    return save(admin, lab);
}

int InventoryService::importCsv(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);

    std::string line;
    std::getline(file, line);  // skip the header line
    int lineNumber = 1, added = 0;
    try {
        while (std::getline(file, line)) {
            ++lineNumber;
            if (!line.empty() && line.back() == '\r') line.pop_back();  // file saved on Windows
            if (line.empty()) continue;

            // kind,code,name,location,category,units,seats
            std::vector<std::string> f = splitCsvLine(line);
            if (f.size() != 7) throw ValidationError("expected 7 values");
            if (f[0] == "LAB") {
                resources_.add(Lab(0, f[1], f[2], f[3], toInt(f[6]), Status::Available));
            } else {
                resources_.add(Equipment(0, f[1], f[2], f[3], toInt(f[5]), Status::Available, f[4]));
            }
            ++added;
        }
    } catch (const std::exception& e) {
        std::cerr << "Import stopped at line " << lineNumber << " of " << path << ": " << e.what() << "\n";
        throw;  // rethrow the same exception to our caller (Unit V)
    }
    return added;
}

}  // namespace labops
