#pragma once
// Helpers for CSV files (comma-separated values, opened by Excel).
#include <sstream>
#include <string>
#include <vector>

namespace labops {

// Splits "a,b,c" into {"a", "b", "c"}. Our input files don't use quotes.
std::vector<std::string> splitCsvLine(const std::string& line);

// Puts quotes around a value if it contains a comma, quote or new line.
std::string csvField(const std::string& value);

// Function template (Unit IV): joins values of any printable type into one CSV line.
// Works for numbers, strings and our DateTime, because they all support <<.
template <typename T>
std::string csvLine(const std::vector<T>& values) {
    std::string line;
    for (size_t i = 0; i < values.size(); ++i) {
        std::ostringstream text;
        text << values[i];
        line += (i ? "," : "") + csvField(text.str());
    }
    return line;
}

}  // namespace labops
