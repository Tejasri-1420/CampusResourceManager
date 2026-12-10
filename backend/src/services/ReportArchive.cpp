// backend/src/services/ReportArchive.cpp
#include "services/ReportArchive.hpp"

#include <fstream>
#include <stdexcept>

namespace crm::services {

namespace fs = std::filesystem;

fs::path ReportArchive::save(const ExportedReport& report) const {
    // Only the file NAME is taken from the report, never a path, so a name
    // like "../../x" can't escape the archive folder.
    const fs::path target = directory_ / fs::u8path(report.fileName).filename();
    fs::create_directories(directory_);

    std::ofstream out;
    out.exceptions(std::ios::failbit | std::ios::badbit);
    try {
        // binary: write the bytes exactly as they are (no \n -> \r\n changes on Windows)
        out.open(target, std::ios::out | std::ios::binary | std::ios::trunc);
        out << report.content;
        out.close();
    } catch (const std::ios_base::failure&) {
        throw std::runtime_error("Could not save report to " + target.u8string());
    }
    return target;
}

}  // namespace crm::services
