#pragma once
// The four repositories. Each one inherits Repository<T> for reading and
// adds its own functions for saving.
#include <memory>
#include <string>

#include "Booking.hpp"
#include "Repository.hpp"
#include "Resource.hpp"
#include "Ticket.hpp"
#include "User.hpp"

namespace labops {

class UserRepository : public Repository<std::shared_ptr<User>> {
public:
    explicit UserRepository(Database& db) : Repository(db, "users", "User") {}
    int add(const std::string& name, const std::string& email, Role role, const std::string& passwordHash);
    std::string passwordHashOf(const std::string& email) const;  // "" if there is no such user

protected:
    std::shared_ptr<User> fromRow(const Row& row) const override;
};

class ResourceRepository : public Repository<std::shared_ptr<Resource>> {
public:
    explicit ResourceRepository(Database& db) : Repository(db, "resources", "Resource") {}
    int add(const Resource& resource);  // works for Equipment and Lab
    void setStatus(int id, Status status);

protected:
    std::shared_ptr<Resource> fromRow(const Row& row) const override;
};

class BookingRepository : public Repository<Booking> {
public:
    // Reads from booking_view, which also has the user and resource names
    explicit BookingRepository(Database& db) : Repository(db, "booking_view", "Booking") {}
    int add(const Booking& booking);
    void setStatus(int id, BookingStatus status, const std::string& note = "");

protected:
    Booking fromRow(const Row& row) const override;
};

class TicketRepository : public Repository<Ticket> {
public:
    explicit TicketRepository(Database& db) : Repository(db, "ticket_view", "Ticket") {}
    int add(const Ticket& ticket);
    void update(const Ticket& ticket);  // saves technician, priority, status and resolution

protected:
    Ticket fromRow(const Row& row) const override;
};

}  // namespace labops
