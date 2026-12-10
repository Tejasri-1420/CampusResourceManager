// backend/src/models/Equipment.cpp
#include "models/Equipment.hpp"

#include <algorithm>
#include <cctype>
#include <istream>
#include <ostream>

#include "exceptions/AppException.hpp"
#include "util/Csv.hpp"
#include "util/StringUtils.hpp"

namespace crm::models {

using exceptions::InvalidStateTransitionException;
using exceptions::ValidationException;

namespace {

std::string validatedText(const std::string& raw, const char* field, std::size_t maxLength) {
    std::string text = util::trim(raw);
    if (text.empty()) throw ValidationException(std::string(field) + " is required");
    if (text.size() > maxLength) throw ValidationException(std::string(field) + " is too long");
    return text;
}

std::string validatedAssetTag(const std::string& raw) {
    std::string tag = util::toUpper(validatedText(raw, "Asset tag", 30));
    const bool allowed = std::all_of(tag.begin(), tag.end(), [](unsigned char c) {
        return std::isalnum(c) != 0 || c == '-';
    });
    if (!allowed) throw ValidationException("Asset tag may only contain letters, digits and '-'");
    return tag;
}

std::optional<long long> validatedLab(std::optional<long long> labId) {
    if (labId && *labId <= 0) throw ValidationException("Lab id must be positive");
    return labId;
}

}  // namespace

Equipment::Equipment(long long id, std::string assetTag, std::string name, std::string category,
                     std::optional<long long> labId, int quantityTotal, EquipmentStatus status,
                     std::string conditionNote)
    : PersistentEntity(id),
      assetTag_(validatedAssetTag(assetTag)),
      name_(validatedText(name, "Name", 100)),
      category_(validatedText(category, "Category", 50)),
      labId_(validatedLab(labId)),
      quantityTotal_(quantityTotal),
      status_(status),
      conditionNote_(util::trim(conditionNote)) {
    if (quantityTotal_ < 0 || quantityTotal_ > kMaxQuantity) {
        throw ValidationException("Quantity must be between 0 and " + std::to_string(kMaxQuantity));
    }
    if (status_ == EquipmentStatus::Booked) {
        throw ValidationException("BOOKED is calculated from reservations and cannot be stored");
    }
}

EquipmentStatus Equipment::effectiveStatus(int unitsReservedNow) const noexcept {
    if (isBookable() && unitsReservedNow >= quantityTotal_) return EquipmentStatus::Booked;
    return status_;
}

int Equipment::availableUnits(int unitsReserved) const noexcept {
    if (!isBookable()) return 0;
    return std::max(0, quantityTotal_ - unitsReserved);
}

bool Equipment::canTransitionTo(EquipmentStatus next) const noexcept {
    using S = EquipmentStatus;
    switch (status_) {
        case S::Available:
            return next == S::Damaged || next == S::UnderMaintenance || next == S::Retired;
        case S::Damaged:
            return next == S::UnderMaintenance || next == S::Retired;
        case S::UnderMaintenance:
            return next == S::Available || next == S::Retired;
        case S::Retired:
        case S::Booked:
            return false;
    }
    return false;
}

void Equipment::changeStatus(EquipmentStatus next) {
    if (!canTransitionTo(next)) {
        throw InvalidStateTransitionException("Equipment " + assetTag_ + " cannot change from " +
                                              toString(status_) + " to " + toString(next));
    }
    status_ = next;
}

Equipment& Equipment::operator+=(int units) {
    if (units <= 0) throw ValidationException("Units to add must be positive");
    if (quantityTotal_ + units > kMaxQuantity) throw ValidationException("Quantity limit exceeded");
    quantityTotal_ += units;
    return *this;
}

Equipment& Equipment::operator-=(int units) {
    if (units <= 0) throw ValidationException("Units to remove must be positive");
    if (units > quantityTotal_) {
        throw ValidationException("Cannot remove " + std::to_string(units) + " unit(s); only " +
                                  std::to_string(quantityTotal_) + " in stock");
    }
    quantityTotal_ -= units;
    return *this;
}

Equipment& Equipment::setName(std::string name) {
    name_ = validatedText(name, "Name", 100);
    return *this;
}

Equipment& Equipment::setCategory(std::string category) {
    category_ = validatedText(category, "Category", 50);
    return *this;
}

Equipment& Equipment::assignToLab(std::optional<long long> labId) {
    labId_ = validatedLab(labId);
    return *this;
}

Equipment& Equipment::setConditionNote(std::string note) {
    conditionNote_ = util::trim(note);
    return *this;
}

// ---------------------------------------------------------------- CSV

Equipment Equipment::fromCsvFields(const std::vector<std::string>& fields) {
    if (fields.size() != 7) {
        throw ValidationException("expected 7 columns, found " + std::to_string(fields.size()));
    }
    const std::string labText = util::trim(fields[3]);
    std::optional<long long> labId;
    if (!labText.empty()) labId = util::parseInteger(labText, "lab_id");

    const long long quantity = util::parseInteger(fields[4], "quantity");
    if (quantity < 0 || quantity > kMaxQuantity) throw ValidationException("quantity out of range");

    return Equipment(0, fields[0], fields[1], fields[2], labId, static_cast<int>(quantity),
                     parseEquipmentStatus(fields[5]), fields[6]);
}

EquipmentCsvImport Equipment::readCsv(std::istream& in) {
    EquipmentCsvImport result;
    std::string line;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        const std::string trimmed = util::trim(line);
        if (trimmed.empty()) continue;
        if (lineNumber == 1 && trimmed == kCsvHeader) continue;  // optional header row
        try {
            result.items.push_back(fromCsvFields(util::parseCsvLine(line)));
        } catch (const exceptions::AppException& error) {
            result.errors.push_back("line " + std::to_string(lineNumber) + ": " + error.what());
        }
    }
    return result;
}

void Equipment::writeCsv(std::ostream& out, const std::vector<Equipment>& items) {
    out << kCsvHeader << '\n';
    for (const Equipment& item : items) out << item << '\n';
}

std::ostream& operator<<(std::ostream& out, const Equipment& item) {
    return out << util::csvRow(item.assetTag_, item.name_, item.category_, item.labId_,
                               item.quantityTotal_, toString(item.status_), item.conditionNote_);
}

std::istream& operator>>(std::istream& in, Equipment& item) {
    std::string line;
    if (!std::getline(in, line)) return in;
    try {
        item = Equipment::fromCsvFields(util::parseCsvLine(line));
    } catch (const exceptions::AppException&) {
        in.setstate(std::ios::failbit);  // `item` is left unchanged
    }
    return in;
}

bool operator<(const Equipment& a, const Equipment& b) {
    if (a.name() != b.name()) return a.name() < b.name();
    return a.assetTag() < b.assetTag();
}

}  // namespace crm::models
