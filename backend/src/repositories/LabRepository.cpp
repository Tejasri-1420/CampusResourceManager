// backend/src/repositories/LabRepository.cpp
#include "repositories/LabRepository.hpp"

#include "util/StringUtils.hpp"

namespace crm::repositories {

using models::Lab;

Lab LabRepository::mapRow(const database::Statement& row) const {
    return Lab(row.columnInt64(0), row.columnText(1), row.columnText(2), row.columnText(3),
               row.columnInt(4), row.columnText(5), row.columnText(6), row.columnInt(7) != 0);
}

long long LabRepository::insert(Lab& lab) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO labs (code, name, building, capacity, open_time, close_time, is_active) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    statement.bindAll(lab.code(), lab.name(), lab.building(), lab.capacity(), lab.openTime(),
                      lab.closeTime(), lab.isActive());
    statement.run();
    const long long id = db_.lastInsertId();
    lab.assignId(id);
    return id;
}

void LabRepository::update(const Lab& lab) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "UPDATE labs SET code = ?, name = ?, building = ?, capacity = ?, open_time = ?, "
        "close_time = ?, is_active = ? WHERE id = ?");
    statement.bindAll(lab.code(), lab.name(), lab.building(), lab.capacity(), lab.openTime(),
                      lab.closeTime(), lab.isActive(), lab.id());
    statement.run();
    requireChanged(lab.id());
}

std::optional<Lab> LabRepository::findByCode(const std::string& code) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE code = ?");
    statement.bind(1, util::toUpper(util::trim(code)));
    if (!statement.step()) return std::nullopt;
    return mapRow(statement);
}

std::vector<Lab> LabRepository::findActive() const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE is_active = 1 ORDER BY code");
    return collect(statement);
}

}  // namespace crm::repositories
