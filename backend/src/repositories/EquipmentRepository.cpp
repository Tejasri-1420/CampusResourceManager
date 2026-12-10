// backend/src/repositories/EquipmentRepository.cpp
#include "repositories/EquipmentRepository.hpp"

#include "util/StringUtils.hpp"

namespace crm::repositories {

using models::Equipment;

Equipment EquipmentRepository::mapRow(const database::Statement& row) const {
    return Equipment(row.columnInt64(0), row.columnText(1), row.columnText(2), row.columnText(3),
                     row.columnOptionalInt64(4), row.columnInt(5),
                     models::parseEquipmentStatus(row.columnText(6)), row.columnText(7));
}

long long EquipmentRepository::insert(Equipment& item) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO equipment (asset_tag, name, category, lab_id, quantity_total, status, "
        "condition_note) VALUES (?, ?, ?, ?, ?, ?, ?)");
    statement.bindAll(item.assetTag(), item.name(), item.category(), item.labId(),
                      item.quantityTotal(), models::toString(item.status()), item.conditionNote());
    statement.run();
    const long long id = db_.lastInsertId();
    item.assignId(id);
    return id;
}

void EquipmentRepository::update(const Equipment& item) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "UPDATE equipment SET asset_tag = ?, name = ?, category = ?, lab_id = ?, "
        "quantity_total = ?, status = ?, condition_note = ?, updated_at = ? WHERE id = ?");
    statement.bindAll(item.assetTag(), item.name(), item.category(), item.labId(),
                      item.quantityTotal(), models::toString(item.status()), item.conditionNote(),
                      models::DateTime::now().toString(), item.id());
    statement.run();
    requireChanged(item.id());
}

std::string EquipmentRepository::likePattern(const std::string& text) {
    std::string pattern = "%";
    for (char c : util::trim(text)) {
        if (c == '%' || c == '_' || c == '\\') pattern += '\\';  // escape LIKE wildcards
        pattern += c;
    }
    return pattern + "%";
}

std::optional<Equipment> EquipmentRepository::search(long long id) const { return findById(id); }

std::vector<Equipment> EquipmentRepository::search(const std::string& text) const {
    auto guard = db_.lock();
    // ?1 is used twice; LIKE is case-insensitive for English letters.
    database::Statement statement = prepare(
        selectSql() +
        " WHERE name LIKE ?1 ESCAPE '\\' OR asset_tag LIKE ?1 ESCAPE '\\' ORDER BY name");
    statement.bind(1, likePattern(text));
    return collect(statement);
}

std::vector<Equipment> EquipmentRepository::search(const std::string& text,
                                                   const std::string& category) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        selectSql() +
        " WHERE (name LIKE ?1 ESCAPE '\\' OR asset_tag LIKE ?1 ESCAPE '\\')"
        " AND category = ?2 COLLATE NOCASE ORDER BY name");
    statement.bindAll(likePattern(text), util::trim(category));
    return collect(statement);
}

std::vector<Equipment> EquipmentRepository::findByLab(long long labId) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE lab_id = ? ORDER BY name");
    statement.bind(1, labId);
    return collect(statement);
}

std::optional<Equipment> EquipmentRepository::findByAssetTag(const std::string& assetTag) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE asset_tag = ?");
    statement.bind(1, util::toUpper(util::trim(assetTag)));
    if (!statement.step()) return std::nullopt;
    return mapRow(statement);
}

}  // namespace crm::repositories
