#pragma once
// Dashboard numbers and downloadable reports.
#include <map>
#include <string>
#include <utility>

#include "Repositories.hpp"

namespace labops {

struct ReportFile {
    std::string fileName;  // e.g. "bookings.csv"
    std::string content;
};

class ReportService {
public:
    ReportService(ResourceRepository& resources, BookingRepository& bookings, TicketRepository& tickets,
                  std::string reportsFolder)
        : resources_(resources), bookings_(bookings), tickets_(tickets), folder_(std::move(reportsFolder)) {}

    // Counts shown on the dashboard, e.g. {"openTickets", 3}
    std::map<std::string, int> summary() const;

    // name is "resources.csv", "bookings.csv" or "summary.txt". Admins only.
    // A copy is also saved in the reports folder (Unit V: file output).
    ReportFile exportReport(const User& admin, const std::string& name) const;

private:
    std::string resourcesCsv() const;
    std::string bookingsCsv() const;
    std::string summaryText() const;

    ResourceRepository& resources_;
    BookingRepository& bookings_;
    TicketRepository& tickets_;
    std::string folder_;
};

}  // namespace labops
