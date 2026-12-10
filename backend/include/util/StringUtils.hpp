// backend/include/util/StringUtils.hpp
//
// Small text helpers. They are `inline` functions defined in the header:
// the compiler may paste the body directly where they are called, and
// `inline` also allows the same definition to appear in many .cpp files
// without "multiple definition" linker errors.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

#include "exceptions/AppException.hpp"

namespace crm::util {

// Removes spaces, tabs and newlines from both ends.
inline std::string trim(std::string_view text) {
    const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
    auto first = std::find_if_not(text.begin(), text.end(), isSpace);
    auto last = std::find_if_not(text.rbegin(), text.rend(), isSpace).base();
    return first < last ? std::string(first, last) : std::string();
}

inline std::string toLower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

inline std::string toUpper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

// Parses the WHOLE text as a whole number ("12" ok, "12x" / "" / "1.5" not).
// fieldName is used in the error message, e.g. "quantity must be a whole number".
inline long long parseInteger(const std::string& text, const std::string& fieldName) {
    const std::string cleaned = trim(text);
    std::size_t used = 0;
    long long value = 0;
    try {
        value = std::stoll(cleaned, &used);
    } catch (const std::exception&) {
        throw exceptions::ValidationException(fieldName + " must be a whole number");
    }
    if (used != cleaned.size()) {
        throw exceptions::ValidationException(fieldName + " must be a whole number");
    }
    return value;
}

}  // namespace crm::util
