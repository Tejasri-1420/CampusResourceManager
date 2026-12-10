// backend/src/routes/JsonMappers.cpp
#include "routes/JsonMappers.hpp"

#include <cstdint>

#include "models/UserFactory.hpp"

namespace crm::routes {

namespace {

// JSON numbers are 64-bit here; the casts keep Crow's overloads unambiguous.
std::int64_t number(long long value) { return static_cast<std::int64_t>(value); }

void setOptionalId(crow::json::wvalue& json, const char* field, const std::optional<long long>& id) {
    if (id) {
        json[field] = number(*id);
    } else {
        json[field] = nullptr;  // JSON null
    }
}

}  // namespace

// --------------------------------------------------------------- lookups

NameLookup NameLookup::load(core::ApplicationContext& context) {
    NameLookup names;
    for (const auto& user : context.users.findAll()) names.users[user->id()] = user->fullName();
    for (const auto& lab : context.labs.findAll()) names.labs[lab.id()] = lab.code() + " " + lab.name();
    for (const auto& item : context.equipment.findAll()) names.equipment[item.id()] = item.name();
    return names;
}

std::string NameLookup::find(const std::map<long long, std::string>& table, std::optional<long long> id) {
    if (!id) return {};
    const auto found = table.find(*id);  // O(log n) map lookup
    return found == table.end() ? std::string() : found->second;
}

// ------------------------------------------------------------------ users

crow::json::wvalue userJson(const models::User& user) {
    const models::UserData data = models::toUserData(user);  // dynamic_cast inside
    crow::json::wvalue json;
    json["id"] = number(data.id);
    json["fullName"] = data.fullName;
    json["email"] = data.email;
    json["role"] = models::toString(data.role);
    json["department"] = data.department;
    json["active"] = data.active;
    switch (data.role) {
        case models::Role::Student:
            json["rollNumber"] = data.rollNumber;
            json["yearOfStudy"] = data.yearOfStudy;
            break;
        case models::Role::Faculty:
            json["designation"] = data.designation;
            break;
        case models::Role::Technician:
            json["specialization"] = data.specialization;
            break;
        case models::Role::Admin:
            break;
    }
    return json;
}

crow::json::wvalue usersJson(const std::vector<std::unique_ptr<models::User>>& users) {
    return jsonList(users, [](const std::unique_ptr<models::User>& user) { return userJson(*user); });
}

crow::json::wvalue profileJson(const models::User& user) {
    crow::json::wvalue json;
    json["user"] = userJson(user);

    std::vector<crow::json::wvalue> permissions;
    for (models::Permission permission : user.permissions()) {
        permissions.emplace_back(models::toString(permission));
    }
    json["permissions"] = std::move(permissions);

    std::vector<crow::json::wvalue> widgets;
    for (const std::string& widget : user.dashboardWidgets()) widgets.emplace_back(widget);
    json["dashboardWidgets"] = std::move(widgets);

    json["maxActiveBookings"] = user.maxActiveBookings();
    return json;
}

// ------------------------------------------------------- equipment / labs

crow::json::wvalue equipmentJson(const models::Equipment& item, int unitsInUse, const NameLookup& names) {
    crow::json::wvalue json;
    json["id"] = number(item.id());
    json["assetTag"] = item.assetTag();
    json["name"] = item.name();
    json["category"] = item.category();
    setOptionalId(json, "labId", item.labId());
    json["labName"] = NameLookup::find(names.labs, item.labId());
    json["quantityTotal"] = item.quantityTotal();
    json["status"] = models::toString(item.status());                         // stored, physical
    json["effectiveStatus"] = models::toString(item.effectiveStatus(unitsInUse));  // may be BOOKED
    json["availableNow"] = item.availableUnits(unitsInUse);
    json["bookable"] = item.isBookable();
    json["conditionNote"] = item.conditionNote();
    return json;
}

crow::json::wvalue labJson(const models::Lab& lab) {
    crow::json::wvalue json;
    json["id"] = number(lab.id());
    json["code"] = lab.code();
    json["name"] = lab.name();
    json["building"] = lab.building();
    json["capacity"] = lab.capacity();
    json["openTime"] = lab.openTime();
    json["closeTime"] = lab.closeTime();
    json["active"] = lab.isActive();
    return json;
}

// ---------------------------------------------- bookings / maintenance / ...

crow::json::wvalue bookingJson(const models::Booking& booking, const NameLookup& names) {
    const bool isLab = booking.resourceType() == models::ResourceType::Lab;
    crow::json::wvalue json;
    json["id"] = number(booking.id());
    json["userId"] = number(booking.userId());
    json["userName"] = NameLookup::find(names.users, booking.userId());
    json["resourceType"] = models::toString(booking.resourceType());
    json["resourceId"] = number(booking.resourceId());
    json["resourceName"] = NameLookup::find(isLab ? names.labs : names.equipment, booking.resourceId());
    json["quantity"] = booking.quantity();
    json["start"] = booking.slot().start().toString();
    json["end"] = booking.slot().end().toString();
    json["purpose"] = booking.purpose();
    json["status"] = models::toString(booking.status());
    setOptionalId(json, "decidedBy", booking.decidedBy());
    json["decidedByName"] = NameLookup::find(names.users, booking.decidedBy());
    json["decisionNote"] = booking.decisionNote();
    json["createdAt"] = booking.createdAt().toString();
    return json;
}

crow::json::wvalue maintenanceJson(const models::MaintenanceRequest& ticket, const NameLookup& names) {
    crow::json::wvalue json;
    json["id"] = number(ticket.id());
    json["equipmentId"] = number(ticket.equipmentId());
    json["equipmentName"] = NameLookup::find(names.equipment, ticket.equipmentId());
    json["reportedBy"] = number(ticket.reportedBy());
    json["reporterName"] = NameLookup::find(names.users, ticket.reportedBy());
    setOptionalId(json, "technicianId", ticket.technicianId());
    json["technicianName"] = NameLookup::find(names.users, ticket.technicianId());
    json["priority"] = models::toString(ticket.priority());
    json["status"] = models::toString(ticket.status());
    json["description"] = ticket.description();
    json["resolutionNote"] = ticket.resolutionNote();
    json["reportedAt"] = ticket.reportedAt().toString();
    if (ticket.resolvedAt()) {
        json["resolvedAt"] = ticket.resolvedAt()->toString();
    } else {
        json["resolvedAt"] = nullptr;
    }
    return json;
}

crow::json::wvalue notificationJson(const models::Notification& notification) {
    crow::json::wvalue json;
    json["id"] = number(notification.id());
    json["type"] = models::toString(notification.type());
    json["message"] = notification.message();
    json["read"] = notification.isRead();
    json["createdAt"] = notification.createdAt().toString();
    return json;
}

}  // namespace crm::routes
