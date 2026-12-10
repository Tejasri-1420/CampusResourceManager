// backend/src/util/Csv.cpp
#include "util/Csv.hpp"

#include <fstream>
#include <stdexcept>

#include "exceptions/AppException.hpp"
#include "util/StringUtils.hpp"

namespace crm::util {

namespace fs = std::filesystem;

std::string escapeCsv(const std::string& field) {
    std::string text = field;
    for (char& c : text) {
        if (c == '\n' || c == '\r') c = ' ';
    }
    const bool needsQuotes = text.find_first_of(",\"") != std::string::npos ||
                             (!text.empty() && (text.front() == ' ' || text.back() == ' '));
    if (!needsQuotes) return text;

    std::string quoted = "\"";
    for (char c : text) {
        if (c == '"') quoted += '"';  // a quote inside a quoted field is written twice
        quoted += c;
    }
    quoted += '"';
    return quoted;
}

std::string neutralizeFormula(const std::string& text) {
    if (!text.empty() && std::string("=+-@\t").find(text.front()) != std::string::npos) {
        return "'" + text;
    }
    return text;
}

std::vector<std::string> parseCsvLine(const std::string& rawLine) {
    std::string line = rawLine;
    if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line ending

    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') {
                current += '"';  // "" inside quotes = one literal quote
                ++i;
            } else if (c == '"') {
                inQuotes = false;
            } else {
                current += c;
            }
        } else if (c == '"') {
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (inQuotes) throw exceptions::ValidationException("Unterminated quote in CSV line");
    fields.push_back(current);
    return fields;
}

void writeCsvFile(const fs::path& path, const std::string& header,
                  const std::vector<std::string>& rows) {
    if (path.has_parent_path()) fs::create_directories(path.parent_path());

    std::ofstream out;
    // Make the stream THROW std::ios_base::failure on errors instead of
    // silently setting a flag that we might forget to check.
    out.exceptions(std::ios::failbit | std::ios::badbit);
    try {
        out.open(path, std::ios::out | std::ios::trunc);
        out << header << '\n';
        for (const std::string& row : rows) out << row << '\n';
        out.close();
    } catch (const std::ios_base::failure&) {
        // Translate the low-level error into one that says WHICH file failed.
        throw std::runtime_error("Could not write CSV file: " + path.u8string());
    }
}

std::vector<std::vector<std::string>> readCsvFile(const fs::path& path, bool skipHeader) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Could not open CSV file: " + path.u8string());

    std::vector<std::vector<std::string>> rows;
    std::string line;
    bool firstLine = true;
    while (std::getline(in, line)) {
        if (firstLine) {
            firstLine = false;
            if (skipHeader) continue;
        }
        if (trim(line).empty()) continue;
        rows.push_back(parseCsvLine(line));
    }
    return rows;
}

}  // namespace crm::util
