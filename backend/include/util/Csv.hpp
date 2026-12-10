// backend/include/util/Csv.hpp
//
// Reading and writing CSV (comma-separated values) - the format used for
// equipment import/export and the reports an admin opens in Excel.
//
// OVERLOADED FUNCTION TEMPLATES: there are several functions called
// toCsvField. For each call the compiler picks the best match:
//   toCsvField(42)                      -> template  toCsvField(const T&)
//   toCsvField(std::string("Lab"))      -> plain     toCsvField(const std::string&)
//   toCsvField(true)                    -> plain     toCsvField(bool)
//   toCsvField(std::optional<long>{})   -> template  toCsvField(const std::optional<T>&)
// Rules: an exact non-template match beats a template, and a more
// specialised template (optional<T>) beats a more general one (T).
#pragma once

#include <filesystem>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace crm::util {

// Quotes a field if it contains a comma, quote or leading/trailing space,
// doubling any inner quotes ("He said ""hi"""). Line breaks become spaces,
// because our files are read line by line.
std::string escapeCsv(const std::string& field);

// Security: a cell starting with = + - @ is run as a FORMULA by Excel
// ("CSV injection"). Text fields get a leading apostrophe so Excel shows
// them as plain text. Numbers are not touched.
std::string neutralizeFormula(const std::string& text);

// Splits one CSV line into fields, understanding quotes.
// Throws ValidationException for an unterminated quote.
std::vector<std::string> parseCsvLine(const std::string& line);

// ---- toCsvField overload set ------------------------------------------------

// General version: anything that can be written with << (numbers, DateTime).
template <typename T>
std::string toCsvField(const T& value) {
    std::ostringstream out;
    out << value;
    return escapeCsv(out.str());
}

inline std::string toCsvField(const std::string& value) {
    return escapeCsv(neutralizeFormula(value));
}

inline std::string toCsvField(const char* value) { return toCsvField(std::string(value)); }

inline std::string toCsvField(bool value) { return value ? "true" : "false"; }

// An empty optional becomes an empty cell.
template <typename T>
std::string toCsvField(const std::optional<T>& value) {
    return value ? toCsvField(*value) : std::string();
}

// csvRow(a, b, c) -> "a,b,c". A VARIADIC template: it accepts any number of
// arguments of any types and calls the right toCsvField for each one
// (C++17 fold expression).
template <typename First, typename... Rest>
std::string csvRow(const First& first, const Rest&... rest) {
    std::string row = toCsvField(first);
    ((row += ',', row += toCsvField(rest)), ...);
    return row;
}

// ---- File I/O -----------------------------------------------------------------

// Writes `header` and then each row on its own line, creating parent folders.
// Throws std::runtime_error if the file cannot be written.
void writeCsvFile(const std::filesystem::path& path, const std::string& header,
                  const std::vector<std::string>& rows);

// Reads every non-blank line and splits it into fields.
// Throws std::runtime_error if the file cannot be opened.
std::vector<std::vector<std::string>> readCsvFile(const std::filesystem::path& path,
                                                  bool skipHeader = true);

}  // namespace crm::util
