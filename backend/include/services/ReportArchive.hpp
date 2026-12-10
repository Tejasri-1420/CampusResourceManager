// backend/include/services/ReportArchive.hpp
//
// Keeps a copy of every exported report on the server's disk
// (data/reports/ by default), written with std::ofstream. Useful as a record
// of what was exported and when, alongside the audit-log entry.
#pragma once

#include <filesystem>
#include <string>

namespace crm::services {

struct ExportedReport {
    std::string fileName;     // "inventory-20261210-1805.csv"
    std::string contentType;  // "text/csv; charset=utf-8"
    std::string content;
};

class ReportArchive {
public:
    explicit ReportArchive(std::filesystem::path directory) : directory_(std::move(directory)) {}

    // Writes the file (creating the folder) and returns its full path.
    // Throws std::runtime_error if it cannot be written.
    std::filesystem::path save(const ExportedReport& report) const;

    const std::filesystem::path& directory() const noexcept { return directory_; }

private:
    std::filesystem::path directory_;
};

}  // namespace crm::services
