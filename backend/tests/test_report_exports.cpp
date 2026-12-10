// backend/tests/test_report_exports.cpp
// Phase 6: usage / maintenance / inventory reports, the ReportWriter
// hierarchy (CSV + aligned text), the archive on disk, and the endpoints.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "TestApi.hpp"
#include "exceptions/AppException.hpp"
#include "services/ReportArchive.hpp"
#include "services/ReportWriter.hpp"

using namespace crm::models;
using namespace crm::services;
using crm::exceptions::UnauthorizedAccessException;
using crm::exceptions::ValidationException;
using crm::testing::ContextTest;
namespace fs = std::filesystem;

namespace {
const DateTime kFrom = DateTime::parse("2026-11-10 00:00");
const DateTime kTo = DateTime::parse("2026-11-25 00:00");

ReportTable sampleTable() {
    ReportTable table;
    table.title = "Sample";
    table.headers = {"Name", "Units"};
    table.numeric = {false, true};
    table.rows = {{"Oscilloscope", "6"}, {"Arduino, Uno \"R3\"", "25"}, {"=SUM(A1)", "1"}};
    return table;
}
}  // namespace

// ----------------------------------------------------------------- writers

TEST(ReportWriterTest, FactoryPicksTheSubclassAtRuntime) {
    const auto csv = ReportWriter::forFormat("CSV");
    const auto text = ReportWriter::forFormat("txt");
    EXPECT_NE(dynamic_cast<CsvReportWriter*>(csv.get()), nullptr);
    EXPECT_NE(dynamic_cast<TextReportWriter*>(text.get()), nullptr);
    EXPECT_EQ(csv->extension(), "csv");
    EXPECT_EQ(text->contentType(), "text/plain; charset=utf-8");
    EXPECT_THROW(ReportWriter::forFormat("pdf"), ValidationException);
}

TEST(ReportWriterTest, CsvQuotesAndNeutralisesFormulas) {
    std::ostringstream out;
    const std::unique_ptr<ReportWriter> writer = ReportWriter::forFormat("csv");
    writer->write(sampleTable(), out);  // virtual call through the base class
    EXPECT_EQ(out.str(),
              "Name,Units\r\n"
              "Oscilloscope,6\r\n"
              "\"Arduino, Uno \"\"R3\"\"\",25\r\n"
              "'=SUM(A1),1\r\n");
}

TEST(ReportWriterTest, TextAlignsColumnsWithSetw) {
    std::ostringstream out;
    TextReportWriter().write(sampleTable(), out);
    std::istringstream lines(out.str());
    std::string line;
    std::vector<std::string> all;
    while (std::getline(lines, line)) all.push_back(line);
    ASSERT_GE(all.size(), 9u);
    EXPECT_EQ(all[0], "Sample");
    EXPECT_EQ(all[1], std::string(24, '='));  // as wide as the table
    EXPECT_EQ(all[2], "");
    // Columns: Name is 17 wide ("Arduino, Uno "R3"" is the longest), Units 5 wide.
    EXPECT_EQ(all[3], "Name               Units");
    EXPECT_EQ(all[4], "-----------------  -----");
    EXPECT_EQ(all[5], "Oscilloscope           6");  // numbers right-aligned
    EXPECT_EQ(all[6], "Arduino, Uno \"R3\"     25");
    EXPECT_NE(out.str().find("3 row(s)"), std::string::npos);
}

TEST(ReportWriterTest, LongCellsAreClipped) {
    ReportTable table;
    table.headers = {"Text"};
    table.numeric = {false};
    table.rows = {{std::string(50, 'x')}};
    std::ostringstream out;
    TextReportWriter().write(table, out);
    EXPECT_NE(out.str().find(std::string(29, 'x') + "..."), std::string::npos);
    EXPECT_EQ(out.str().find(std::string(33, 'x')), std::string::npos);
}

TEST(ReportWriterTest, FormatNumberUsesFixedPrecision) {
    EXPECT_EQ(formatNumber(27.5), "27.5");
    EXPECT_EQ(formatNumber(20), "20.0");
    EXPECT_EQ(formatNumber(3.14159, 2), "3.14");
}

TEST(ReportArchiveTest, SavesTheFileAndCannotEscapeTheFolder) {
    const fs::path folder = fs::temp_directory_path() / "crm_archive_test";
    fs::remove_all(folder);
    const ReportArchive archive(folder / "reports");
    const fs::path saved = archive.save({"../../evil.csv", "text/csv", "a,b\r\n1,2\r\n"});
    EXPECT_EQ(saved.parent_path(), folder / "reports");  // only the file NAME was used
    std::ifstream in(saved, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(content, "a,b\r\n1,2\r\n");  // byte for byte
    in.close();
    fs::remove_all(folder);
}

// ---------------------------------------------------------------- reports

class ReportsTest : public ContextTest {
protected:
    void SetUp() override {
        ContextTest::SetUp();
        admin = loginUser("admin@campus.edu");
        faculty = loginUser("meena.iyer@campus.edu");
    }
    std::unique_ptr<User> admin, faculty;
};

TEST_F(ReportsTest, UsageReport) {
    const UsageReport report = context->reportService.usage(*admin, kFrom, kTo);
    ASSERT_FALSE(report.labs.empty());
    EXPECT_EQ(report.labs.front().lab.code(), "CSL-102");
    EXPECT_EQ(report.labs.front().bookedMinutes, 120);

    // Arduino kits: booking #1, 3 units x 2 h = 6 unit-hours; Raspberry Pi: 1 x 2 h.
    EXPECT_EQ(report.equipment.front().item.assetTag(), "ARD-001");
    EXPECT_DOUBLE_EQ(report.equipment.front().unitHours, 6.0);
    EXPECT_EQ(report.equipment.front().bookings, 1);
    EXPECT_DOUBLE_EQ(report.equipment[1].unitHours, 2.0);

    EXPECT_EQ(report.bookingsByStatus.at(BookingStatus::Pending), 3);
    EXPECT_EQ(report.bookingsByStatus.at(BookingStatus::Rejected), 1);
    EXPECT_EQ(report.bookingsPerDay.size(), 16u);           // 10..25 Nov, every day present
    EXPECT_EQ(report.bookingsPerDay.at("2026-11-20"), 2);  // #1 and #3
    EXPECT_EQ(report.bookingsPerDay.at("2026-11-19"), 0);  // #6 was rejected: not counted
}

TEST_F(ReportsTest, MaintenanceReport) {
    const MaintenanceReport report = context->reportService.maintenance(*admin, kFrom, kTo);
    EXPECT_EQ(report.reported, 4);
    EXPECT_EQ(report.closed, 1);
    // Ticket #3: reported 10 Nov 09:00, resolved 11 Nov 12:30 = 27.5 hours.
    EXPECT_DOUBLE_EQ(report.averageResolutionHours, 27.5);
    EXPECT_DOUBLE_EQ(report.averageHoursByPriority.at(Priority::Low), 27.5);
    EXPECT_EQ(report.byPriority.at(Priority::Critical), 1);

    ASSERT_EQ(report.technicians.size(), 2u);
    const auto& suresh = report.technicians[0].id == 4 ? report.technicians[0] : report.technicians[1];
    EXPECT_EQ(suresh.closedInPeriod, 1);
    EXPECT_EQ(suresh.openNow, 1);
    EXPECT_EQ(report.mostReportedEquipment.size(), 4u);
}

TEST_F(ReportsTest, InventoryReportUsesLiveStatusAndOpenTickets) {
    const InventoryReport report = context->reportService.inventory(*admin, DateTime::parse("2026-11-20 11:00"));
    ASSERT_EQ(report.rows.size(), 15u);
    for (const InventoryRow& row : report.rows) {
        if (row.item.assetTag() == "ARD-001") EXPECT_EQ(row.unitsInUse, 3);
        if (row.item.assetTag() == "3DP-001") EXPECT_EQ(row.openTickets, 1);
        if (row.item.assetTag() == "OSC-001") EXPECT_EQ(row.openTickets, 0);  // its ticket is resolved
    }
    for (const CategoryTotals& totals : report.categories) {
        if (totals.category == "AV") {
            EXPECT_EQ(totals.items, 3);
            EXPECT_EQ(totals.units, 9);
            EXPECT_EQ(totals.outOfService, 1);  // the DSLR camera
        }
    }
}

TEST_F(ReportsTest, PermissionsAndValidation) {
    EXPECT_THROW(context->reportService.usage(*faculty, kFrom, kTo), UnauthorizedAccessException);
    EXPECT_THROW(context->reportService.exportReport(*faculty, ReportKind::Inventory, "csv", kFrom, kTo),
                 UnauthorizedAccessException);
    EXPECT_THROW(context->reportService.usage(*admin, kTo, kFrom), ValidationException);  // backwards
    EXPECT_THROW(context->reportService.usage(*admin, kFrom, kFrom + 400 * 24 * 60), ValidationException);
    EXPECT_THROW(parseReportKind("salaries"), ValidationException);
    EXPECT_EQ(parseReportKind(" Inventory "), ReportKind::Inventory);
}

TEST_F(ReportsTest, ExportsInBothFormats) {
    const DateTime now = DateTime::parse("2026-11-20 11:05");
    const ExportedReport csv = context->reportService.exportReport(*admin, ReportKind::Inventory, "csv", kFrom, kTo, now);
    EXPECT_EQ(csv.fileName, "inventory-20261120-1105.csv");
    EXPECT_EQ(csv.content.rfind("Asset tag,Name,Category,Lab,Units", 0), 0u);

    const ExportedReport text = context->reportService.exportReport(*admin, ReportKind::Maintenance, "txt", kFrom, kTo, now);
    EXPECT_EQ(text.fileName, "maintenance-20261120-1105.txt");
    EXPECT_NE(text.content.find("Maintenance report 2026-11-10 to 2026-11-25"), std::string::npos);
    EXPECT_NE(text.content.find("Generated 2026-11-20 11:05 by Lakshmi Narayanan"), std::string::npos);
    EXPECT_NE(text.content.find("4 row(s)"), std::string::npos);

    const ExportedReport audit = context->reportService.exportReport(*admin, ReportKind::Audit, "csv",
                                                                     kFrom, DateTime::parse("2026-11-20 00:00"), now);
    EXPECT_NE(audit.content.find("BOOKING_REJECTED"), std::string::npos);
    EXPECT_NE(audit.content.find("System"), std::string::npos);  // the seed entry with no user
}

// ------------------------------------------------------------------- API

class ReportExportApiTest : public crm::testing::ApiTest {};

TEST_F(ReportExportApiTest, ReportEndpoints) {
    const std::string admin = loginAs("admin@campus.edu");
    const auto usage = json(call(crow::HTTPMethod::GET, "/api/reports/usage?from=2026-11-10&to=2026-11-25", "", admin));
    EXPECT_EQ(usage["bookingsPerDay"].size(), 16u);
    EXPECT_EQ(std::string(usage["equipment"][0]["assetTag"].s()), "ARD-001");

    const auto maintenance = json(call(crow::HTTPMethod::GET, "/api/reports/maintenance?from=2026-11-10&to=2026-11-25", "", admin));
    EXPECT_DOUBLE_EQ(maintenance["averageResolutionHours"].d(), 27.5);

    const auto inventory = json(call(crow::HTTPMethod::GET, "/api/reports/inventory", "", admin));
    EXPECT_EQ(inventory["items"].size(), 15u);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/usage?from=2026-13-01", "", admin).code, 400);
}

TEST_F(ReportExportApiTest, ExportDownloadsArchivesAndAudits) {
    fs::remove_all(reportsDir());
    const std::string admin = loginAs("admin@campus.edu");
    const auto response = call(crow::HTTPMethod::GET, "/api/reports/inventory/export?format=txt", "", admin);
    ASSERT_EQ(response.code, 200) << response.body;
    EXPECT_EQ(crow::get_header_value(response.headers, "Content-Type"), "text/plain; charset=utf-8");
    const std::string disposition = crow::get_header_value(response.headers, "Content-Disposition");
    EXPECT_EQ(disposition.rfind("attachment; filename=\"inventory-", 0), 0u);
    EXPECT_NE(response.body.find("Inventory report"), std::string::npos);

    // A copy was archived on disk...
    ASSERT_TRUE(fs::exists(reportsDir()));
    EXPECT_EQ(std::distance(fs::directory_iterator(reportsDir()), fs::directory_iterator{}), 1);
    // ...and the export is in the audit log.
    EXPECT_EQ(crm::testing::countRows(db, "SELECT COUNT(*) FROM audit_logs WHERE action = 'REPORT_EXPORTED'"), 1);
    fs::remove_all(reportsDir());

    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/inventory/export?format=pdf", "", admin).code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/payroll/export", "", admin).code, 400);
    EXPECT_EQ(call(crow::HTTPMethod::GET, "/api/reports/inventory/export", "", loginAs("asha.raman@campus.edu")).code, 403);
}
