#include "Csv.hpp"

namespace labops {

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::istringstream in(line);
    std::string field;
    while (std::getline(in, field, ',')) fields.push_back(field);
    if (!line.empty() && line.back() == ',') fields.push_back("");  // last field was empty
    return fields;
}

std::string csvField(const std::string& value) {
    if (value.find_first_of(",\"\n") == std::string::npos) return value;
    std::string quoted = "\"";
    for (char c : value) quoted += (c == '"') ? std::string("\"\"") : std::string(1, c);  // " becomes ""
    return quoted + "\"";
}

}  // namespace labops
