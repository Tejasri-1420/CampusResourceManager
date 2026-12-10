// backend/src/repositories/BookingRepository.cpp
#include "repositories/BookingRepository.hpp"

namespace crm::repositories {

using models::Booking;
using models::BookingStatus;
using models::DateTime;
using models::ResourceType;
using models::TimeSlot;

Booking BookingRepository::mapRow(const database::Statement& row) const {
    const ResourceType type = models::parseResourceType(row.columnText(2));
    const long long resourceId = type == ResourceType::Lab ? row.columnInt64(3) : row.columnInt64(4);
    Booking booking(row.columnInt64(0), row.columnInt64(1), type, resourceId, row.columnInt(5),
                    TimeSlot::parse(row.columnText(6), row.columnText(7)), row.columnText(8),
                    models::parseBookingStatus(row.columnText(9)),
                    DateTime::parse(row.columnText(12)));
    booking.restoreDecision(row.columnOptionalInt64(10), row.columnText(11));
    return booking;
}

long long BookingRepository::insert(Booking& booking) {
    const bool isLab = booking.resourceType() == ResourceType::Lab;
    const auto labId = isLab ? std::optional<long long>(booking.resourceId()) : std::nullopt;
    const auto equipmentId = isLab ? std::nullopt : std::optional<long long>(booking.resourceId());

    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO bookings (user_id, resource_type, lab_id, equipment_id, quantity, start_time, "
        "end_time, purpose, status, decided_by, decision_note, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    statement.bindAll(booking.userId(), models::toString(booking.resourceType()), labId,
                      equipmentId, booking.quantity(), booking.slot().start().toString(),
                      booking.slot().end().toString(), booking.purpose(),
                      models::toString(booking.status()), booking.decidedBy(),
                      booking.decisionNote(), booking.createdAt().toString(),
                      DateTime::now().toString());
    statement.run();
    const long long id = db_.lastInsertId();
    booking.assignId(id);
    return id;
}

void BookingRepository::update(const Booking& booking) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "UPDATE bookings SET status = ?, decided_by = ?, decision_note = ?, purpose = ?, "
        "updated_at = ? WHERE id = ?");
    statement.bindAll(models::toString(booking.status()), booking.decidedBy(),
                      booking.decisionNote(), booking.purpose(), DateTime::now().toString(),
                      booking.id());
    statement.run();
    requireChanged(booking.id());
}

std::vector<Booking> BookingRepository::findActiveOverlapping(ResourceType type,
                                                              long long resourceId,
                                                              const TimeSlot& slot) const {
    // Overlap rule: existing.start < new.end AND existing.end > new.start
    // (the same rule as TimeSlot::overlaps, so back-to-back slots don't match).
    const char* resourceColumn = type == ResourceType::Lab ? "lab_id" : "equipment_id";
    auto guard = db_.lock();
    database::Statement statement = prepare(
        selectSql() + " WHERE " + resourceColumn +
        " = ? AND status IN ('PENDING', 'APPROVED') AND start_time < ? AND end_time > ?"
        " ORDER BY start_time");
    statement.bindAll(resourceId, slot.end().toString(), slot.start().toString());
    return collect(statement);
}

std::vector<Booking> BookingRepository::findScheduled(ResourceType type, long long resourceId,
                                                      const TimeSlot& slot) const {
    const char* resourceColumn = type == ResourceType::Lab ? "lab_id" : "equipment_id";
    auto guard = db_.lock();
    database::Statement statement = prepare(
        selectSql() + " WHERE " + resourceColumn +
        " = ? AND status IN ('PENDING', 'APPROVED', 'COMPLETED') AND start_time < ? AND end_time > ?"
        " ORDER BY start_time");
    statement.bindAll(resourceId, slot.end().toString(), slot.start().toString());
    return collect(statement);
}

std::vector<Booking> BookingRepository::findByUser(long long userId) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE user_id = ? ORDER BY start_time DESC");
    statement.bind(1, userId);
    return collect(statement);
}

std::vector<Booking> BookingRepository::findByStatus(BookingStatus status) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE status = ? ORDER BY start_time");
    statement.bind(1, models::toString(status));
    return collect(statement);
}

std::map<long long, int> BookingRepository::equipmentUnitsInUseAt(const DateTime& moment) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "SELECT equipment_id, SUM(quantity) FROM bookings WHERE resource_type = 'EQUIPMENT' "
        "AND status = 'APPROVED' AND start_time <= ? AND end_time > ? GROUP BY equipment_id");
    const std::string at = moment.toString();
    statement.bindAll(at, at);
    std::map<long long, int> units;
    while (statement.step()) units[statement.columnInt64(0)] = statement.columnInt(1);
    return units;
}

std::vector<Booking> BookingRepository::findApprovedEndedBefore(const DateTime& moment) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE status = 'APPROVED' AND end_time <= ? ORDER BY end_time");
    statement.bind(1, moment.toString());
    return collect(statement);
}

std::vector<Booking> BookingRepository::findPendingStartedBefore(const DateTime& moment) const {
    auto guard = db_.lock();
    database::Statement statement =
        prepare(selectSql() + " WHERE status = 'PENDING' AND start_time <= ? ORDER BY start_time");
    statement.bind(1, moment.toString());
    return collect(statement);
}

int BookingRepository::countActiveForUser(long long userId) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "SELECT COUNT(*) FROM bookings WHERE user_id = ? AND status IN ('PENDING', 'APPROVED')");
    statement.bind(1, userId);
    statement.step();
    return statement.columnInt(0);
}

}  // namespace crm::repositories
