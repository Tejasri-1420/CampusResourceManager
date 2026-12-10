// backend/src/services/ReportWriter.cpp
#include "services/ReportWriter.hpp"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <sstream>

#include "exceptions/AppException.hpp"
#include "util/Csv.hpp"
#include "util/StringUtils.hpp"

namespace crm::services {

std::string formatNumber(double value, int decimals) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(decimals) << value;  // 27.5 -> "27.5", 20 -> "20.0"
    return out.str();
}

std::unique_ptr<ReportWriter> ReportWriter::forFormat(const std::string& format) {
    const std::string wanted = util::toLower(util::trim(format));
    if (wanted == "csv") return std::make_unique<CsvReportWriter>();
    if (wanted == "txt" || wanted == "text") return std::make_unique<TextReportWriter>();
    throw exceptions::ValidationException("format must be csv or txt");
}

// ------------------------------------------------------------------ CSV

void CsvReportWriter::write(const ReportTable& table, std::ostream& out) const {
    const auto writeRow = [&out](const std::vector<std::string>& cells) {
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (i > 0) out << ',';
            out << util::toCsvField(cells[i]);  // quotes + formula-injection guard
        }
        out << "\r\n";  // CSV standard (RFC 4180) line ending; Excel expects it
    };
    writeRow(table.headers);
    for (const auto& row : table.rows) writeRow(row);
}

// ----------------------------------------------------------------- text

namespace {
std::string clip(const std::string& text, std::size_t width) {
    return text.size() <= width ? text : text.substr(0, width - 3) + "...";
}
}  // namespace

void TextReportWriter::write(const ReportTable& table, std::ostream& out) const {
    // 1. Each column is as wide as its longest cell (capped).
    std::vector<std::size_t> widths(table.headers.size(), 0);
    for (std::size_t c = 0; c < table.headers.size(); ++c) {
        widths[c] = std::min(kMaxColumnWidth, table.headers[c].size());
        for (const auto& row : table.rows) {
            if (c < row.size()) widths[c] = std::min(kMaxColumnWidth, std::max(widths[c], row[c].size()));
        }
    }
    // Total = all columns + a 2-space gap BETWEEN neighbours (none after the last).
    std::size_t totalWidth = widths.empty() ? 0 : 2 * (widths.size() - 1);
    for (std::size_t w : widths) totalWidth += w;

    // 2. Title block.
    out << table.title << '\n';
    if (!table.subtitle.empty()) out << table.subtitle << '\n';
    out << std::string(std::max<std::size_t>(totalWidth, table.title.size()), '=') << "\n\n";

    // 3. Rows. FORMATTED OUTPUT: setw() pads every cell to its column width;
    //    std::left / std::right choose the side (numbers are right-aligned).
    const auto writeRow = [&](const std::vector<std::string>& cells) {
        for (std::size_t c = 0; c < widths.size(); ++c) {
            const bool alignRight = c < table.numeric.size() && table.numeric[c];
            const std::string cell = c < cells.size() ? clip(cells[c], widths[c]) : "";
            const bool last = c + 1 == widths.size();
            if (last && !alignRight) {
                out << cell;  // no padding at the end of a line (no trailing spaces)
            } else {
                out << (alignRight ? std::right : std::left) << std::setw(static_cast<int>(widths[c])) << cell;
            }
            if (!last) out << "  ";
        }
        out << '\n';
    };
    writeRow(table.headers);
    for (std::size_t c = 0; c < widths.size(); ++c) {
        out << std::string(widths[c], '-') << (c + 1 < widths.size() ? "  " : "");
    }
    out << '\n';
    for (const auto& row : table.rows) writeRow(row);
    out << '\n' << table.rows.size() << " row(s)\n";
    out << std::left;  // leave the stream as we found it
}

}  // namespace crm::services
