// backend/include/services/ReportWriter.hpp
//
// Turning a report into a downloadable file.
//
// ReportTable  - the report's DATA: a title, column headers and rows of text.
// ReportWriter - ABSTRACT BASE CLASS: "something that can write a table to a stream".
//   CsvReportWriter   comma-separated values, for Excel / Google Sheets
//   TextReportWriter  a printable report with aligned columns (setw/left/right)
//
// ReportService builds the table once and asks ReportWriter::forFormat("csv"
// or "txt") for a writer. The caller only ever holds a ReportWriter& and calls
// the VIRTUAL write(): runtime polymorphism decides the output format.
// Both write to a std::ostream, so the same code can fill a std::ostringstream
// (HTTP response) or a std::ofstream (a file on disk).
#pragma once

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace crm::services {

struct ReportTable {
    std::string title;      // "Inventory report"
    std::string subtitle;   // "Generated 2026-12-10 18:00"
    std::vector<std::string> headers;
    std::vector<bool> numeric;  // right-align these columns in the text format
    std::vector<std::vector<std::string>> rows;
};

class ReportWriter {
public:
    virtual ~ReportWriter() = default;

    virtual void write(const ReportTable& table, std::ostream& out) const = 0;
    virtual std::string extension() const = 0;    // "csv"
    virtual std::string contentType() const = 0;  // "text/csv; charset=utf-8"

    // FACTORY: "csv" or "txt" -> the right subclass, owned by a unique_ptr.
    // Throws ValidationException for anything else.
    static std::unique_ptr<ReportWriter> forFormat(const std::string& format);
};

class CsvReportWriter final : public ReportWriter {
public:
    void write(const ReportTable& table, std::ostream& out) const override;
    std::string extension() const override { return "csv"; }
    std::string contentType() const override { return "text/csv; charset=utf-8"; }
};

class TextReportWriter final : public ReportWriter {
public:
    static constexpr std::size_t kMaxColumnWidth = 32;

    void write(const ReportTable& table, std::ostream& out) const override;
    std::string extension() const override { return "txt"; }
    std::string contentType() const override { return "text/plain; charset=utf-8"; }
};

// 27.5 -> "27.5" (fixed, `decimals` digits). Formatted output with <iomanip>.
std::string formatNumber(double value, int decimals = 1);

}  // namespace crm::services
