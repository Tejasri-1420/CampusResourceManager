// backend/include/models/Equipment.hpp
//
// One inventory item type in a lab, e.g. "Digital Oscilloscope", with a
// quantity (how many identical units exist) and a PHYSICAL status.
//
// Stored statuses : AVAILABLE, UNDER_MAINTENANCE, DAMAGED, RETIRED
// Derived status  : BOOKED - reported by effectiveStatus() when every unit
//                   is reserved right now (decision D5, never stored).
//
// Allowed status changes (anything else throws InvalidStateTransitionException):
//   AVAILABLE         -> DAMAGED | UNDER_MAINTENANCE | RETIRED
//   DAMAGED           -> UNDER_MAINTENANCE | RETIRED
//   UNDER_MAINTENANCE -> AVAILABLE | RETIRED
//   RETIRED           -> (nothing: final)
//
// Operators:
//   !equipment          unary  : true when it can NOT be booked
//   equipment += 2      binary : add units to stock
//   equipment -= 1      binary : remove units from stock
//   a == b              binary : same asset tag (member)
//   a < b               binary : sort by name (global function)
//   out << equipment    writes one CSV row;  in >> equipment reads one
#pragma once

#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

#include "models/Enums.hpp"
#include "models/PersistentEntity.hpp"

namespace crm::models {

struct EquipmentCsvImport;  // defined below the class

class Equipment : public PersistentEntity {
public:
    static constexpr const char* kCsvHeader =
        "asset_tag,name,category,lab_id,quantity,status,condition_note";
    static constexpr int kMaxQuantity = 10000;

    // Empty placeholder; exists only so `stream >> equipment` has a target.
    Equipment() = default;

    Equipment(long long id, std::string assetTag, std::string name, std::string category,
              std::optional<long long> labId, int quantityTotal,
              EquipmentStatus status = EquipmentStatus::Available, std::string conditionNote = "");

    // ---- CSV (file I/O works through std::istream/std::ostream, so the same
    // code handles std::ifstream, std::ofstream and std::stringstream).
    static Equipment fromCsvFields(const std::vector<std::string>& fields);
    static EquipmentCsvImport readCsv(std::istream& in);
    static void writeCsv(std::ostream& out, const std::vector<Equipment>& items);

    // ---- getters
    const std::string& assetTag() const noexcept { return assetTag_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& category() const noexcept { return category_; }
    const std::optional<long long>& labId() const noexcept { return labId_; }
    int quantityTotal() const noexcept { return quantityTotal_; }
    EquipmentStatus status() const noexcept { return status_; }
    const std::string& conditionNote() const noexcept { return conditionNote_; }

    // ---- availability
    bool isBookable() const noexcept {
        return status_ == EquipmentStatus::Available && quantityTotal_ > 0;
    }
    bool operator!() const noexcept { return !isBookable(); }  // unary operator
    EquipmentStatus effectiveStatus(int unitsReservedNow) const noexcept;
    int availableUnits(int unitsReserved) const noexcept;

    // ---- status state machine
    bool canTransitionTo(EquipmentStatus next) const noexcept;
    void changeStatus(EquipmentStatus next);

    // ---- stock (binary member operators returning *this for chaining)
    Equipment& operator+=(int units);
    Equipment& operator-=(int units);

    bool operator==(const Equipment& other) const noexcept { return assetTag_ == other.assetTag_; }
    bool operator!=(const Equipment& other) const noexcept { return !(*this == other); }

    // ---- setters
    Equipment& setName(std::string name);
    Equipment& setCategory(std::string category);
    Equipment& assignToLab(std::optional<long long> labId);
    Equipment& setConditionNote(std::string note);

    friend std::ostream& operator<<(std::ostream& out, const Equipment& item);
    friend std::istream& operator>>(std::istream& in, Equipment& item);

private:
    std::string assetTag_;
    std::string name_;
    std::string category_;
    std::optional<long long> labId_;
    int quantityTotal_ = 0;
    EquipmentStatus status_ = EquipmentStatus::Available;
    std::string conditionNote_;
};

// Global (non-member) binary operator: used by std::sort to order by name.
bool operator<(const Equipment& a, const Equipment& b);

// Result of importing a CSV file: good rows are kept, bad rows are reported
// with their line number instead of aborting the whole import.
struct EquipmentCsvImport {
    std::vector<Equipment> items;
    std::vector<std::string> errors;
};

}  // namespace crm::models
