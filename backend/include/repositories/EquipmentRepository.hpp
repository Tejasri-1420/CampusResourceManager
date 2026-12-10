// backend/include/repositories/EquipmentRepository.hpp
//
// FUNCTION OVERLOADING for equipment search - three functions named
// search(), told apart by their parameter lists:
//   search(5)                       by database id
//   search("scope")                 name OR asset tag contains "scope"
//   search("kit", "Microcontrollers")  text within one category ("" = whole category)
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "models/Equipment.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class EquipmentRepository : public Repository<models::Equipment> {
public:
    using Repository::Repository;

    long long insert(models::Equipment& item) override;
    void update(const models::Equipment& item) override;

    std::optional<models::Equipment> search(long long id) const;
    std::vector<models::Equipment> search(const std::string& text) const;
    std::vector<models::Equipment> search(const std::string& text,
                                          const std::string& category) const;

    std::vector<models::Equipment> findByLab(long long labId) const;
    std::optional<models::Equipment> findByAssetTag(const std::string& assetTag) const;

    // Turns user text into a LIKE pattern: "50%" -> "%50\%%" so that % and _
    // typed by the user are matched literally instead of acting as wildcards.
    static std::string likePattern(const std::string& text);

protected:
    const char* tableName() const noexcept override { return "equipment"; }
    const char* selectColumns() const noexcept override {
        return "id, asset_tag, name, category, lab_id, quantity_total, status, condition_note";
    }
    const char* entityLabel() const noexcept override { return "Equipment"; }
    models::Equipment mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
