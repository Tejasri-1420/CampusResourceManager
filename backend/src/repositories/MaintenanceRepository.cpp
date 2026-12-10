// backend/src/repositories/MaintenanceRepository.cpp
#include "repositories/MaintenanceRepository.hpp"

namespace crm::repositories {

using models::DateTime;
using models::MaintenanceRequest;

MaintenanceRequest MaintenanceRepository::mapRow(const database::Statement& row) const {
    MaintenanceRequest request(row.columnInt64(0), row.columnInt64(1), row.columnInt64(2),
                               models::parsePriority(row.columnText(4)), row.columnText(6),
                               models::parseMaintenanceStatus(row.columnText(5)),
                               DateTime::parse(row.columnText(8)));
    std::optional<DateTime> resolvedAt;
    if (const auto text = row.columnOptionalText(9)) resolvedAt = DateTime::parse(*text);
    request.restoreHistory(row.columnOptionalInt64(3), row.columnText(7), resolvedAt);
    return request;
}

long long MaintenanceRepository::insert(MaintenanceRequest& request) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO maintenance (equipment_id, reported_by, technician_id, priority, status, "
        "description, resolution_note, reported_at, resolved_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    statement.bindAll(request.equipmentId(), request.reportedBy(), request.technicianId(),
                      models::toString(request.priority()), models::toString(request.status()),
                      request.description(), request.resolutionNote(),
                      request.reportedAt().toString(), detail::toText(request.resolvedAt()),
                      DateTime::now().toString());
    statement.run();
    const long long id = db_.lastInsertId();
    request.assignId(id);
    return id;
}

void MaintenanceRepository::update(const MaintenanceRequest& request) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "UPDATE maintenance SET technician_id = ?, priority = ?, status = ?, resolution_note = ?, "
        "resolved_at = ?, updated_at = ? WHERE id = ?");
    statement.bindAll(request.technicianId(), models::toString(request.priority()),
                      models::toString(request.status()), request.resolutionNote(),
                      detail::toText(request.resolvedAt()), DateTime::now().toString(),
                      request.id());
    statement.run();
    requireChanged(request.id());
}

std::vector<MaintenanceRequest> MaintenanceRepository::findOpen() const {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        selectSql() + " WHERE status IN ('OPEN', 'ASSIGNED', 'IN_PROGRESS') ORDER BY reported_at");
    return collect(statement);
}

std::vector<MaintenanceRequest> MaintenanceRepository::findByTechnician(long long technicianId) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE technician_id = ? ORDER BY reported_at DESC");
    statement.bind(1, technicianId);
    return collect(statement);
}

std::vector<MaintenanceRequest> MaintenanceRepository::findByEquipment(long long equipmentId) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE equipment_id = ? ORDER BY reported_at DESC");
    statement.bind(1, equipmentId);
    return collect(statement);
}

std::vector<MaintenanceRequest> MaintenanceRepository::findByReporter(long long userId) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE reported_by = ? ORDER BY reported_at DESC");
    statement.bind(1, userId);
    return collect(statement);
}

}  // namespace crm::repositories
