#include "ReportService.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "Csv.hpp"

namespace labops {

std::map<std::string, int> ReportService::summary() const {
    std::map<std::string, int> counts;  // std::map keeps its keys sorted
    counts["resources"] = resources_.countWhere("status != 'RETIRED'");
    counts["available"] = resources_.countWhere("status = 'AVAILABLE'");
    counts["damaged"] = resources_.countWhere("status = 'DAMAGED'");
    counts["pendingBookings"] = bookings_.countWhere("status = 'PENDING'");
    counts["openTickets"] = tickets_.countWhere("status != 'RESOLVED'");
    return counts;
}

std::string ReportService::resourcesCsv() const {
    std::string csv = "id,kind,code,name,location,units,status\n";
    for (const auto& r : resources_.findAll()) {
        csv += csvLine(std::vector<std::string>{std::to_string(r->id()), r->kind(), r->code(), r->name(),
                                                r->location(), std::to_string(r->units()),
                                                statusToString(r->status())}) + "\n";
    }
    return csv;
}

std::string ReportService::bookingsCsv() const {
    std::string csv = "id,user,resource,quantity,start,end,status,purpose\n";
    for (const Booking& b : bookings_.findAll("start_time")) {
        csv += csvLine(std::vector<std::string>{std::to_string(b.id), b.userName, b.resourceName,
                                                std::to_string(b.quantity), b.start.toString(), b.end.toString(),
                                                bookingStatusToString(b.status), b.purpose}) + "\n";
    }
    return csv;
}

std::string ReportService::summaryText() const {
    // Unit V: formatted output. left/setw line up the columns.
    std::ostringstream out;
    out << "LabOps summary report - " << DateTime::now() << "\n\n";
    out << std::left << std::setw(10) << "Code" << std::setw(26) << "Name" << std::setw(11) << "Status"
        << std::right << std::setw(9) << "Bookings" << "\n";
    out << std::string(56, '-') << "\n";
    for (const auto& r : resources_.findAll("code")) {
        int count = bookings_.countWhere("resource_id = ? AND status = 'APPROVED'", {std::to_string(r->id())});
        out << std::left << std::setw(10) << r->code() << std::setw(26) << r->name().substr(0, 25)
            << std::setw(11) << statusToString(r->status()) << std::right << std::setw(9) << count << "\n";
    }
    out << "\n";
    for (const auto& item : summary()) out << std::left << std::setw(16) << item.first << item.second << "\n";
    return out.str();
}

ReportFile ReportService::exportReport(const User& admin, const std::string& name) const {
    if (!admin.canManage()) throw PermissionError("Only an administrator can download reports");

    ReportFile report{name, ""};
    if (name == "resources.csv") report.content = resourcesCsv();
    else if (name == "bookings.csv") report.content = bookingsCsv();
    else if (name == "summary.txt") report.content = summaryText();
    else throw NotFoundError("Unknown report: " + name);

    std::filesystem::create_directories(folder_);
    std::ofstream file(folder_ + "/" + name);
    file << report.content;  // a copy stays on the server
    return report;
}

}  // namespace labops
