#include "Repositories.hpp"

namespace labops {

// ---------------------------------------------------------------- users
int UserRepository::add(const std::string& name, const std::string& email, Role role,
                        const std::string& passwordHash) {
    return static_cast<int>(db_.execute(
        "INSERT INTO users (name, email, role, password_hash) VALUES (?, ?, ?, ?)",
        {name, email, roleToString(role), passwordHash}));
}

std::string UserRepository::passwordHashOf(const std::string& email) const {
    auto rows = db_.query("SELECT password_hash FROM users WHERE email = ?", {email});
    return rows.empty() ? "" : rows[0]["password_hash"];
}

std::shared_ptr<User> UserRepository::fromRow(const Row& row) const {
    // Row is a const map, so we use at() instead of []
    return makeUser(toInt(row.at("id")), row.at("name"), row.at("email"), roleFromString(row.at("role")));
}

// ------------------------------------------------------------ resources
int ResourceRepository::add(const Resource& resource) {
    std::string category, seats = "0";
    // dynamic_cast checks at run time which derived class this really is (Unit IV)
    if (auto equipment = dynamic_cast<const Equipment*>(&resource)) category = equipment->category();
    if (auto lab = dynamic_cast<const Lab*>(&resource)) seats = std::to_string(lab->seats());

    return static_cast<int>(db_.execute(
        "INSERT INTO resources (kind, code, name, location, category, units, seats, status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
        {resource.kind(), resource.code(), resource.name(), resource.location(), category,
         std::to_string(resource.units()), seats, statusToString(resource.status())}));
}

void ResourceRepository::setStatus(int id, Status status) {
    db_.execute("UPDATE resources SET status = ? WHERE id = ?", {statusToString(status), std::to_string(id)});
}

std::shared_ptr<Resource> ResourceRepository::fromRow(const Row& row) const {
    int id = toInt(row.at("id"));
    Status status = statusFromString(row.at("status"));
    if (row.at("kind") == "LAB") {
        return std::make_shared<Lab>(id, row.at("code"), row.at("name"), row.at("location"),
                                     toInt(row.at("seats")), status);
    }
    return std::make_shared<Equipment>(id, row.at("code"), row.at("name"), row.at("location"),
                                       toInt(row.at("units")), status, row.at("category"));
}

// ------------------------------------------------------------- bookings
int BookingRepository::add(const Booking& b) {
    return static_cast<int>(db_.execute(
        "INSERT INTO bookings (user_id, resource_id, quantity, start_time, end_time, purpose, status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)",
        {std::to_string(b.userId), std::to_string(b.resourceId), std::to_string(b.quantity),
         b.start.toString(), b.end.toString(), b.purpose, bookingStatusToString(b.status)}));
}

void BookingRepository::setStatus(int id, BookingStatus status, const std::string& note) {
    db_.execute("UPDATE bookings SET status = ?, note = ? WHERE id = ?",
                {bookingStatusToString(status), note, std::to_string(id)});
}

Booking BookingRepository::fromRow(const Row& row) const {
    Booking b;
    b.id = toInt(row.at("id"));
    b.userId = toInt(row.at("user_id"));
    b.resourceId = toInt(row.at("resource_id"));
    b.quantity = toInt(row.at("quantity"));
    b.start = DateTime::parse(row.at("start_time"));
    b.end = DateTime::parse(row.at("end_time"));
    b.purpose = row.at("purpose");
    b.status = bookingStatusFromString(row.at("status"));
    b.note = row.at("note");
    b.userName = row.at("user_name");
    b.resourceName = row.at("resource_name");
    return b;
}

// -------------------------------------------------------------- tickets
int TicketRepository::add(const Ticket& t) {
    return static_cast<int>(db_.execute(
        "INSERT INTO tickets (resource_id, reported_by, priority, status, problem, reported_at) "
        "VALUES (?, ?, ?, ?, ?, ?)",
        {std::to_string(t.resourceId), std::to_string(t.reportedBy),
         std::to_string(static_cast<int>(t.priority)), ticketStatusToString(t.status), t.problem,
         t.reportedAt.toString()}));
}

void TicketRepository::update(const Ticket& t) {
    // NULLIF turns technician id 0 into NULL ("nobody")
    db_.execute(
        "UPDATE tickets SET technician_id = NULLIF(?, '0'), priority = ?, status = ?, resolution = ? "
        "WHERE id = ?",
        {std::to_string(t.technicianId), std::to_string(static_cast<int>(t.priority)),
         ticketStatusToString(t.status), t.resolution, std::to_string(t.id)});
}

Ticket TicketRepository::fromRow(const Row& row) const {
    Ticket t;
    t.id = toInt(row.at("id"));
    t.resourceId = toInt(row.at("resource_id"));
    t.reportedBy = toInt(row.at("reported_by"));
    t.technicianId = row.at("technician_id").empty() ? 0 : toInt(row.at("technician_id"));
    t.priority = static_cast<Priority>(toInt(row.at("priority")));
    t.status = ticketStatusFromString(row.at("status"));
    t.problem = row.at("problem");
    t.resolution = row.at("resolution");
    t.reportedAt = DateTime::parse(row.at("reported_at"));
    t.resourceName = row.at("resource_name");
    t.reporterName = row.at("reporter_name");
    t.technicianName = row.at("technician_name");
    return t;
}

}  // namespace labops
